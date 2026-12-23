/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "checks.h"

#include <KConfig>
#include <KConfigGroup>
#include <KPluginMetaData>
#include <KSharedConfig>

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusReply>
#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QStandardPaths>
#include <QStorageInfo>

#include <memory>

using namespace Qt::StringLiterals;

namespace
{
constexpr int Patience = 1500; // (milliseconds: a service that does not answer is one that cannot be read)

// one round of questions: the facts are given when every answer has come, or has not come in time
struct Round {
    QObject *context;
    std::function<void(const QVariantMap &)> done;
    QVariantMap facts;
    int waiting = 1;

    void add(const QString &name, const QVariantMap &fact)
    {
        if (!fact.isEmpty()) {
            facts.insert(name, fact);
        }
    }
    void answered()
    {
        if (--waiting == 0) {
            done(facts);
        }
    }
};
using RoundPtr = std::shared_ptr<Round>;

// the answer goes to "then", an error too; the questions made there belong to the same round
void ask(const RoundPtr &round, const QDBusConnection &bus, const QString &service, const QString &path, const QString &interface, const QString &method, const QVariantList &arguments, const std::function<void(const QDBusMessage &)> &then, bool start = false)
{
    QDBusMessage message = QDBusMessage::createMethodCall(service, path, interface, method);
    message.setAutoStartService(start);
    message.setArguments(arguments);
    ++round->waiting;
    // (the watcher goes with the context, and nothing is called after that)
    auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(message, Patience), round->context);
    QObject::connect(watcher, &QDBusPendingCallWatcher::finished, round->context, [round, watcher, then] {
        watcher->deleteLater();
        then(watcher->reply());
        round->answered();
    });
}

void askProperties(const RoundPtr &round, const QDBusConnection &bus, const QString &service, const QString &path, const QString &interface, const std::function<void(const QVariantMap &)> &then, bool start = false)
{
    ask(round, bus, service, path, u"org.freedesktop.DBus.Properties"_s, u"GetAll"_s, {interface}, [then](const QDBusMessage &message) {
        const QDBusReply<QVariantMap> reply(message);
        then(reply.isValid() ? reply.value() : QVariantMap());
    }, start);
}

// (asked to the bus itself, which always answers)
bool isRunning(const QDBusConnection &bus, const QString &service)
{
    return bus.isConnected() && bus.interface() && bus.interface()->isServiceRegistered(service).value();
}

void nightLight(const RoundPtr &round)
{
    askProperties(round, QDBusConnection::sessionBus(), u"org.kde.KWin"_s, u"/org/kde/KWin/NightLight"_s, u"org.kde.KWin.NightLight"_s, [round](const QVariantMap &kwin) {
        if (!kwin.value(u"available"_s).toBool()) {
            return; // (no KWin, or a screen that cannot do it)
        }
        const KConfig config(u"kwinrc"_s, KConfig::CascadeConfig);
        round->add(u"nightLight"_s, {{u"ok"_s, kwin.value(u"enabled"_s).toBool()}, {u"always"_s, config.group(u"NightColor"_s).readEntry("Mode", QString()) == "Constant"_L1}});
    });
}

QVariantMap screenLock()
{
    if (QStandardPaths::findExecutable(u"kwin_wayland"_s).isEmpty() && !isRunning(QDBusConnection::sessionBus(), u"org.kde.screensaver"_s)) {
        return {}; // (not Plasma's screen lock)
    }
    const KConfig config(u"kscreenlockerrc"_s, KConfig::CascadeConfig);
    const KConfigGroup daemon = config.group(u"Daemon"_s);
    const double minutes = daemon.readEntry("Timeout", 5.0);
    const bool on = daemon.readEntry("Autolock", true) && minutes > 0;
    // (below zero, or with "Lock" off, the time to come back without one never ends)
    const bool password = daemon.readEntry("RequirePassword", true) && daemon.readEntry("Lock", true) && daemon.readEntry("LockGrace", 5) >= 0;
    return {{u"ok"_s, on && password},
            {u"on"_s, on},
            {u"minutes"_s, minutes},
            {u"locked"_s, daemon.isEntryImmutable("Autolock")}};
}

