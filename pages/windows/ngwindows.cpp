/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "ngwindows.h"

#include <KDirWatch>
#include <KLocalizedString>
#include <KPluginFactory>

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QGuiApplication>
#include <QKeySequence>
#include <QLibraryInfo>
#include <QStandardPaths>

#include <algorithm>
#include <utility>

using namespace Qt::StringLiterals;
using namespace NgWindows;

K_PLUGIN_CLASS_WITH_JSON(NgWindowsPage, "kcm_ngwindows.json")

namespace
{
constexpr qsizetype MostChanges = 100;
// (KWin takes 25; KDE's page stops here)
constexpr int MostDesktops = 20;

QString placeOf(const QString &what)
{
    static const QHash<QString, QString> places{{u"oneClick"_s, u"open"_s}, {u"top"_s, u"windows"_s}, {u"side"_s, u"windows"_s}, {u"titleClick"_s, u"windows"_s},
                                                {u"focus"_s, u"windows"_s}, {u"raise"_s, u"windows"_s}, {u"placement"_s, u"windows"_s}, {u"layout"_s, u"tabs"_s}, {u"layoutShown"_s, u"tabs"_s},
                                                {u"minimized"_s, u"tabs"_s}, {u"otherDesktops"_s, u"tabs"_s}};
    return places.value(what, u"motion"_s);
}

QVariant valueIn(const Settings &now, const QString &what)
{
    const QHash<QString, QVariant> all{{u"oneClick"_s, now.oneClick}, {u"top"_s, now.top}, {u"side"_s, now.side}, {u"titleClick"_s, now.titleClick}, {u"focus"_s, now.focus},
                                       {u"raise"_s, now.raise}, {u"placement"_s, now.placement}, {u"layout"_s, now.layout}, {u"layoutShown"_s, now.layoutShown}, {u"minimized"_s, now.minimized},
                                       {u"otherDesktops"_s, now.otherDesktops}, {u"animations"_s, now.animations}};
    return all.value(what);
}

QString written(const QVariant &value)
{
    return value.typeId() == QMetaType::Bool ? word(value.toBool()) : value.toString();
}

QString troubleOf(KWinLink::Answer answer)
{
    switch (answer) {
    case KWinLink::Answer::Yes:
        return {};
    case KWinLink::Answer::Unsure:
        return u"unsure"_s;
    case KWinLink::Answer::Mixed:
        return u"mixed"_s;
    case KWinLink::Answer::No:
        break;
    }
    return u"kwin"_s;
}
}

NgWindowsPage::NgWindowsPage(QObject *parent, const KPluginMetaData &data)
    : KQuickConfigModule(parent, data)
{
    setButtons(NoAdditionalButton);
    m_sampler = QStandardPaths::findExecutable(u"kwin-tabbox-preview"_s,
                                               {u"/usr/libexec"_s, QLibraryInfo::path(QLibraryInfo::LibrariesPath) + "/libexec"_L1, u"/usr/lib/libexec"_s, u"/usr/lib"_s});
    m_soon.setSingleShot(true);
    m_soon.setInterval(150);
    connect(&m_soon, &QTimer::timeout, this, [this] {
        refresh();
        m_kwin.refresh();
    });
    connect(&m_kwin, &KWinLink::changed, this, [this] {
        settle();
        forget();
        Q_EMIT changed();
    });
    // (one of somebody else's may be broken: it ends at once, and says why only to who reads the logs)
    const auto ended = [this](bool well) {
        if (const QString which = std::exchange(m_sampled, {}); !which.isEmpty() && !well) {
            m_untried = which;
            Q_EMIT changed();
        }
    };
    connect(&m_sample, &QProcess::finished, this, [ended](int code, QProcess::ExitStatus status) {
        ended(code == 0 && status == QProcess::NormalExit);
    });
    connect(&m_sample, &QProcess::errorOccurred, this, [ended](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            ended(false);
        }
    });
    auto *files = new KDirWatch(this);
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    for (const QString &name : {u"/kwinrc"_s, u"/kdeglobals"_s, u"/kglobalshortcutsrc"_s}) {
        files->addFile(folder + name);
    }
    connect(files, &KDirWatch::dirty, &m_soon, qOverload<>(&QTimer::start));
    connect(files, &KDirWatch::created, &m_soon, qOverload<>(&QTimer::start));
    connect(files, &KDirWatch::deleted, &m_soon, qOverload<>(&QTimer::start));
    // (KWin does not say when an effect is turned on or off without a word in its file: one looks again when coming back here)
    connect(qGuiApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
        if (state == Qt::ApplicationActive) {
            m_soon.start();
        }
    });
    settle();
    refresh();
}

