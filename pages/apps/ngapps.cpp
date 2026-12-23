/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "ngapps.h"

#include <KApplicationTrader>
#include <KConfigGroup>
#include <KDirWatch>
#include <KPluginFactory>
#include <KSharedConfig>
#include <KShell>
#include <KSycoca>

#include <QCollator>
#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QMimeDatabase>
#include <QScopeGuard>
#include <QStandardPaths>

#include <limits>

using namespace Qt::StringLiterals;

// (how long KDE's services trust what they have read: as KDE's page does, to see at once what has just changed)
extern KSERVICE_EXPORT int ksycoca_ms_between_checks;

K_PLUGIN_CLASS_WITH_JSON(NgApps, "kcm_ngapps.json")

namespace
{
const QString Kind = u"kind"_s;
const QString Terminal = u"terminal"_s;
const QString General = u"General"_s;
const QString Konsole = u"org.kde.konsole"_s; // (what KDE falls back to)

// (for as long as what it returns is there)
auto trustServices(int ms)
{
    return qScopeGuard([before = std::exchange(ksycoca_ms_between_checks, ms)] {
        ksycoca_ms_between_checks = before;
    });
}
constexpr int Always = std::numeric_limits<int>::max();

QString configFile(const QString &name)
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u'/' + name;
}

QStringList userLists()
{
    QStringList files{Associations::userList()};
    const QStringList desktops = qEnvironmentVariable("XDG_CURRENT_DESKTOP").toLower().split(u':', Qt::SkipEmptyParts);
    for (const QString &desktop : desktops) {
        files.append(configFile(desktop + "-mimeapps.list"_L1));
    }
    return files;
}

QByteArray contentOf(const QStringList &files)
{
    QByteArray all;
    for (const QString &path : files) {
        QFile file(path);
        all += (file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray()) + '\0';
    }
    return all;
}

QString iconOf(const KService::Ptr &service)
{
    return service->icon().isEmpty() ? u"application-x-executable"_s : service->icon();
}

KConfigGroup general()
{
    const auto config = KSharedConfig::openConfig(u"kdeglobals"_s);
    config->reparseConfiguration();
    return config->group(General);
}

// types that are not opened with an app: they start
bool starts(const QMimeType &type)
{
    const QStringList programs{u"application/x-executable"_s, u"application/x-desktop"_s, u"application/vnd.appimage"_s, u"application/x-sharedlib"_s, u"application/x-pie-executable"_s};
    return std::ranges::any_of(programs, [&type](const QString &name) {
        return type.inherits(name);
    });
}
}

NgApps::NgApps(QObject *parent, const KPluginMetaData &data)
    : KQuickConfigModule(parent, data)
{
    setButtons(NoAdditionalButton);
    m_later.setSingleShot(true);
    m_later.setInterval(400);
    m_tooLong.setSingleShot(true);
    m_tooLong.setInterval(10000);
    listen();
    m_lists = contentOf(userLists());
    refresh();
}

NgApps::~NgApps()
{
    letGo();
}

void NgApps::letGo()
{
    if (m_builder) {
        m_builder->disconnect(this);
        m_builder->setParent(qApp);
        connect(m_builder, &QProcess::finished, m_builder, &QObject::deleteLater);
        m_builder = nullptr;
    }
}

bool NgApps::busy() const
{
    return m_builder || m_later.isActive();
}

void NgApps::listen()
{
    connect(&m_later, &QTimer::timeout, this, &NgApps::rebuild);
    // (it hangs: then they are read here, slower but sure)
    connect(&m_tooLong, &QTimer::timeout, this, [this] {
        letGo();
        built();
    });

    // the lists, whoever writes them, and the folders of the launchers: an app that comes or goes
    auto *watch = new KDirWatch(this);
    const QStringList lists = userLists();
    for (const QString &file : lists) {
        watch->addFile(file);
    }
    const QString globals = configFile(u"kdeglobals"_s);
    watch->addFile(globals);
    const QStringList folders = QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation);
    for (const QString &folder : folders) {
        watch->addDir(folder);
    }
    const auto dirty = [this, globals](const QString &path) {
        if (path == globals) {
            refresh(); // (the services do not depend on it)
        } else if (!path.endsWith("mimeapps.list"_L1)) {
            m_later.start();
        } else if (contentOf(userLists()) != m_lists) { // (not what was written here)
            forget();
            rebuild();
        }
    };
    connect(watch, &KDirWatch::dirty, this, dirty);
    connect(watch, &KDirWatch::created, this, dirty);
    connect(watch, &KDirWatch::deleted, this, dirty);
    connect(KSycoca::self(), &KSycoca::databaseChanged, this, [this] {
        if (!busy()) {
            refresh();
        }
    });
}