void battery(const RoundPtr &round)
{
    const auto bus = QDBusConnection::systemBus();
    static const QString power = u"org.freedesktop.UPower"_s;
    ask(round, bus, power, u"/org/freedesktop/UPower"_s, power, u"EnumerateDevices"_s, {}, [round, bus](const QDBusMessage &message) {
        const QDBusReply<QList<QDBusObjectPath>> devices(message);
        const auto paths = devices.isValid() ? devices.value() : QList<QDBusObjectPath>();
        // the worst of the computer's own batteries (a mouse's or a phone's is not one of them)
        for (const QDBusObjectPath &path : paths) {
            askProperties(round, bus, power, path.path(), u"org.freedesktop.UPower.Device"_s, [round](const QVariantMap &device) {
                const int capacity = qRound(device.value(u"Capacity"_s).toDouble());
                if (device.value(u"Type"_s).toUInt() != 2 || !device.value(u"PowerSupply"_s).toBool() || !device.value(u"IsPresent"_s).toBool() || capacity <= 0) {
                    return;
                }
                const QVariantMap other = round->facts.value(u"battery"_s).toMap();
                if (other.isEmpty() || capacity < other.value(u"capacity"_s).toInt()) {
                    round->add(u"battery"_s, {{u"capacity"_s, capacity}, {u"ok"_s, capacity >= 80}});
                }
            });
        }
    });
}

QVariantMap disk()
{
    // the fuller of the two that matter: the system's and the one with the user's files
    QVariantMap found;
    double least = 2;
    for (const QString &path : {QDir::homePath(), QDir::rootPath()}) {
        const QStorageInfo storage(path);
        if (!storage.isValid() || !storage.isReady() || storage.bytesTotal() <= 0 || storage.isReadOnly()) {
            continue;
        }
        const double share = double(storage.bytesAvailable()) / storage.bytesTotal();
        if (share < least) {
            least = share;
            const double free = storage.bytesAvailable();
            found = {{u"free"_s, free}, {u"total"_s, double(storage.bytesTotal())}, {u"ok"_s, free >= 5e9 && (share >= 0.1 || free >= 5e10)}};
        }
    }
    return found;
}

void firewall(const RoundPtr &round)
{
    // read only: it is the system's, and turning it on is up to who manages the computer
    const auto bus = QDBusConnection::systemBus();
    if (isRunning(bus, u"org.fedoraproject.FirewallD1"_s)) {
        round->add(u"firewall"_s, {{u"ok"_s, true}});
        return;
    }
    // "Off" only when it is there and stopped, and no other firewall is at work in its place. When systemd does not
    // answer, or another one runs whose rules we cannot read, nothing is said.
    struct States {
        QHash<QString, QString> of;
    };
    const auto states = std::make_shared<States>();
    const QList<std::pair<QString, QString>> questions{{u"firewalld"_s, u"LoadState"_s}, {u"firewalld"_s, u"ActiveState"_s}, {u"ufw"_s, u"ActiveState"_s}, {u"nftables"_s, u"ActiveState"_s}, {u"iptables"_s, u"ActiveState"_s}};
    for (const auto &[unit, property] : questions) {
        // (a QString at once: the sum of two is only a promise that holds references, and they would be gone by then)
        ask(round, bus, u"org.freedesktop.systemd1"_s, u"/org/freedesktop/systemd1/unit/%1_2eservice"_s.arg(unit), u"org.freedesktop.DBus.Properties"_s, u"Get"_s,
            {u"org.freedesktop.systemd1.Unit"_s, property}, [round, states, count = questions.size(), name = QString(unit + property)](const QDBusMessage &message) {
                const QDBusReply<QVariant> reply(message);
                states->of.insert(name, reply.isValid() ? reply.value().toString() : QString());
                if (states->of.size() < count) {
                    return;
                }
                const auto stopped = [&states](const QString &unit) {
                    const QString state = states->of.value(unit + u"ActiveState"_s);
                    return state == "inactive"_L1 || state == "failed"_L1;
                };
                if (states->of.value(u"firewalldActiveState"_s) == "active"_L1) {
                    round->add(u"firewall"_s, {{u"ok"_s, true}});
                } else if (states->of.value(u"firewalldLoadState"_s) == "loaded"_L1 && stopped(u"firewalld"_s) && stopped(u"ufw"_s) && stopped(u"nftables"_s) && stopped(u"iptables"_s)) {
                    round->add(u"firewall"_s, {{u"ok"_s, false}});
                }
            });
    }
}