NgWindowsPage::~NgWindowsPage()
{
    blockSignals(true);
    if (const auto [id, name] = m_typed; !id.isEmpty()) {
        renameDesktop(id, name);
    }
    endSample();
}

void NgWindowsPage::endSample()
{
    m_sampled.clear();
    if (m_sample.state() != QProcess::NotRunning) {
        m_sample.terminate();
        if (!m_sample.waitForFinished(500)) {
            m_sample.kill();
            m_sample.waitForFinished(500);
        }
    }
}

// --- what there is to know

void NgWindowsPage::readFiles()
{
    m_settings = read();
    m_actions = NgWindows::actions();
    m_corners = NgWindows::corners(m_actions);
    m_layouts = NgWindows::layouts();
    const auto first = [](const QString &action, const QString &usual) {
        return shortcutsOf(action, usual).value(0);
    };
    // (it has two, and everybody knows the one with Alt)
    const QList<QStringList> tabs = shortcutsOf(u"Walk Through Windows"_s, u"Meta+Tab\tAlt+Tab"_s);
    const auto known = std::ranges::find(tabs, QStringList{u"Alt"_s, QKeySequence(Qt::Key_Tab).toString(QKeySequence::NativeText)});
    m_keys = {
        {u"left"_s, first(u"Switch One Desktop to the Left"_s, u"Meta+Ctrl+Left"_s)},
        {u"right"_s, first(u"Switch One Desktop to the Right"_s, u"Meta+Ctrl+Right"_s)},
        {u"up"_s, first(u"Switch One Desktop Up"_s, u"Meta+Ctrl+Up"_s)},
        {u"down"_s, first(u"Switch One Desktop Down"_s, u"Meta+Ctrl+Down"_s)},
        {u"grid"_s, first(u"Grid View"_s, u"Meta+G"_s)},
        {u"tab"_s, known != tabs.cend() ? *known : tabs.value(0)},
    };
}

void NgWindowsPage::refresh()
{
    readFiles();
    forget();
    Q_EMIT changed();
}

QVariantMap NgWindowsPage::values() const
{
    QVariantMap values;
    for (const QString &what : {u"oneClick"_s, u"top"_s, u"side"_s, u"titleClick"_s, u"focus"_s, u"raise"_s, u"placement"_s, u"layoutShown"_s, u"minimized"_s, u"otherDesktops"_s, u"animations"_s}) {
        values.insert(what, valueIn(m_settings, what));
    }
    for (const QString &what : EffectSwitches) {
        values.insert(what, isOn(effects(what)));
    }
    values.insert(u"layout"_s, shownLayout(m_settings.layout, m_layouts));
    values.insert(u"atEdges"_s, m_settings.atEdges);
    values.insert(u"overFull"_s, m_settings.overFull);
    return values;
}

QStringList NgWindowsPage::locked() const
{
    return m_settings.locked;
}

QList<Effect> NgWindowsPage::effects(const QString &what) const
{
    return effectsFor(what, m_kwin.effects());
}

QVariantMap NgWindowsPage::hindered() const
{
    QVariantMap all;
    for (const QString &what : EffectSwitches) {
        if (const QString why = hindrance(effects(what)); !why.isEmpty()) {
            all.insert(what, why);
        }
    }
    return all;
}

QString NgWindowsPage::kwin() const
{
    return m_kwin.state();
}

int NgWindowsPage::indexOf(const QString &id) const
{
    const auto &all = m_kwin.desktops();
    const auto found = std::ranges::find(all, id, &Desktop::id);
    return found != all.cend() ? int(found - all.cbegin()) : -1;
}

QString NgWindowsPage::defaultName(int position) const
{
    // (KWin's own words, in the same language)
    return i18nd("kwin", "Desktop %1", position + 1);
}

QString NgWindowsPage::freeName(int position) const
{
    const auto taken = [this](const QString &name) {
        return std::ranges::any_of(m_kwin.desktops(), [&name](const Desktop &desktop) {
            return desktop.name == name;
        });
    };
    if (!taken(defaultName(position))) {
        return {};
    }
    int number = 0;
    while (taken(defaultName(number))) {
        ++number;
    }
    return defaultName(number);
}