void NgApps::rebuild()
{
    if (m_builder) {
        m_again = true;
        return;
    }
    m_later.stop();
    m_lists = contentOf(userLists());
    m_builder = new QProcess(this);
    m_builder->setStandardOutputFile(QProcess::nullDevice());
    m_builder->setStandardErrorFile(QProcess::nullDevice());
    const auto ended = [this, builder = m_builder.data()] {
        if (m_builder != builder) {
            return; // (let go meanwhile)
        }
        m_tooLong.stop();
        m_builder->deleteLater();
        m_builder = nullptr;
        built();
    };
    connect(m_builder, &QProcess::finished, this, ended);
    // (later, or it could end before it has begun)
    connect(m_builder, &QProcess::errorOccurred, this, [ended](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            ended();
        }
    }, Qt::QueuedConnection);
    m_tooLong.start();
    m_builder->start(u"kbuildsycoca6"_s, QStringList());
}

void NgApps::built()
{
    if (std::exchange(m_again, false)) {
        rebuild();
        return;
    }
    m_pending.clear();
    refresh();
    check();
}

// What was chosen must be what opens it now, or the page would say one thing and the files do another
void NgApps::check()
{
    const auto trust = trustServices(Always);
    for (const Expected &expected : std::as_const(m_expected)) {
        const KService::Ptr now = KApplicationTrader::preferredService(expected.type);
        // (written by someone else since: it is not for us to say)
        if ((now && now->storageId() == expected.app) || Associations::chosen(expected.type) != expected.app) {
            continue;
        }
        if (const QString list = Associations::overruledBy(expected.type); !list.isEmpty()) {
            m_error = {{u"place"_s, expected.place}, {u"what"_s, u"overruled"_s}, {u"file"_s, list}, {u"type"_s, expected.type}, {u"app"_s, expected.app}};
            Q_EMIT changed();
            break;
        }
    }
    m_expected.clear();
}

void NgApps::refresh()
{
    forget();
    if (!busy() || m_apps.isEmpty()) {
        const auto trust = trustServices(0);
        m_apps = Uses::apps(KApplicationTrader::query([](const KService::Ptr &) {
            return true;
        }));
        QCollator collator;
        collator.setCaseSensitivity(Qt::CaseInsensitive);
        std::ranges::stable_sort(m_apps, [&collator](const Uses::App &a, const Uses::App &b) {
            const int order = collator.compare(a.shown->name(), b.shown->name());
            return order != 0 ? order < 0 : a.id() < b.id();
        });
    }
    // (once is enough, for the many questions that follow)
    const auto trust = trustServices(Always);
    m_store = {};
    for (const auto &id : {u"org.kde.discover"_s, u"org.gnome.Software"_s}) {
        const KService::Ptr service = KService::serviceByStorageId(id);
        if (service && !QStandardPaths::findExecutable(Uses::program(service)).isEmpty()) {
            m_store = service;
            break;
        }
    }

    QVariantList uses;
    for (const Uses::Use &use : Uses::all()) {
        uses.append(readUse(use));
    }
    const QVariantMap kind = readKind();
    if (m_error.value(u"what"_s) == "overruled"_L1 && !busy()) {
        const QString type = m_error.value(u"type"_s).toString(), app = m_error.value(u"app"_s).toString();
        const KService::Ptr now = holder(type);
        if ((now && now->storageId() == app) || Associations::chosen(type) != app || Associations::overruledBy(type).isEmpty()) {
            dismissError();
        }
    }
    if (uses != m_uses || kind != m_kind) {
        m_uses = uses;
        m_kind = kind;
        Q_EMIT changed();
    }
}

Uses::App NgApps::appOf(const KService::Ptr &service) const
{
    const auto found = std::ranges::find_if(m_apps, [&service](const Uses::App &app) {
        return app.has(service);
    });
    return found != m_apps.end() ? *found : Uses::App{.shown = service, .faces = {service}, .hidden = true};
}

