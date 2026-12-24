/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "ngsession.h"
#include "commands.h"

#include <KApplicationTrader>
#include <KDirWatch>
#include <KPluginFactory>
#include <KShell>
#include <KSycoca>

#include <QClipboard>
#include <QCollator>
#include <QCoreApplication>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QFileInfo>
#include <QGuiApplication>
#include <QLocale>
#include <QProcess>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>

#include <algorithm>

using namespace Qt::StringLiterals;
using namespace NgSession;

K_PLUGIN_CLASS_WITH_JSON(NgSessionPage, "kcm_ngsession.json")

namespace
{
const QString Launcher = u".desktop"_s;
constexpr qsizetype MostChanges = 100;

QString folded(const QString &text)
{
    // (without accents)
    QString plain;
    const QString parts = text.normalized(QString::NormalizationForm_KD).toLower();
    for (const QChar c : parts) {
        if (!c.isMark()) {
            plain += c;
        }
    }
    return plain;
}

// The program of an app, as the session knows it. Empty: it would say something of other apps too
QString sessionProgram(const QString &launcher)
{
    static const QRegularExpression shared(u"^(env|flatpak|snap|electron\\d*|java|perl|ruby|node|bash|sh|python[\\d.]*)$"_s);
    const KService::Ptr app = KService::serviceByStorageId(launcher);
    const Program program = app ? programOf(app->exec()) : Program();
    const QString name = QFileInfo(program.name).fileName();
    return !program.flatpak.isEmpty() || shared.match(name).hasMatch() ? QString() : name;
}
}

NgSessionPage::NgSessionPage(QObject *parent, const KPluginMetaData &data)
    : KQuickConfigModule(parent, data)
{
    setButtons(NoAdditionalButton);
    m_soon.setSingleShot(true);
    m_soon.setInterval(150);
    connect(&m_soon, &QTimer::timeout, this, &NgSessionPage::refresh);
    m_openTimer.setInterval(5000);
    connect(&m_openTimer, &QTimer::timeout, this, &NgSessionPage::askUnits);
    listen();
    refresh();
}

void NgSessionPage::listen()
{
    const QString config = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    auto *watch = new KDirWatch(this);
    QStringList folders{folder(), config + "/autostart-scripts"_L1, config + "/plasma-workspace/env"_L1, config + "/plasma-workspace/shutdown"_L1};
    folders += QStandardPaths::locateAll(QStandardPaths::GenericConfigLocation, u"autostart"_s, QStandardPaths::LocateDirectory);
    folders.removeDuplicates();
    for (const QString &one : std::as_const(folders)) {
        watch->addDir(one, KDirWatch::WatchFiles);
    }
    watch->addFile(config + "/ksmserverrc"_L1);
    watch->addFile(savedFile());
    connect(watch, &KDirWatch::dirty, &m_soon, qOverload<>(&QTimer::start));
    connect(watch, &KDirWatch::created, &m_soon, qOverload<>(&QTimer::start));
    connect(watch, &KDirWatch::deleted, &m_soon, qOverload<>(&QTimer::start));
    connect(KSycoca::self(), &KSycoca::databaseChanged, this, [this] {
        m_apps.clear();
        m_soon.start();
    });
}

void NgSessionPage::watch(bool on)
{
    if (on) {
        refresh();
        askUnits();
        m_openTimer.start();
    } else {
        m_openTimer.stop();
    }
}

void NgSessionPage::askUnits()
{
    QDBusMessage call = QDBusMessage::createMethodCall(u"org.freedesktop.systemd1"_s, u"/org/freedesktop/systemd1"_s, u"org.freedesktop.systemd1.Manager"_s, u"ListUnitsByPatterns"_s);
    call.setArguments({QStringList(), QStringList{u"app-*"_s}});
    call.setAutoStartService(false);
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call, 4000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, &NgSessionPage::unitsTold);
}