QVariantList NgWindowsPage::desktops() const
{
    QVariantList list;
    for (const Desktop &desktop : m_kwin.desktops()) {
        list.append(QVariantMap{
            {u"id"_s, desktop.id},
            // (one without a name has KWin's own from the next login)
            {u"name"_s, desktop.name.trimmed().isEmpty() ? defaultName(list.size()) : desktop.name},
            {u"here"_s, desktop.id == m_kwin.current()},
        });
    }
    return list;
}

int NgWindowsPage::rows() const
{
    return m_kwin.rows();
}

bool NgWindowsPage::works(const QString &id) const
{
    const auto its = std::ranges::find(m_actions, id, &Action::id);
    return its == m_actions.cend() || its->owner.isEmpty() || id.startsWith("script/"_L1) || m_kwin.can(its->owner);
}

QVariantList NgWindowsPage::corners() const
{
    QVariantList list;
    for (const Corner &corner : m_corners) {
        // (an effect this computer cannot show does nothing there)
        QStringList awake;
        QStringList asleep = corner.asleep;
        for (const QString &action : corner.actions) {
            (works(action) ? awake : asleep).append(action);
        }
        list.append(QVariantMap{
            {u"action"_s, awake.value(0, u"none"_s)},
            {u"others"_s, std::max(0, int(awake.size()) - 1)},
            {u"asleep"_s, asleep.value(0)},
            {u"locked"_s, corner.locked},
        });
    }
    return list;
}

QVariantList NgWindowsPage::actions() const
{
    QVariantList list;
    for (const Action &action : m_actions) {
        list.append(QVariantMap{{u"id"_s, action.id}, {u"name"_s, action.name}, {u"on"_s, action.on && works(action.id)}, {u"locked"_s, action.locked}});
    }
    return list;
}

QVariantList NgWindowsPage::layouts() const
{
    QVariantList list;
    for (const Layout &layout : m_layouts) {
        list.append(QVariantMap{{u"id"_s, layout.id}, {u"name"_s, layout.name}});
    }
    return list;
}

bool NgWindowsPage::canTry() const
{
    return !m_sampler.isEmpty();
}

QString NgWindowsPage::untried() const
{
    return m_untried;
}

QVariantMap NgWindowsPage::keys() const
{
    return m_keys;
}

int NgWindowsPage::mostDesktops() const
{
    return MostDesktops;
}

// --- what changes

void NgWindowsPage::tell(const Steps &steps)
{
    if (std::ranges::any_of(steps, [](const Step &step) {
            return step.file == "kwinrc"_L1;
        })) {
        m_kwin.reload(effectsIn(steps));
    }
    if (std::ranges::any_of(steps, [](const Step &step) {
            return step.key == "SingleClick"_L1;
        })) {
        // (the programs that are open: SettingsChanged, SETTINGS_MOUSE)
        QDBusMessage message = QDBusMessage::createSignal(u"/KGlobalSettings"_s, u"org.kde.KGlobalSettings"_s, u"notifyChange"_s);
        message.setArguments({3, 0});
        QDBusConnection::sessionBus().send(message);
    }
}

void NgWindowsPage::set(const QString &what, const QVariant &value)
{
    if (EffectSwitches.contains(what)) {
        turnEffect(what, value.toBool());
        return;
    }
    readFiles(); // (what was changed elsewhere a moment ago is not to be written over)
    const QString place = placeOf(what);
    // (choosing a list wants one to be seen)
    const bool show = what == "layout"_L1 && !m_settings.layoutShown;
    if (written(valueIn(m_settings, what)) == written(value) && !show) {
        refresh();
        return;
    }
    QList<Entry> entries = entriesFor(what, written(value));
    if (show) {
        entries += entriesFor(u"layoutShown"_s, word(true));
    }
    Change change{.what = what, .value = written(value), .name = {}, .place = place, .keys = {}, .desk = {}};
    if (entries.isEmpty() || !write(entries, change.keys)) {
        failed(place, isLocked(entries) ? u"locked"_s : u"write"_s);
        return;
    }
    tell(change.keys);
    done(change);
}