KService::Ptr NgApps::holder(const QString &type) const
{
    const auto pending = m_pending.constFind(type);
    if (pending == m_pending.cend()) {
        return KApplicationTrader::preferredService(type);
    }
    return pending->isEmpty() ? KService::Ptr() : KService::serviceByStorageId(*pending);
}

QVariantMap NgApps::appMap(const Uses::App &app) const
{
    return {{u"id"_s, app.id()}, {u"name"_s, app.shown->name()}, {u"icon"_s, iconOf(app.shown)}};
}

QVariantMap NgApps::readUse(const Uses::Use &use)
{
    QVariantMap map{{u"id"_s, use.id}};
    KService::Ptr current;
    QString gone;
    QStringList fixed;
    QList<std::pair<Uses::Type, KService::Ptr>> now;
    const bool terminal = use.id == Terminal;

    if (terminal) {
        // as KTerminalLauncherJob goes: the launcher, else the command, else Konsole
        const KConfigGroup group = general();
        const QString id = group.readEntry("TerminalService");
        const QString command = group.readEntry("TerminalApplication");
        if (!id.isEmpty()) {
            current = KService::serviceByStorageId(id);
            gone = current ? QString() : Uses::nameOfGone(id);
        } else if (!command.isEmpty()) {
            const QStringList words = KShell::splitArgs(command);
            const QString name = words.isEmpty() ? command : QFileInfo(words.constFirst()).fileName();
            current = new KService(name, command, u"utilities-terminal"_s);
            for (const Uses::App &app : std::as_const(m_apps)) {
                if (Uses::madeFor(app, use) && Uses::program(app.shown) == name) {
                    current = app.shown;
                }
            }
        }
        if (!current) {
            current = KService::serviceByStorageId(Konsole);
        }
        map.insert(u"locked"_s, group.isEntryImmutable("TerminalService") || group.isEntryImmutable("TerminalApplication"));
    } else {
        for (const Uses::Type &type : use.types) {
            now.append({type, holder(type.name)});
            if (!current) {
                current = now.constLast().second;
            }
        }
        if (const QString chosen = Associations::chosen(use.types.constFirst().name); !chosen.isEmpty() && !KService::serviceByStorageId(chosen)) {
            gone = Uses::nameOfGone(chosen);
        }
        QStringList types;
        for (const Uses::Type &type : use.types) {
            types.append(type.name);
        }
        fixed = Associations::locked(types);
        map.insert(u"locked"_s, fixed.size() == types.size());
    }
    map.insert(u"gone"_s, gone);
    map.insert(u"standsIn"_s, !gone.isEmpty() && current && (terminal || now.constFirst().second));

    QString currentId;
    if (current) {
        const Uses::App app = appOf(current);
        currentId = app.id();
        map.insert(u"app"_s, appMap(app));
        if (m_welcome.value(use.id).isEmpty()) {
            m_welcome[use.id].insert(currentId);
        }

        struct Other {
            Uses::App app;
            QStringList labels;
            bool able;
            bool fixed;
        };
        QList<Other> others;
        QStringList orphans;
        for (const auto &[type, service] : std::as_const(now)) {
            if (!service) {
                if (!type.rare) {
                    orphans.append(type.label);
                }
                continue;
            }
            const Uses::App its = appOf(service);
            if (its.id() == currentId) {
                continue;
            }
            const bool kept = fixed.contains(type.name);
            const bool able = !kept && app.faceFor(type.name);
            if (type.rare && !able) {
                continue;
            }
            auto same = std::ranges::find_if(others, [&](const Other &other) {
                return other.app.id() == its.id() && other.able == able && other.fixed == kept;
            });
            if (same == others.end()) {
                same = others.insert(others.end(), {.app = its, .labels = {}, .able = able, .fixed = kept});
            }
            if (!same->labels.contains(type.label)) {
                same->labels.append(type.label);
            }
        }
        QVariantList list;
        for (const Other &other : std::as_const(others)) {
            QVariantMap entry = appMap(other.app);
            entry.insert(u"labels"_s, other.labels);
            entry.insert(u"able"_s, other.able);
            entry.insert(u"fixed"_s, other.fixed);
            list.append(entry);
        }
        map.insert(u"others"_s, list);
        orphans.removeDuplicates();
        map.insert(u"orphans"_s, orphans);
    }

    QVariantList apps;
    const auto add = [&](const Uses::App &app) {
        QStringList opens, misses;
        for (qsizetype i = 0; i < use.types.size(); ++i) {
            // (one that a list gives the type to opens it, whatever it says of itself)
            const Uses::Type &type = use.types.at(i);
            if (type.rare) {
                continue;
            }
            (app.faceFor(type.name) || app.has(now.at(i).second) ? opens : misses).append(type.label);
        }
        opens.removeDuplicates();
        misses.removeDuplicates();
        misses.removeIf([&opens](const QString &label) {
            return opens.contains(label);
        });
        const bool chosen = app.id() == currentId;
        // (one that opens odd kinds only cannot do it, as an editor that opens M3U plays no music: "What opens this kind of
        // file?" is for those)
        const bool able = terminal || app.faceFor(use.types.constFirst().name);
        const bool made = able && Uses::madeFor(app, use);
        if (!chosen && (app.hidden || !(terminal ? made : able))) {
            return;
        }
        QVariantMap entry = appMap(app);
        entry.insert(u"chosen"_s, chosen);
        entry.insert(u"made"_s, made || m_welcome.value(use.id).contains(app.id()));
        entry.insert(u"opens"_s, opens);
        entry.insert(u"misses"_s, misses);
        entry.insert(u"origin"_s, Uses::origin(app.shown));
        entry.insert(u"file"_s, app.id());
        apps.append(entry);
    };
    bool listed = currentId.isEmpty();
    for (const Uses::App &app : std::as_const(m_apps)) {
        listed = listed || app.id() == currentId;
        add(app);
    }
    if (!listed) {
        add(appOf(current)); // (one that this desktop does not show, or a command)
    }
    map.insert(u"apps"_s, apps);
    putUndo(map, use.id);
    return map;
}