void NgSessionPage::unitsTold(QDBusPendingCallWatcher *call)
{
    call->deleteLater();
    QList<Unit> units;
    const QDBusMessage reply = call->reply();
    // (nobody answers: it is not known, and nothing is said about it)
    if (reply.type() == QDBusMessage::ReplyMessage && reply.signature() == "a(ssssssouso)"_L1) {
        const auto list = reply.arguments().constFirst().value<QDBusArgument>();
        list.beginArray();
        while (!list.atEnd()) {
            QString name, description, load, active, sub, following, job;
            QDBusObjectPath path, jobPath;
            uint number = 0;
            list.beginStructure();
            list >> name >> description >> load >> active >> sub >> following >> path >> number >> job >> jobPath;
            list.endStructure();
            units.append({name, active});
        }
        list.endArray();
    }
    m_units = units;
    refresh();
}

const Entry *NgSessionPage::entry(const QString &id) const
{
    const auto found = std::ranges::find(m_entries, id, &Entry::id);
    return found != m_entries.cend() ? &*found : nullptr;
}

const Entry *NgSessionPage::starting(const QString &app) const
{
    const auto found = std::ranges::find_if(m_entries, [&app](const Entry &entry) {
        return entry.own() && entry.on && entry.isApp && entry.app == app;
    });
    if (found != m_entries.cend()) {
        return &*found;
    }
    const auto off = std::ranges::find_if(m_entries, [&app](const Entry &entry) {
        return entry.own() && entry.isApp && entry.app == app;
    });
    return off != m_entries.cend() ? &*off : nullptr;
}

QVariantMap NgSessionPage::appMap(const QString &launcher) const
{
    const KService::Ptr app = KService::serviceByStorageId(launcher);
    return {{u"id"_s, launcher}, {u"name"_s, app ? app->name() : launcher}, {u"icon"_s, app && !app->icon().isEmpty() ? app->icon() : u"application-x-executable"_s}};
}

void NgSessionPage::refresh()
{
    forget();
    m_entries = NgSession::entries();
    QVariantList shownEntries;
    for (const Entry &entry : std::as_const(m_entries)) {
        shownEntries.append(QVariantMap{
            {u"id"_s, entry.id},
            {u"own"_s, entry.own()},
            {u"name"_s, entry.name},
            {u"line"_s, entry.line},
            {u"icon"_s, entry.icon},
            {u"command"_s, NgSession::shown(entry.exec)},
            {u"script"_s, entry.script},
            {u"on"_s, entry.on},
            {u"locked"_s, entry.locked},
            {u"problem"_s, entry.problem},
            {u"detail"_s, entry.detail},
            {u"waits"_s, entry.waits},
            {u"wait"_s, entry.wait},
            {u"loss"_s, entry.loss},
            {u"changed"_s, entry.changed},
            {u"app"_s, entry.isApp},
            // (of a command that only uses an app's program, the app's windows say nothing)
            {u"open"_s, isRunning(m_units, entry.id) || (entry.isApp && isOpen(m_units, {entry.id, entry.app, entry.flatpak}))},
            {u"failed"_s, hasFailed(m_units, entry.id)},
        });
    }
    const Scripts found = NgSession::scripts();
    const QVariantMap scripts{{u"before"_s, found.before}, {u"after"_s, found.after}, {u"old"_s, found.old}};

    const Rules now = NgSession::rules();
    QVariantList never;
    const QStringList neverApps = appsIn(now.never, sessionProgram);
    for (const QString &app : neverApps) {
        never.append(appMap(app));
    }
    const QVariantMap rules{{u"mode"_s, now.mode}, {u"ask"_s, now.ask}, {u"never"_s, never}, {u"modeLocked"_s, now.modeLocked}, {u"askLocked"_s, now.askLocked}, {u"neverLocked"_s, now.neverLocked}};

    // (as Plasma does: not what is hidden from the menus, nor what has a place in the autostart folders)
    const Saved last = NgSession::saved();
    const QStringList byThemselves = names();
    QVariantList again;
    for (const QString &app : last.apps) {
        const KService::Ptr service = KService::serviceByStorageId(app);
        if (service && !service->noDisplay() && !byThemselves.contains(service->desktopEntryName())) {
            again.append(appMap(app));
        }
    }
    QStringList kept;
    for (const Entry &entry : std::as_const(m_entries)) {
        if (!entry.own() || entry.on) {
            continue;
        }
        const KService::Ptr service = KService::serviceByStorageId(entry.id + Launcher);
        if (service && !service->noDisplay() && service->desktopEntryName() == entry.id && !isNever(now.never, service->storageId(), sessionProgram)) {
            kept.append(entry.name);
        }
    }
    const QVariantMap saved{{u"kept"_s, kept}, {u"apps"_s, again}, {u"when"_s, last.when.isValid() ? QLocale().toString(last.when.date(), u"d MMMM"_s) : QString()}};

    if (shownEntries != m_shownEntries || scripts != m_scripts || rules != m_rules || saved != m_saved) {
        m_shownEntries = shownEntries;
        m_scripts = scripts;
        m_rules = rules;
        m_saved = saved;
        Q_EMIT changed();
    }
}