void NgWindowsPage::turnEffect(const QString &what, bool on)
{
    const bool here = m_kwin.state() == "here"_L1;
    if (here && !m_kwin.lookEffects()) {
        failed(u"motion"_s, u"kwin"_s);
        return;
    }
    const Turn turn = turnTo(what, on, effects(what));
    if (turn.off.isEmpty() && turn.on.isEmpty()) {
        refresh();
        return;
    }
    Change change{.what = what, .value = word(on), .name = {}, .place = u"motion"_s, .keys = {}, .desk = {}, .off = turn.off, .on = turn.on};
    if (!turn.entries.isEmpty() && !write(turn.entries, change.keys)) {
        failed(change.place, isLocked(turn.entries) ? u"locked"_s : u"write"_s);
        return;
    }
    // (KWin turns on by itself what its file says, but never off)
    if (!turnNow(what, turn).isEmpty() && here) {
        const bool saved = NgWindows::undo(change.keys);
        const QString wrong = turnNow(what, {.off = turn.on.isEmpty() ? QStringList() : QStringList{turn.on}, .on = turn.off.value(0), .entries = {}, .kept = {}});
        if (!saved) {
            s_late.remove(what);
        }
        failed(change.place, !saved ? u"half"_s : wrong.isEmpty() ? u"effect"_s : wrong);
        return;
    }
    tell(change.keys);
    change.keys.removeIf([&turn](const Step &step) {
        return turn.kept.contains(step.key);
    });
    done(change);
}

QString NgWindowsPage::turnNow(const QString &what, const Turn &turn)
{
    s_late.remove(what);
    if (m_kwin.state() == "here"_L1 && m_kwin.effects()) {
        if (m_kwin.turn(turn.off, turn.on)) {
            return {};
        }
        if (m_kwin.effects()) {
            return u"half"_s;
        }
    }
    s_late.insert(what, turn);
    return u"late"_s;
}

void NgWindowsPage::setCorner(int place, const QString &action)
{
    readFiles();
    if (place < 0 || place >= Places) {
        return;
    }
    const QList<Entry> entries = entriesFor(Place(place), action, m_actions);
    if (entries.isEmpty()) {
        refresh();
        return;
    }
    const auto its = std::ranges::find(m_actions, action, &Action::id);
    Change change{.what = u"corner"_s, .value = QString::number(place) + u'/' + action, .name = its != m_actions.cend() ? its->name : QString(), .place = u"corners"_s, .keys = {}, .desk = {}};
    if (!write(entries, change.keys)) {
        failed(u"corners"_s, isLocked(entries) ? u"locked"_s : u"write"_s);
        return;
    }
    tell(change.keys);
    done(change);
}

bool NgWindowsPage::look()
{
    if (!m_kwin.look()) {
        return false;
    }
    settle();
    return true;
}

bool NgWindowsPage::became(KWinLink::Answer answer, const Change &change, const QList<Desktop> &before)
{
    if (answer != KWinLink::Answer::Yes) {
        if (answer == KWinLink::Answer::Unsure) {
            s_awaited = Awaited{.change = change, .before = before};
        }
        failed(change.place, troubleOf(answer));
        return false;
    }
    // (some of it is known only now)
    Change its = change;
    if (its.desk->kind == Desk::Added) {
        its.desk->position = std::max(0, indexOf(its.desk->id));
        its.name = its.desk->after = m_kwin.desktops().value(its.desk->position).name;
    } else if (its.desk->kind == Desk::Removed) {
        its.desk->rowsAfter = rows();
        // (its windows have gone to the one that has taken its place, or to the last)
        its.value = desktops().value(std::min(its.desk->position, int(m_kwin.desktops().size()) - 1)).toMap().value(u"name"_s).toString();
    }
    done(its);
    return true;
}

QString NgWindowsPage::addDesktop()
{
    if (!look()) {
        failed(u"desktops"_s, u"kwin"_s);
        return {};
    }
    const int position = int(m_kwin.desktops().size());
    if (position >= MostDesktops) {
        refresh();
        return {};
    }
    const QList<Desktop> before = m_kwin.desktops();
    Desk desk{.kind = Desk::Added, .id = {}, .before = {}, .after = freeName(position), .position = position, .rowsBefore = rows(), .rowsAfter = rows()};
    const KWinLink::Answer answer = m_kwin.create(position, desk.after, desk.id);
    return became(answer, {.what = u"added"_s, .value = {}, .name = {}, .place = u"desktops"_s, .keys = {}, .desk = desk}, before) ? desk.id : QString();
}