QVariantMap NgApps::readKind()
{
    if (m_asked.text.isEmpty()) {
        return {{u"state"_s, QString()}};
    }
    QVariantMap map{{u"asked"_s, m_asked.text}, {u"state"_s, m_asked.missing ? u"missing"_s : m_asked.type.isEmpty() ? u"unknown"_s : u"known"_s}};
    if (m_asked.missing || m_asked.type.isEmpty()) {
        return map;
    }
    const QMimeType type = QMimeDatabase().mimeTypeForName(m_asked.type);
    map.insert(u"type"_s, m_asked.type);
    QString name = type.comment();
    if (!name.isEmpty()) {
        name[0] = name.at(0).toUpper();
    }
    map.insert(u"name"_s, name);
    map.insert(u"icon"_s, type.iconName());
    map.insert(u"genericIcon"_s, type.genericIconName());
    map.insert(u"program"_s, starts(type));
    map.insert(u"locked"_s, !Associations::locked({m_asked.type}).isEmpty());
    const QString chosen = Associations::chosen(m_asked.type);
    map.insert(u"gone"_s, !chosen.isEmpty() && !KService::serviceByStorageId(chosen) ? Uses::nameOfGone(chosen) : QString());

    const KService::List offers = KApplicationTrader::queryByMimeType(m_asked.type);
    const KService::Ptr current = holder(m_asked.type);
    const QString currentId = current ? appOf(current).id() : QString();
    QList<Uses::App> found;
    for (const KService::Ptr &service : offers) {
        const Uses::App app = appOf(service);
        const bool known = std::ranges::any_of(found, [&app](const Uses::App &other) {
            return other.id() == app.id();
        });
        if (!known && (!app.hidden || app.id() == currentId)) {
            found.append(app);
        }
    }
    // (in the order of the names, or the list would move under the pointer when one is chosen)
    QCollator collator;
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    std::ranges::stable_sort(found, [&collator](const Uses::App &a, const Uses::App &b) {
        const int order = collator.compare(a.shown->name(), b.shown->name());
        return order != 0 ? order < 0 : a.id() < b.id();
    });
    QVariantList apps;
    for (const Uses::App &app : std::as_const(found)) {
        QVariantMap entry = appMap(app);
        entry.insert(u"chosen"_s, app.id() == currentId);
        entry.insert(u"made"_s, true);
        entry.insert(u"origin"_s, Uses::origin(app.shown));
        entry.insert(u"file"_s, app.id());
        apps.append(entry);
        if (app.id() == currentId) {
            map.insert(u"app"_s, appMap(app));
        }
    }
    map.insert(u"apps"_s, apps);
    putUndo(map, Kind);
    return map;
}