void clock(const RoundPtr &round)
{
    // (systemd's service for the clock is there only while somebody asks: it is started, and goes by itself)
    static const QString service = u"org.freedesktop.timedate1"_s;
    askProperties(round, QDBusConnection::systemBus(), service, u"/org/freedesktop/timedate1"_s, service, [round](const QVariantMap &clock) {
        // (with no program to set it from the network there is nothing to turn on)
        if (clock.value(u"CanNTP"_s).toBool()) {
            round->add(u"clock"_s, {{u"ok"_s, clock.value(u"NTP"_s).toBool()}});
        }
    }, true);
}

QVariantMap updates()
{
    // Only what is already downloaded (PackageKit leaves a mark). Whether there are others is known only by asking the
    // network: nothing is said about it. They are installed at the next restart only if that was asked for as well,
    // which is another mark, the one the system looks at when it starts.
    if (!QFileInfo::exists(u"/var/lib/PackageKit/prepared-update"_s)) {
        return {};
    }
    const QFileInfo trigger(u"/system-update"_s);
    return {{u"ok"_s, false}, {u"atRestart"_s, trigger.exists() || trigger.isSymLink()}};
}

QVariantMap fileSearch()
{
    if (!KPluginMetaData::findPluginById(u"plasma/kcms/systemsettings"_s, u"kcm_baloofile"_s).isValid()) {
        return {};
    }
    const KConfig config(u"baloofilerc"_s, KConfig::CascadeConfig);
    return {{u"ok"_s, config.group(u"Basic Settings"_s).readEntry("Indexing-Enabled", true)},
            {u"contents"_s, !config.group(u"General"_s).readEntry("only basic indexing", false)}};
}

QVariantMap backup()
{
    // Kup, KDE's own backup program, if it is installed
    if (!KPluginMetaData::findPluginById(u"plasma/kcms/systemsettings"_s, u"kcm_kup"_s).isValid()) {
        return {};
    }
    const KConfig config(u"kuprc"_s, KConfig::SimpleConfig);
    return {{u"ok"_s, config.group(u"Kup settings"_s).readEntry("Backups enabled", false) && config.group(u"Kup settings"_s).readEntry("Number of backup plans", 0) > 0}};
}
}

void NgChecks::read(QObject *context, const std::function<void(const QVariantMap &)> &done)
{
    const auto round = std::make_shared<Round>(Round{context, done, {}});
    nightLight(round);
    battery(round);
    firewall(round);
    clock(round);
    round->add(u"updates"_s, updates());
    round->add(u"lock"_s, screenLock());
    round->add(u"disk"_s, disk());
    round->add(u"backup"_s, backup());
    round->add(u"search"_s, fileSearch());
    round->answered(); // (all the questions are made)
}

bool NgChecks::turnOnNightLight()
{
    const auto config = KSharedConfig::openConfig(u"kwinrc"_s);
    config->reparseConfiguration();
    KConfigGroup group = config->group(u"NightColor"_s);
    if (group.isEntryImmutable("Active")) {
        return false;
    }
    group.writeEntry("Active", true, KConfig::Notify);
    return config->sync();
}