void NgWindowsPage::keepName(const QString &id, const QString &name)
{
    m_typed = {id, name};
}

bool NgWindowsPage::renameDesktop(const QString &id, const QString &name)
{
    if (!look()) {
        failed(u"desktops"_s, u"kwin"_s);
        return false;
    }
    const int at = indexOf(id);
    if (at < 0) {
        keepName();
        refresh(); // (it is gone meanwhile: another is not to take its name)
        return true;
    }
    const QString before = m_kwin.desktops().at(at).name;
    const QString after = name.simplified().isEmpty() ? defaultName(at) : name.simplified();
    if (before == after) {
        keepName();
        refresh();
        return true;
    }
    if (!became(m_kwin.rename(id, after), {.what = u"renamed"_s, .value = before, .name = after, .place = u"desktops"_s, .keys = {}, .desk = Desk{.kind = Desk::Renamed, .id = id, .before = before, .after = after, .position = at, .rowsBefore = rows(), .rowsAfter = rows()}})) {
        return false;
    }
    keepName();
    return true;
}

void NgWindowsPage::removeDesktop(const QString &id)
{
    if (!look()) {
        failed(u"desktops"_s, u"kwin"_s);
        return;
    }
    const int at = indexOf(id);
    if (at < 0 || m_kwin.desktops().size() < 2) {
        refresh();
        return;
    }
    const QString name = desktops().at(at).toMap().value(u"name"_s).toString();
    const Desk desk{.kind = Desk::Removed, .id = id, .before = m_kwin.desktops().at(at).name, .after = {}, .position = at, .rowsBefore = rows(), .rowsAfter = 1};
    became(m_kwin.remove(id), {.what = u"removed"_s, .value = {}, .name = name, .place = u"desktops"_s, .keys = {}, .desk = desk});
}

void NgWindowsPage::setRows(int wanted)
{
    if (!look()) {
        failed(u"desktops"_s, u"kwin"_s);
        return;
    }
    const int before = rows();
    if (wanted < 1 || wanted > m_kwin.desktops().size() || wanted == before) {
        refresh();
        return;
    }
    became(m_kwin.setRows(wanted), {.what = u"rows"_s, .value = QString::number(wanted), .name = {}, .place = u"desktops"_s, .keys = {}, .desk = Desk{.kind = Desk::Rows, .id = {}, .before = {}, .after = {}, .position = 0, .rowsBefore = before, .rowsAfter = wanted}});
}

void NgWindowsPage::tryLayout(const QString &id)
{
    const auto its = std::ranges::find(m_layouts, id, &Layout::id);
    if (its == m_layouts.cend() || m_sampler.isEmpty()) {
        return;
    }
    // (one that shows no window never ends, and would leave no room for the others)
    endSample();
    if (!std::exchange(m_untried, {}).isEmpty()) {
        Q_EMIT changed();
    }
    // (as KDE's page starts it)
    QProcessEnvironment around = QProcessEnvironment::systemEnvironment();
    around.insert(u"QT_WAYLAND_DISABLE_FIXED_POSITIONS"_s, u"1"_s);
    m_sample.setProcessEnvironment(around);
    m_sample.setProcessChannelMode(QProcess::ForwardedChannels);
    m_sampled = id;
    m_sample.start(m_sampler, {its->file});
}

// --- and its undo