void NgApps::choose(const QString &place, const QString &appId, bool everywhere)
{
    const auto trust = trustServices(Always);
    const auto found = std::ranges::find_if(m_apps, [&appId](const Uses::App &app) {
        return app.id() == appId;
    });
    if (found == m_apps.end()) {
        return;
    }
    const Uses::App app = *found;
    const bool forKind = place == Kind;
    const QVariantMap shown = forKind ? m_kind : [&] {
        for (const QVariant &use : std::as_const(m_uses)) {
            if (use.toMap().value(u"id"_s) == place) {
                return use.toMap();
            }
        }
        return QVariantMap();
    }();
    if (shown.isEmpty() || shown.value(u"locked"_s).toBool()) {
        return;
    }
    const QString before = shown.value(u"app"_s).toMap().value(u"id"_s).toString();

    Associations::Steps steps;
    QList<Associations::Wish> wishes;
    bool written = true;
    if (place == Terminal) {
        written = Associations::write(configFile(u"kdeglobals"_s),
                                      {{General, u"TerminalApplication"_s, Associations::textValue(app.shown->exec())}, {General, u"TerminalService"_s, Associations::textValue(app.id())}}, steps);
    } else {
        QStringList types;
        if (forKind) {
            types.append(m_asked.type);
        } else {
            const Uses::Use *use = Uses::find(place);
            for (const Uses::Type &type : use->types) {
                // (a kind of file that the user's list gives to another app was given to it on purpose; http and https go together)
                const KService::Ptr now = holder(type.name);
                if (everywhere || type.name.startsWith("x-scheme-handler/"_L1) || !now || appOf(now).id() == before || Associations::chosen(type.name) != now->storageId()) {
                    types.append(type.name);
                }
            }
            for (const Uses::Type &type : use->followers) {
                const KService::Ptr now = holder(type.name);
                if (!now || appOf(now).id() == before) {
                    types.append(type.name);
                }
            }
        }
        const QStringList fixed = Associations::locked(types);
        for (const QString &type : std::as_const(types)) {
            KService::Ptr face = app.faceFor(type);
            if (const KService::Ptr now = holder(type); !face && app.has(now)) {
                face = now; // (a list gives it the type, whatever it says of itself)
            }
            if (!face && forKind) {
                face = app.shown; // (the user has added it to this type by hand)
            }
            if (face && !fixed.contains(type)) {
                wishes.append({type, face->storageId()});
            }
        }
        if (wishes.isEmpty()) {
            return;
        }
        written = Associations::prefer(wishes, steps);
    }
    if (!written) {
        m_error = {{u"place"_s, place}, {u"what"_s, u"write"_s}};
        Q_EMIT changed();
        return;
    }
    m_error.clear();
    if (const KConfigGroup group = general(); place == "browser"_L1 && group.hasKey("BrowserApplication") && !group.isEntryImmutable("BrowserApplication")) {
        // (KDE neither writes nor reads it any more, xdg-settings and older programs do: if it is there, it must agree)
        const QString globals = configFile(u"kdeglobals"_s);
        if (!Associations::write(globals, {{General, u"BrowserApplication"_s, Associations::textValue(app.id())}}, steps)) {
            partly(place, globals);
        }
    }
    if (place == "mail"_L1) {
        // as KDE's page does, in the user's mail profile; no profile, nothing to keep in agreement
        const QString profiles = configFile(u"emaildefaults"_s);
        NgHistory::ConfigFile mail(profiles);
        const QString profile = mail.load() ? NgHistory::unescaped(mail.value(u"Defaults"_s, u"Profile"_s).raw) : QString();
        if (!profile.isEmpty()) {
            const QString group = "PROFILE_"_L1 + profile;
            const bool kmail = app.id() == "org.kde.kmail2.desktop"_L1;
            if (!Associations::write(profiles,
                                     {{group, u"ClientProgram"_s, Associations::textValue(kmail ? QString() : app.id())},
                                      {group, u"ClientTerminal"_s, Associations::textValue(app.shown->terminal() && !kmail ? u"true"_s : u"false"_s)}},
                                     steps)) {
                partly(place, profiles);
            }
        }
    }
    Undo undo{.place = undoPlace(place), .steps = steps, .appBefore = before, .app = app.id(), .held = {}};
    for (const Associations::Wish &wish : std::as_const(wishes)) {
        const KService::Ptr held = holder(wish.type);
        undo.held.insert(wish.type, held ? held->storageId() : QString());
    }
    if (Associations::stands(steps)) {
        m_undo.append(undo);
    }
    if (place != Terminal) {
        m_expected.removeIf([&place](const Expected &expected) {
            return expected.place == place;
        });
        for (const Associations::Wish &wish : std::as_const(wishes)) {
            m_expected.append({.place = place, .type = wish.type, .app = wish.app});
            m_pending.insert(wish.type, wish.app);
        }
        rebuild();
    }
    refresh();
    Q_EMIT changed();
}