void NgSessionPage::forget()
{
    // (the newest change of a file says how it should be now)
    QHash<QString, bool> good;
    const auto stillOurs = [&good](const Change &change) {
        bool ours = true;
        for (const Step &step : change.files) {
            if (!good.contains(step.path)) {
                good.insert(step.path, stands(step));
            }
            ours = ours && good.value(step.path);
        }
        if (change.key) {
            const QString key = "key/"_L1 + change.key->key;
            if (!good.contains(key)) {
                good.insert(key, stands(*change.key));
            }
            ours = ours && good.value(key);
        }
        return ours;
    };
    const qsizetype before = s_changes.size();
    for (qsizetype i = s_changes.size() - 1; i >= 0; --i) {
        if (!stillOurs(s_changes.at(i))) {
            s_changes.removeAt(i);
        }
    }
    if (s_changes.size() != before) {
        Q_EMIT changed();
    }
}

void NgSessionPage::done(const Change &change)
{
    s_changes.append(change);
    s_changes.last().number = ++s_number;
    if (s_changes.size() > MostChanges) {
        s_changes.removeFirst();
    }
    m_error.clear();
    refresh();
    Q_EMIT changed();
}

void NgSessionPage::failed(const QString &place)
{
    m_error = {{u"place"_s, place}, {u"what"_s, u"write"_s}};
    refresh();
    Q_EMIT changed();
}

void NgSessionPage::turn(const QString &id, bool on)
{
    refresh(); // (what was changed elsewhere a moment ago is not to be written over)
    const Entry *its = entry(id);
    if (!its) {
        return;
    }
    const Entry one = *its;
    Change change{.what = on ? u"on"_s : u"off"_s, .name = one.name, .place = "entry/"_L1 + id, .files = {}, .key = {}};
    if (one.on == on) {
        Q_EMIT changed();
    } else if (NgSession::turn(one, on, change.files)) {
        done(change);
    } else {
        failed("entry/"_L1 + id);
    }
}

void NgSessionPage::setWait(const QString &id, int seconds)
{
    refresh();
    if (const Entry *its = entry(id); its && its->wait != seconds) {
        Change change{.what = seconds > 0 ? u"wait"_s : u"nowait"_s, .name = its->name, .place = "entry/"_L1 + id, .files = {}, .key = {}};
        NgSession::setWait(*its, seconds, change.files) ? done(change) : failed("entry/"_L1 + id);
    }
}

void NgSessionPage::remove(const QString &id)
{
    refresh();
    if (const Entry *its = entry(id)) {
        Change change{.what = u"removed"_s, .name = its->name, .place = "entry/"_L1 + id, .files = {}, .key = {}};
        NgSession::remove(*its, change.files) ? done(change) : failed("entry/"_L1 + id);
    }
}

void NgSessionPage::restore(const QString &id)
{
    refresh();
    if (const Entry *its = entry(id)) {
        Change change{.what = u"restored"_s, .name = its->name, .place = "entry/"_L1 + id, .files = {}, .key = {}};
        NgSession::restore(*its, change.files) ? done(change) : failed("entry/"_L1 + id);
    }
}

void NgSessionPage::allow(const QString &id)
{
    refresh();
    if (const Entry *its = entry(id); its && its->problem == "permission"_L1) {
        Change change{.what = u"allowed"_s, .name = its->name, .place = "entry/"_L1 + id, .files = {}, .key = {}};
        NgSession::allow(its->detail, change.files) ? done(change) : failed("entry/"_L1 + id);
    }
}