void NgWindowsPage::forget()
{
    // (the newest change of a thing says how it should be now)
    QHash<QString, bool> good;
    const bool here = m_kwin.state() == "here"_L1;
    const auto ours = [&](const Change &change) {
        bool all = true;
        for (const Step &step : change.keys) {
            const QString key = step.file + u'/' + step.group + u'/' + step.key;
            if (!good.contains(key)) {
                good.insert(key, stands(step));
            }
            all = all && good.value(key);
        }
        if (EffectSwitches.contains(change.what) && m_kwin.effects()) {
            const QString itself = "effect/"_L1 + change.what;
            if (!good.contains(itself)) {
                const QStringList its = effectsBehind(change.what);
                good.insert(itself, std::ranges::all_of(its, [&](const QString &effect) {
                    return m_kwin.effects()->loaded.contains(effect) == (effect == change.on);
                }));
            }
            all = all && good.value(itself);
        }
        if (!change.desk || !here) {
            return all;
        }
        const Desk &desk = *change.desk;
        const QString itself = "desk/"_L1 + desk.id;
        const QString named = "name/"_L1 + desk.id;
        const int at = desk.id.isEmpty() ? -1 : indexOf(desk.id);
        switch (desk.kind) {
        case Desk::Added:
            if (!good.contains(itself)) {
                good.insert(itself, at >= 0 && m_kwin.desktops().size() > 1); // (the last one left cannot go)
            }
            return all && good.value(itself);
        case Desk::Renamed:
            if (!good.contains(named)) {
                good.insert(named, at >= 0 && m_kwin.desktops().at(at).name == desk.after);
            }
            return all && good.value(named);
        case Desk::Removed:
            good.insert(itself, at < 0);
            good.insert(named, at < 0);
            if (desk.rowsBefore != desk.rowsAfter && !good.contains(u"rows"_s)) {
                good.insert(u"rows"_s, rows() == desk.rowsAfter);
            }
            return all && at < 0;
        case Desk::Rows:
            if (!good.contains(u"rows"_s)) {
                good.insert(u"rows"_s, rows() == desk.rowsAfter);
            }
            return all && good.value(u"rows"_s);
        }
        return all;
    };
    for (qsizetype i = s_changes.size() - 1; i >= 0; --i) {
        if (!ours(s_changes.at(i))) {
            s_changes.removeAt(i);
        }
    }
}

void NgWindowsPage::done(const Change &change)
{
    s_changes.append(change);
    s_changes.last().number = ++s_number;
    if (s_changes.size() > MostChanges) {
        s_changes.removeFirst();
    }
    m_error.clear();
    refresh();
}

void NgWindowsPage::failed(const QString &place, const QString &what)
{
    m_error = {{u"place"_s, place}, {u"what"_s, what}};
    refresh();
}

void NgWindowsPage::drop(int number)
{
    s_changes.removeIf([number](const Change &change) {
        return change.number == number;
    });
}

void NgWindowsPage::settle()
{
    const QString told = m_error.value(u"what"_s).toString();
    if (s_awaited && m_kwin.state() == "here"_L1) {
        using Answer = KWinLink::Answer;
        Awaited awaited = *std::exchange(s_awaited, {});
        Desk &desk = *awaited.change.desk;
        const auto is = [](bool so) {
            return so ? Answer::Yes : Answer::No;
        };
        if (awaited.undoing) {
            QString id;
            const Answer answer = m_kwin.made(awaited.before, desk.before, id);
            const QString wrong = answer == Answer::Yes ? putBack(desk, id) : troubleOf(answer);
            if (answer != Answer::No) {
                drop(awaited.change.number);
            }
            if (wrong.isEmpty()) {
                m_error.clear();
            } else if (answer != Answer::No || told == "unsure"_L1) {
                failed(u"undo"_s, wrong);
            }
        } else {
            const Answer answer = desk.kind == Desk::Added ? m_kwin.made(awaited.before, desk.after, desk.id)
                : desk.kind == Desk::Removed               ? is(indexOf(desk.id) < 0)
                : desk.kind == Desk::Rows                  ? is(rows() == desk.rowsAfter)
                                                           : is(m_kwin.desktops().contains(Desktop{desk.id, desk.after}));
            if (answer != Answer::No || told == "unsure"_L1) {
                became(answer, awaited.change);
            }
        }
    } else if (told == "unsure"_L1 && m_kwin.state() == "here"_L1) {
        m_error.clear(); // (it was an undo: whether it was done is seen from the changes that are left)
    }
    if (!s_late.isEmpty() && m_kwin.effects()) {
        bool well = true;
        const auto late = std::exchange(s_late, {});
        for (const auto &[what, wish] : late.asKeyValueRange()) {
            const Turn turn = m_kwin.effects() ? leftOf(wish, effects(what)) : wish;
            if (!turn.off.isEmpty() || !turn.on.isEmpty()) {
                well = turnNow(what, turn) != "half"_L1 && well;
            }
        }
        if (told == "late"_L1 && s_late.isEmpty()) {
            well ? m_error.clear() : void(m_error.insert(u"what"_s, u"half"_s));
        }
    }
}