QString NgApps::undoPlace(const QString &place) const
{
    return place == Kind ? Kind + u':' + m_asked.type : place;
}

qsizetype NgApps::standing(const QString &place) const
{
    // (what has been changed since cannot be taken back; it is kept, for that change may be undone in its turn)
    const QString its = undoPlace(place);
    qsizetype at = m_undo.size() - 1;
    while (at >= 0 && (m_undo.at(at).place != its || !Associations::stands(left(at)))) {
        --at;
    }
    return at;
}

Associations::Steps NgApps::left(qsizetype at) const
{
    Associations::Steps newer;
    for (qsizetype i = at + 1; i < m_undo.size(); ++i) {
        newer.append(m_undo.at(i).steps);
    }
    return Associations::own(m_undo.at(at).steps, newer);
}

void NgApps::forget()
{
    QList<Associations::Steps *> changes;
    for (Undo &undo : m_undo) {
        changes.append(&undo.steps);
    }
    Associations::forget(changes);
}

void NgApps::partly(const QString &place, const QString &path)
{
    m_error = {{u"place"_s, place}, {u"what"_s, u"partly"_s}, {u"file"_s, QFileInfo(path).fileName()}};
}

void NgApps::putUndo(QVariantMap &map, const QString &place) const
{
    const qsizetype at = standing(place);
    map.insert(u"canUndo"_s, at >= 0);
    if (at < 0) {
        return;
    }
    const Undo undo = m_undo.at(at);
    if (undo.appBefore != undo.app) {
        map.insert(u"undo"_s, nameOf(undo.appBefore));
        return;
    }
    // the app stayed, and took some types from others: named if they were of one alone
    QStringList labels, apps;
    const Uses::Use *use = Uses::find(place);
    for (const Uses::Type &type : use ? use->types : QList<Uses::Type>()) {
        const KService::Ptr held = KService::serviceByStorageId(undo.held.value(type.name));
        if (const QString id = held ? appOf(held).id() : QString(); !id.isEmpty() && id != undo.app) {
            labels.append(type.label);
            apps.append(id);
        }
    }
    labels.removeDuplicates();
    apps.removeDuplicates();
    if (apps.size() == 1) {
        map.insert(u"undo"_s, nameOf(apps.constFirst()));
        map.insert(u"undoKinds"_s, labels);
    }
}

QString NgApps::nameOf(const QString &appId) const
{
    const auto found = std::ranges::find_if(m_apps, [&appId](const Uses::App &app) {
        return app.id() == appId;
    });
    return found == m_apps.end() ? QString() : found->shown->name();
}

void NgApps::undo(const QString &place)
{
    const qsizetype at = standing(place);
    if (at < 0) {
        refresh();
        return;
    }
    Undo last = m_undo.at(at);
    last.steps = left(at);
    QStringList types;
    const Associations::Undone undone = Associations::undo(last.steps, types);
    if (undone == Associations::Undone::Nothing) {
        // (the rest of an undo in part: the file with the choices is as it was already)
        if (const QString path = last.steps.constFirst().path; place != Terminal && path != Associations::userList()) {
            partly(place, path);
        } else {
            m_error = {{u"place"_s, place}, {u"what"_s, u"write"_s}};
        }
        Q_EMIT changed();
        return;
    }
    m_undo.removeAt(at);
    m_error.clear();
    m_expected.removeIf([&place](const Expected &expected) {
        return expected.place == place;
    });
    if (place != Terminal) {
        for (auto held = last.held.cbegin(); held != last.held.cend(); ++held) {
            // (one that did not come back is with whom the list says)
            if (types.contains(held.key())) {
                m_pending.insert(held.key(), held.value());
            } else if (const QString chosen = Associations::chosen(held.key()); !chosen.isEmpty()) {
                m_pending.insert(held.key(), chosen);
            } else {
                m_pending.remove(held.key());
            }
        }
        rebuild();
    }
    if (undone == Associations::Undone::Partly) {
        // (the button stays, for the rest)
        partly(place, last.steps.constFirst().path);
        last.held.clear();
        m_undo.insert(at, last);
    }
    refresh();
    Q_EMIT changed();
}