const KService::List &NgSessionPage::apps()
{
    if (m_apps.isEmpty()) {
        m_apps = KApplicationTrader::query([](const KService::Ptr &service) {
            // (the query gives the ones hidden from the menus too)
            return !service->noDisplay() && !service->exec().isEmpty() && !service->storageId().startsWith("kcm_"_L1);
        });
        QCollator collator;
        collator.setCaseSensitivity(Qt::CaseInsensitive);
        std::ranges::stable_sort(m_apps, [&collator](const KService::Ptr &a, const KService::Ptr &b) {
            return collator.compare(a->name(), b->name()) < 0;
        });
    }
    return m_apps;
}

QVariantList NgSessionPage::find(const QString &text)
{
    const QStringList words = folded(text).split(u' ', Qt::SkipEmptyParts);
    const Rules now = NgSession::rules();
    QList<std::pair<int, KService::Ptr>> found;
    for (const KService::Ptr &app : apps()) {
        const QString name = folded(app->name());
        const QString rest = folded(QStringList{app->genericName(), app->comment(), app->keywords().join(u' '), app->storageId()}.join(u' '));
        int worst = 0;
        for (const QString &word : words) {
            const int how = name.startsWith(word) ? 0 : name.contains(word) ? 1 : rest.contains(word) ? 2 : 9;
            worst = std::max(worst, how);
        }
        if (worst < 9) {
            found.append({worst, app});
        }
    }
    std::ranges::stable_sort(found, {}, &std::pair<int, KService::Ptr>::first);
    const bool systemd = withSystemd();
    QHash<QString, int> twins;
    for (const auto &[how, app] : std::as_const(found)) {
        ++twins[app->name()];
    }
    QVariantList list;
    for (const auto &[how, app] : std::as_const(found)) {
        QVariantMap map = appMap(app->storageId());
        const Entry *starts = starting(QFileInfo(app->storageId()).completeBaseName());
        const QString line = app->comment().isEmpty() ? app->genericName() : app->comment();
        const bool flatpak = !programOf(app->exec()).flatpak.isEmpty();
        // (two of the same name: where each comes from)
        map.insert(u"line"_s, twins.value(app->name()) < 2 ? line : (flatpak ? u"Flatpak"_s : app->storageId().chopped(app->storageId().endsWith(Launcher) ? Launcher.size() : 0)));
        map.insert(u"starts"_s, starts && starts->on);
        map.insert(u"terminal"_s, app->terminal() && systemd);
        map.insert(u"never"_s, isNever(now.never, app->storageId(), sessionProgram));
        list.append(map);
    }
    return list;
}

QString NgSessionPage::addApp(const QString &app)
{
    refresh();
    // (it is there and turned off: it goes back on, not in a second time)
    if (const Entry *its = starting(QFileInfo(app).completeBaseName())) {
        const QString id = its->id;
        turn(id, true);
        return m_error.isEmpty() ? id : QString();
    }
    const KService::Ptr service = KService::serviceByStorageId(app);
    if (!service || (service->terminal() && withSystemd())) {
        failed(u"add"_s);
        return {};
    }
    QString path = service->entryPath();
    if (!path.startsWith(u'/')) {
        path = QStandardPaths::locate(QStandardPaths::ApplicationsLocation, path);
    }
    Change change{.what = u"added"_s, .name = service->name(), .place = u"add"_s, .files = {}, .key = {}};
    QString id;
    if (path.isEmpty() || !NgSession::addLauncher(path, id, change.files)) {
        failed(u"add"_s);
        return {};
    }
    done(change);
    return id;
}

QVariantMap NgSessionPage::check(const QString &command) const
{
    const Typed typed = fromTyped(command);
    QString problem = typed.problem;
    if (problem.isEmpty() || problem == "permission"_L1) {
        const bool there = std::ranges::any_of(m_entries, [&typed](const Entry &entry) {
            return entry.own() && wordsOf(entry.exec) == wordsOf(typed.exec);
        });
        problem = there ? u"there"_s : problem;
    }
    const QString file = QFileInfo(typed.program).fileName();
    // (a name from "sh -c ..." would say nothing)
    const QString name = file != "sh"_L1 ? file : command.trimmed().section(u' ', 0, 0).section(u'/', -1);
    return {{u"problem"_s, problem}, {u"program"_s, typed.program}, {u"name"_s, name}, {u"shell"_s, typed.shell}};
}