QString NgWindowsPage::putBack(const Desk &desk, const QString &id)
{
    // (it is a new one for KWin: the changes made to it before are now of this)
    for (Change &change : s_changes) {
        if (change.desk && change.desk->id == desk.id) {
            change.desk->id = id;
        }
    }
    if (desk.rowsBefore == desk.rowsAfter || rows() != desk.rowsAfter || m_kwin.setRows(desk.rowsBefore) == KWinLink::Answer::Yes) {
        return {};
    }
    // (the desktop is not to be made again for them: they are a change of their own from now on)
    s_changes.append({.what = u"rows"_s, .value = QString::number(desk.rowsAfter), .name = {}, .place = u"desktops"_s, .keys = {}, .desk = Desk{.kind = Desk::Rows, .id = {}, .before = {}, .after = {}, .position = 0, .rowsBefore = desk.rowsBefore, .rowsAfter = desk.rowsAfter}, .off = {}, .on = {}, .number = ++s_number});
    return u"rows"_s;
}

QString NgWindowsPage::undoDesk(const Change &change)
{
    const Desk &desk = *change.desk;
    switch (desk.kind) {
    case Desk::Added:
        return troubleOf(m_kwin.remove(desk.id));
    case Desk::Renamed:
        return troubleOf(m_kwin.rename(desk.id, desk.before));
    case Desk::Rows:
        return desk.rowsBefore > m_kwin.desktops().size() ? u"few"_s : troubleOf(m_kwin.setRows(desk.rowsBefore));
    case Desk::Removed:
        break;
    }
    const QList<Desktop> before = m_kwin.desktops();
    QString id;
    const KWinLink::Answer answer = m_kwin.create(desk.position, desk.before, id);
    if (answer == KWinLink::Answer::Unsure) {
        s_awaited = Awaited{.change = change, .before = before, .undoing = true};
    }
    return answer == KWinLink::Answer::Yes ? putBack(desk, id) : troubleOf(answer);
}

void NgWindowsPage::undo(int number)
{
    // (how things are now: what somebody else changed a moment ago is not to be written over, and one effect turned on
    // elsewhere would be two with this one)
    if (!s_changes.isEmpty() && s_changes.constLast().desk && !look()) {
        failed(u"undo"_s, u"kwin"_s);
        return;
    }
    if (!s_changes.isEmpty() && EffectSwitches.contains(s_changes.constLast().what) && m_kwin.state() == "here"_L1) {
        m_kwin.lookEffects();
    }
    forget();
    if (s_changes.isEmpty() || s_changes.constLast().number != number) {
        refresh(); // (the one asked for is no longer the last: another is not to be taken back in its place)
        return;
    }
    const Change last = s_changes.constLast();
    if (const QString wrong = last.desk ? undoDesk(last) : QString(); !wrong.isEmpty()) {
        // (KWin is there and will not: it would say so again, and what was done before could never be taken back)
        if (wrong != "unsure"_L1 && (wrong != "kwin"_L1 || m_kwin.look())) {
            drop(last.number);
        }
        failed(u"undo"_s, wrong);
        return;
    }
    if (!NgWindows::undo(last.keys)) {
        failed(u"undo"_s, u"write"_s);
        return;
    }
    if (EffectSwitches.contains(last.what)) {
        const bool here = m_kwin.state() == "here"_L1;
        const QString wrong = turnNow(last.what, {.off = last.on.isEmpty() ? QStringList() : QStringList{last.on}, .on = last.off.value(0), .entries = {}, .kept = {}});
        if (here && !wrong.isEmpty()) {
            tell(last.keys);
            drop(last.number);
            failed(u"undo"_s, wrong);
            return;
        }
    }
    tell(last.keys);
    drop(last.number);
    m_error.clear();
    refresh();
}

void NgWindowsPage::dismissError()
{
    m_error.clear();
    Q_EMIT changed();
}

void NgWindowsPage::openPage(const QString &pluginId) const
{
    // the program is unique: started again with a page, the window that is open shows it
    QProcess::startDetached(QCoreApplication::applicationFilePath(), {pluginId});
}

QVariantMap NgWindowsPage::undoable() const
{
    if (s_changes.isEmpty()) {
        return {};
    }
    const Change &last = s_changes.constLast();
    return {{u"number"_s, last.number}, {u"what"_s, last.what}, {u"value"_s, last.value}, {u"name"_s, last.name}, {u"place"_s, last.place}, {u"count"_s, int(s_changes.size())}};
}

QVariantMap NgWindowsPage::error() const
{
    return m_error;
}

#include "moc_ngwindows.cpp"
#include "ngwindows.moc"