void NgApps::dismissError()
{
    m_error.clear();
    Q_EMIT changed();
}

void NgApps::ask(const QString &text)
{
    const QString asked = text.trimmed();
    // (a missing file of that name was another question)
    if (asked == m_asked.text && !m_asked.missing) {
        return;
    }
    if (asked.startsWith(u'/') || asked.startsWith("~/"_L1) || asked.startsWith("file:"_L1)) {
        askFile(asked.startsWith("file:"_L1) ? QUrl(asked) : QUrl::fromLocalFile(KShell::tildeExpand(asked)));
        return;
    }
    Asked question{.text = asked, .type = {}, .missing = false};
    if (!asked.isEmpty()) {
        // "webp", ".webp", "*.webp" and "photo.webp" are the same question
        QString name = asked;
        while (name.startsWith(u'*') || name.startsWith(u'.')) {
            name.remove(0, 1);
        }
        const QMimeDatabase db;
        for (const QString &tried : {QString("x."_L1 + name), name}) {
            const QMimeType type = db.mimeTypeForFile(tried, QMimeDatabase::MatchExtension);
            if (type.isValid() && !type.isDefault()) {
                question.type = type.name();
                break;
            }
        }
    }
    setAsked(question);
}

void NgApps::setAsked(const Asked &asked)
{
    // (what went wrong, or may yet, was about another kind)
    if (asked.type != m_asked.type) {
        if (m_error.value(u"place"_s) == Kind) {
            dismissError();
        }
        m_expected.removeIf([](const Expected &expected) {
            return expected.place == Kind;
        });
    }
    m_asked = asked;
    refresh();
}

void NgApps::askFile(const QUrl &url)
{
    if (!url.isLocalFile()) {
        ask(url.fileName());
        return;
    }
    const QFileInfo file(url.toLocalFile());
    Asked question{.text = file.fileName().isEmpty() ? file.filePath() : file.fileName(), .type = {}, .missing = !file.exists()};
    if (file.exists()) {
        // (by its name and, if that says nothing, by what is in it: as when one opens it)
        const QMimeType type = QMimeDatabase().mimeTypeForFile(file);
        question.type = type.isDefault() ? QString() : type.name();
    }
    setAsked(question);
}

void NgApps::openStore(const QString &place)
{
    if (!m_store) {
        return;
    }
    const Uses::Use *use = Uses::find(place);
    const QString mime = place == Kind ? m_asked.type : use ? use->mime : QString();
    const bool discover = m_store->storageId().startsWith("org.kde.discover"_L1);
    const QString words = use && !use->words.isEmpty() ? use->words : QMimeDatabase().mimeTypeForName(mime).preferredSuffix();
    QStringList arguments = discover && !mime.isEmpty() ? QStringList{u"--mime"_s, mime} : discover ? QStringList{u"--search"_s, words} : QStringList{QString("--search="_L1 + words)};
    QStringList command = Uses::program(m_store).isEmpty() ? QStringList() : QStringList{Uses::program(m_store)};
    if (!command.isEmpty()) {
        QProcess::startDetached(command.constFirst(), arguments);
    }
}

void NgApps::openPage(const QString &pluginId)
{
    QProcess::startDetached(QCoreApplication::applicationFilePath(), {pluginId});
}

QVariantList NgApps::uses() const
{
    return m_uses;
}

QVariantMap NgApps::kind() const
{
    return m_kind;
}

QVariantMap NgApps::error() const
{
    return m_error;
}

QString NgApps::store() const
{
    return m_store ? m_store->name() : QString();
}

#include "moc_ngapps.cpp"
#include "ngapps.moc"