bool NgChecks::turnOnScreenLock(QObject *context, const std::function<void(bool)> &heard)
{
    const auto config = KSharedConfig::openConfig(u"kscreenlockerrc"_s);
    config->reparseConfiguration();
    KConfigGroup group = config->group(u"Daemon"_s);
    if (group.isEntryImmutable("Autolock")) {
        return false;
    }
    group.writeEntry("Autolock", true, KConfig::Notify);
    if (group.readEntry("Timeout", 5.0) <= 0) {
        group.writeEntry("Timeout", 5, KConfig::Notify);
    }
    if (!config->sync()) {
        return false;
    }
    // (as KDE's page does: who locks the screen reads it again)
    QDBusMessage message = QDBusMessage::createMethodCall(u"org.kde.screensaver"_s, u"/ScreenSaver"_s, u"org.kde.screensaver"_s, u"configure"_s);
    message.setAutoStartService(false);
    if (!context) {
        QDBusConnection::sessionBus().send(message);
        return true;
    }
    // (it answers when it has)
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message, Patience), context);
    QObject::connect(watcher, &QDBusPendingCallWatcher::finished, context, [watcher, heard] {
        watcher->deleteLater();
        heard(!watcher->isError());
    });
    return true;
}

namespace
{
const QString ProgramGroup = u"Checkup"_s;
constexpr auto IgnoredKey = "Ignored";
// The facts that are to be told again, but are still in the file, which could not be written. On the program: the home and the page
// are two modules, and each has its own copy of what is here.
constexpr auto Untold = "_ng_checkup_untold";

QStringList inFile()
{
    return KSharedConfig::openConfig()->group(ProgramGroup).readEntry(IgnoredKey, QStringList());
}

bool writeIgnored(const QStringList &facts)
{
    const auto config = KSharedConfig::openConfig();
    KConfigGroup group = config->group(ProgramGroup);
    if (group.isEntryImmutable(IgnoredKey)) {
        return false;
    }
    const QStringList before = inFile();
    const auto put = [&group](const QStringList &list) {
        if (list.isEmpty()) {
            group.deleteEntry(IgnoredKey);
        } else {
            group.writeEntry(IgnoredKey, list);
        }
    };
    put(facts);
    // (read again from the disk: what is told as done is there)
    if (!config->sync() || KConfig(config->name(), KConfig::SimpleConfig).group(ProgramGroup).readEntry(IgnoredKey, QStringList()) != facts) {
        put(before);
        return false;
    }
    qApp->setProperty(Untold, QVariant());
    return true;
}
}

QStringList NgChecks::ignored()
{
    QStringList facts = inFile();
    facts.removeIf([untold = qApp->property(Untold).toStringList()](const QString &key) {
        return untold.contains(key);
    });
    return facts;
}

QStringList NgChecks::stillIgnored(const QVariantMap &facts)
{
    QStringList left = ignored();
    left.removeIf([&facts](const QString &key) {
        if (key == "bluetooth"_L1 || key == "nightLight"_L1) {
            return false;
        }
        // (there is a fact about the updates only while there are some; any other that is missing could not be read)
        return facts.contains(key) ? facts.value(key).toMap().value(u"ok"_s).toBool() : key == "updates"_L1;
    });
    // (what is fixed by who manages the computer stays so)
    if (QStringList all = inFile(); left != all && !writeIgnored(left) && !KSharedConfig::openConfig()->group(ProgramGroup).isEntryImmutable(IgnoredKey)) {
        all.removeIf([&left](const QString &key) {
            return left.contains(key);
        });
        qApp->setProperty(Untold, all);
    }
    return left;
}

bool NgChecks::setIgnored(const QString &fact, bool on)
{
    QStringList facts = ignored();
    if (facts.contains(fact) == on) {
        return true;
    }
    if (on) {
        facts.append(fact);
    } else {
        facts.removeAll(fact);
    }
    return writeIgnored(facts);
}