QString NgSessionPage::addCommand(const QString &name, const QString &command)
{
    refresh();
    const QVariantMap checked = check(command);
    const QString problem = checked.value(u"problem"_s).toString();
    if (!problem.isEmpty() && problem != "permission"_L1) {
        return {};
    }
    const Typed typed = fromTyped(command);
    const QString called = name.trimmed().isEmpty() ? checked.value(u"name"_s).toString() : name.simplified();
    Change change{.what = u"added"_s, .name = called, .place = u"add"_s, .files = {}, .key = {}};
    QString id;
    // (the entry first: were it to stop there, the page says that its script may not run, and offers to allow it)
    if (!NgSession::addCommand(called, typed.exec, typed.file, id, change.files) || (problem == "permission"_L1 && !NgSession::allow(typed.file, change.files))) {
        if (!change.files.isEmpty() && !NgSession::undo(change.files)) {
            done(change); // (it is there: it can still be taken back)
        }
        failed(u"add"_s);
        return {};
    }
    done(change);
    return id;
}

QString NgSessionPage::typed(const QUrl &file) const
{
    return KShell::quoteArg(file.toLocalFile());
}

void NgSessionPage::setMode(const QString &mode)
{
    refresh();
    Change change{.what = u"mode"_s, .name = mode, .place = u"mode"_s, .files = {}, .key = KeyStep()};
    if (m_rules.value(u"mode"_s) != mode) {
        NgSession::setMode(mode, *change.key) ? done(change) : failed(u"mode"_s);
    }
}

void NgSessionPage::setAsk(bool ask)
{
    refresh();
    Change change{.what = ask ? u"ask"_s : u"noask"_s, .name = {}, .place = u"ask"_s, .files = {}, .key = KeyStep()};
    if (m_rules.value(u"ask"_s) != ask) {
        NgSession::setAsk(ask, *change.key) ? done(change) : failed(u"ask"_s);
    }
}

void NgSessionPage::setNever(const QString &app, bool never)
{
    refresh();
    QStringList apps = NgSession::rules().never;
    if (isNever(apps, app, sessionProgram) == never) {
        return;
    }
    apps = never ? withNever(apps, app, sessionProgram) : withoutNever(apps, app, sessionProgram);
    Change change{.what = never ? u"never"_s : u"again"_s, .name = appMap(app).value(u"name"_s).toString(), .place = u"never"_s, .files = {}, .key = KeyStep()};
    NgSession::setNever(apps, *change.key) ? done(change) : failed(u"never"_s);
}

void NgSessionPage::undo(int number)
{
    forget();
    if (s_changes.isEmpty() || s_changes.constLast().number != number) {
        refresh(); // (the one asked for is no longer the last: another is not to be taken back in its place)
        return;
    }
    const Change last = s_changes.constLast();
    if ((last.key && !NgSession::undo(*last.key)) || !NgSession::undo(last.files)) {
        failed(u"undo"_s);
        return;
    }
    s_changes.removeLast();
    m_error.clear();
    refresh();
    Q_EMIT changed();
}

void NgSessionPage::dismissError()
{
    m_error.clear();
    Q_EMIT changed();
}

void NgSessionPage::copy(const QString &text) const
{
    QGuiApplication::clipboard()->setText(text);
}

void NgSessionPage::openPage(const QString &pluginId) const
{
    // the program is unique: started again with a page, the window that is open shows it
    QProcess::startDetached(QCoreApplication::applicationFilePath(), {pluginId});
}

QVariantList NgSessionPage::entries() const
{
    return m_shownEntries;
}

QVariantMap NgSessionPage::scripts() const
{
    return m_scripts;
}

QVariantMap NgSessionPage::rules() const
{
    return m_rules;
}

QVariantMap NgSessionPage::saved() const
{
    return m_saved;
}

QVariantMap NgSessionPage::undoable() const
{
    if (s_changes.isEmpty()) {
        return {};
    }
    return {{u"number"_s, s_changes.constLast().number}, {u"what"_s, s_changes.constLast().what}, {u"name"_s, s_changes.constLast().name}, {u"place"_s, s_changes.constLast().place}, {u"count"_s, int(s_changes.size())}};
}

QVariantMap NgSessionPage::error() const
{
    return m_error;
}

#include "moc_ngsession.cpp"
#include "ngsession.moc"
