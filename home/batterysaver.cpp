/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "batterysaver.h"

#include <KConfigGroup>
#include <KService>
#include <KSharedConfig>

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusPendingCallWatcher>
#include <QDBusReply>
#include <QDir>
#include <QFile>
#include <QThread>

#include <algorithm>
#include <cmath>

using namespace Qt::StringLiterals;

namespace
{
constexpr int Patience = 3000; // (milliseconds: a service that does not answer is one that cannot be read)
constexpr int Every = 4000;

const QString powerName = u"org.kde.Solid.PowerManagement"_s;
const QString powerPath = u"/org/kde/Solid/PowerManagement"_s;
const QString profilePath = u"/org/kde/Solid/PowerManagement/Actions/PowerProfile"_s;
const QString profileInterface = u"org.kde.Solid.PowerManagement.Actions.PowerProfile"_s;
const QString screenName = u"org.kde.ScreenBrightness"_s;
const QString screenPath = u"/org/kde/ScreenBrightness"_s;

QDBusMessage getAll(const QString &service, const QString &path, const QString &interface)
{
    QDBusMessage message = QDBusMessage::createMethodCall(service, path, u"org.freedesktop.DBus.Properties"_s, u"GetAll"_s);
    message.setArguments({interface});
    return message;
}

QVariantMap mapOf(const QDBusMessage &message)
{
    const QDBusReply<QVariantMap> reply(message);
    return reply.isValid() ? reply.value() : QVariantMap();
}

KSharedConfig::Ptr powerConfig()
{
    auto config = KSharedConfig::openConfig(u"powerdevilrc"_s);
    config->reparseConfiguration();
    return config;
}

KConfigGroup batteryGroup(const KSharedConfig::Ptr &config, const QString &name)
{
    return config->group(u"Battery"_s).group(name);
}
}

BatterySaver::BatterySaver(QObject *parent)
    : QObject(parent)
{
    m_timer.setInterval(Every);
    connect(&m_timer, &QTimer::timeout, this, &BatterySaver::read);
}

bool BatterySaver::ready() const
{
    return m_ready;
}

bool BatterySaver::hasBattery() const
{
    return m_hasBattery;
}

QVariantMap BatterySaver::facts() const
{
    return m_facts;
}

QVariantList BatterySaver::programs() const
{
    return m_programs;
}

bool BatterySaver::programsKnown() const
{
    return m_programsKnown;
}

QStringList BatterySaver::awake() const
{
    return m_awake;
}

bool BatterySaver::service() const
{
    return m_service;
}

QStringList BatterySaver::profiles() const
{
    return m_profiles;
}

QString BatterySaver::currentProfile() const
{
    return m_currentProfile;
}

int BatterySaver::brightness() const
{
    return m_brightnessNow >= 0 && m_brightnessMost > 0 ? qRound(100.0 * m_brightnessNow / m_brightnessMost) : -1;
}

bool BatterySaver::busy() const
{
    return m_busy;
}

bool BatterySaver::canUndo() const
{
    return m_canUndo;
}

QString BatterySaver::error() const
{
    return m_error;
}

QVariantMap BatterySaver::settings() const
{
    // (the values nobody set are PowerDevil's own: powerdevilsettingsdefaults.cpp)
    const auto config = powerConfig();
    const KConfigGroup screen = batteryGroup(config, u"Display"_s);
    const KConfigGroup performance = batteryGroup(config, u"Performance"_s);
    const KConfigGroup plugged = config->group(u"AC"_s).group(u"Display"_s);
    const bool locked = screen.isImmutable() || performance.isImmutable() || performance.isEntryImmutable("PowerProfile") || screen.isEntryImmutable("DisplayBrightness")
        || screen.isEntryImmutable("UseProfileSpecificDisplayBrightness") || screen.isEntryImmutable("DimDisplayWhenIdle") || screen.isEntryImmutable("DimDisplayIdleTimeoutSec")
        || screen.isEntryImmutable("TurnOffDisplayWhenIdle") || screen.isEntryImmutable("TurnOffDisplayIdleTimeoutSec");
    return {
        {u"profile"_s, performance.readEntry("PowerProfile", QString())},
        {u"brightness"_s, screen.readEntry("UseProfileSpecificDisplayBrightness", false) ? screen.readEntry("DisplayBrightness", 70) : -1},
        {u"dim"_s, screen.readEntry("DimDisplayWhenIdle", true) ? screen.readEntry("DimDisplayIdleTimeoutSec", 120) : 0},
        {u"off"_s, screen.readEntry("TurnOffDisplayWhenIdle", true) ? screen.readEntry("TurnOffDisplayIdleTimeoutSec", 300) : 0},
        {u"locked"_s, locked},
        {u"pluggedProfile"_s, config->group(u"AC"_s).group(u"Performance"_s).readEntry("PowerProfile", QString())},
        {u"pluggedBrightness"_s, plugged.readEntry("UseProfileSpecificDisplayBrightness", false) ? plugged.readEntry("DisplayBrightness", 70) : -1},
    };
}

void BatterySaver::start()
{
    m_times.clear();
    m_programs.clear();
    m_programsKnown = false;
    m_error.clear();
    read();
    m_timer.start();
}

void BatterySaver::stop()
{
    m_timer.stop();
    m_canUndo = false; // (the undo is the page's: a new visit starts from how things are)
}

void BatterySaver::ask(const QDBusMessage &message, bool system, const std::function<void(const QDBusMessage &)> &then)
{
    QDBusMessage question = message;
    question.setAutoStartService(false);
    const auto bus = system ? QDBusConnection::systemBus() : QDBusConnection::sessionBus();
    auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(question, Patience), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [watcher, then] {
        watcher->deleteLater();
        then(watcher->reply());
    });
}

void BatterySaver::read()
{
    readPrograms();
    readScreen();
    // (UPower's sum of the computer's own batteries, without those of mice and phones)
    ask(getAll(u"org.freedesktop.UPower"_s, u"/org/freedesktop/UPower/devices/DisplayDevice"_s, u"org.freedesktop.UPower.Device"_s), true, [this](const QDBusMessage &message) {
        const QVariantMap device = mapOf(message);
        m_ready = true;
        m_hasBattery = device.value(u"Type"_s).toUInt() == 2 && device.value(u"IsPresent"_s).toBool();
        m_facts.clear();
        if (m_hasBattery) {
            m_facts.insert(u"percent"_s, qRound(device.value(u"Percentage"_s).toDouble()));
            const uint state = device.value(u"State"_s).toUInt();
            if (state != 0) {
                const bool onBattery = state == 2 || state == 3 || state == 6; // (discharging, empty, about to)
                m_facts.insert(u"onBattery"_s, onBattery);
                // (while it charges, the rate is what goes in: it says nothing about what is being used)
                const double watts = device.value(u"EnergyRate"_s).toDouble();
                if (onBattery && watts > 0) {
                    m_facts.insert(u"watts"_s, watts);
                }
                const qlonglong seconds = device.value(u"TimeToEmpty"_s).toLongLong();
                if (onBattery && seconds > 0) {
                    m_facts.insert(u"seconds"_s, seconds);
                }
            }
        }
        Q_EMIT changed();
    });
    ask(QDBusMessage::createMethodCall(powerName, profilePath, profileInterface, u"profileChoices"_s), false, [this](const QDBusMessage &message) {
        const QDBusReply<QStringList> reply(message);
        m_profiles = reply.isValid() ? reply.value() : QStringList();
        Q_EMIT changed();
    });
    ask(QDBusMessage::createMethodCall(powerName, profilePath, profileInterface, u"currentProfile"_s), false, [this](const QDBusMessage &message) {
        const QDBusReply<QString> reply(message);
        m_currentProfile = reply.isValid() ? reply.value() : QString();
        Q_EMIT changed();
    });
    ask(QDBusMessage::createMethodCall(powerName, powerPath, powerName, u"currentProfile"_s), false, [this](const QDBusMessage &message) {
        m_service = message.type() == QDBusMessage::ReplyMessage;
        Q_EMIT changed();
    });
    ask(getAll(powerName + u".PolicyAgent"_s, powerPath + u"/PolicyAgent"_s, powerName + u".PolicyAgent"_s), false, [this](const QDBusMessage &message) {
        m_awake.clear();
        const QVariant value = mapOf(message).value(u"ActiveInhibitions"_s);
        if (value.canConvert<QDBusArgument>()) {
            const auto list = value.value<QDBusArgument>();
            if (list.currentType() == QDBusArgument::ArrayType) {
                list.beginArray();
                while (!list.atEnd()) {
                    QString what;
                    QString who;
                    QString why;
                    QString mode;
                    uint flags = 0;
                    list.beginStructure();
                    list >> what >> who >> why >> mode >> flags;
                    list.endStructure();
                    const auto service = KService::serviceByDesktopName(who);
                    const QString name = service ? service->name() : who;
                    if (!name.isEmpty() && !m_awake.contains(name)) {
                        m_awake.append(name);
                    }
                }
                list.endArray();
            }
        }
        Q_EMIT changed();
    });
}

void BatterySaver::readScreen()
{
    ask(getAll(screenName, screenPath, screenName), false, [this](const QDBusMessage &message) {
        const QStringList displays = mapOf(message).value(u"DisplaysDBusNames"_s).toStringList();
        if (!displays.contains(m_display)) {
            m_display.clear();
            m_brightnessNow = -1;
            Q_EMIT changed();
        }
        for (const QString &display : displays) {
            ask(getAll(screenName, screenPath + u'/' + display, screenName + u".Display"_s), false, [this, display](const QDBusMessage &message) {
                const QVariantMap screen = mapOf(message);
                // (the first of the computer's own: those of the others do not run on its battery)
                if (screen.value(u"IsInternal"_s).toBool() && (m_display.isEmpty() || m_display == display)) {
                    m_display = display;
                    m_brightnessNow = screen.value(u"Brightness"_s, -1).toInt();
                    m_brightnessMost = screen.value(u"MaxBrightness"_s).toInt();
                    Q_EMIT changed();
                }
            });
        }
    });
}

QString BatterySaver::sessionFolder()
{
    // ("0::/user.slice/user-1000.slice/user@1000.service/app.slice/…": the programs of the session are in app.slice)
    QFile file(u"/proc/self/cgroup"_s);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    const QString path = QString::fromUtf8(file.readAll()).section(u"::"_s, 1).section(u'\n', 0, 0);
    const qsizetype manager = path.indexOf("/user@"_L1);
    const qsizetype end = manager < 0 ? -1 : path.indexOf(u'/', manager + 1);
    return end < 0 ? QString() : QString(u"/sys/fs/cgroup"_s + path.left(end) + u"/app.slice"_s);
}

QString BatterySaver::programOf(const QString &unit)
{
    // app[-<launcher>]-<program>-<number>.scope, or app[-<launcher>]-<program>[@<number>].service, where a "-" of the
    // names is written \x2d (systemd's naming for desktop environments)
    if (!unit.startsWith("app-"_L1)) {
        return {};
    }
    QString name;
    if (unit.endsWith(".scope"_L1)) {
        name = unit.chopped(6).section(u'-', 1, -2);
    } else if (unit.endsWith(".service"_L1)) {
        name = unit.chopped(8).section(u'@', 0, 0).section(u'-', 1);
    }
    name = name.section(u'-', -1);
    QByteArray plain;
    const QByteArray raw = name.toUtf8();
    for (qsizetype i = 0; i < raw.size(); ++i) {
        bool ok = false;
        const char byte = raw.mid(i, 2) == "\\x" ? char(raw.mid(i + 2, 2).toInt(&ok, 16)) : 0;
        plain += ok ? byte : raw.at(i);
        i += ok ? 3 : 0;
    }
    return QString::fromUtf8(plain);
}

QHash<QString, quint64> BatterySaver::processorTimes(const QString &folder)
{
    QHash<QString, quint64> times;
    if (folder.isEmpty()) {
        return times;
    }
    const QStringList units = QDir(folder).entryList({u"app-*"_s}, QDir::Dirs);
    for (const QString &unit : units) {
        const QString program = programOf(unit);
        QFile file(folder + u'/' + unit + u"/cpu.stat"_s);
        if (program.isEmpty() || !file.open(QIODevice::ReadOnly)) {
            continue;
        }
        const QByteArrayList lines = file.readAll().split('\n');
        for (const QByteArray &line : lines) {
            if (line.startsWith("usage_usec ")) {
                times[program] += line.mid(11).toULongLong();
            }
        }
    }
    return times;
}

void BatterySaver::readPrograms()
{
    const QHash<QString, quint64> times = processorTimes(sessionFolder());
    if (!m_times.isEmpty() && m_sinceTimes.elapsed() > 1000) {
        const double all = 1000.0 * m_sinceTimes.elapsed() * QThread::idealThreadCount();
        QVariantList found;
        for (auto it = times.cbegin(); it != times.cend(); ++it) {
            // (one that has just started, or that was closed and opened again, is counted from the next time)
            const auto before = m_times.constFind(it.key());
            if (before == m_times.cend() || *before > *it) {
                continue;
            }
            const double share = (*it - *before) / all;
            const auto service = KService::serviceByDesktopName(it.key());
            // (less than one in a hundred is a program at rest; without a name it is not one the user knows)
            if (share >= 0.01 && service && !service->name().isEmpty()) {
                found.append(QVariantMap{{u"name"_s, service->name()}, {u"icon"_s, service->icon()}, {u"share"_s, std::min(1.0, share)}});
            }
        }
        std::sort(found.begin(), found.end(), [](const QVariant &a, const QVariant &b) {
            return a.toMap()[u"share"_s].toDouble() > b.toMap()[u"share"_s].toDouble();
        });
        m_programs = found.mid(0, 4);
        m_programsKnown = true;
        Q_EMIT programsChanged();
    }
    m_times = times;
    m_sinceTimes.start();
}

void BatterySaver::setBusy(bool busy)
{
    m_busy = busy;
    Q_EMIT changed();
}

bool BatterySaver::write(const QList<std::pair<std::pair<QString, QString>, QString>> &entries)
{
    const auto config = powerConfig();
    // the user's own file alone, to tell a value set by hand from the system's
    const KConfig own(u"powerdevilrc"_s, KConfig::SimpleConfig);
    m_before.clear();
    for (const auto &[place, value] : entries) {
        KConfigGroup group = batteryGroup(config, place.first);
        if (group.isEntryImmutable(place.second)) {
            return false;
        }
        m_before.append({place.first, place.second, group.readEntry(place.second, QString()), own.group(u"Battery"_s).group(place.first).hasKey(place.second)});
    }
    for (const auto &[place, value] : entries) {
        batteryGroup(config, place.first).writeEntry(place.second, value, KConfig::Notify);
    }
    // (read again from the disk: what is told as done is there. With the system's own values: one that is the same as
    // theirs is not written in the user's file)
    if (config->sync()) {
        const KConfig written(u"powerdevilrc"_s);
        if (std::all_of(entries.cbegin(), entries.cend(), [&written](const auto &entry) {
                return written.group(u"Battery"_s).group(entry.first.first).readEntry(entry.first.second, QString()) == entry.second;
            })) {
            return true;
        }
    }
    putBack(config); // (not half of it)
    return false;
}

bool BatterySaver::putBack(const KSharedConfig::Ptr &config)
{
    for (const Entry &entry : std::as_const(m_before)) {
        KConfigGroup group = batteryGroup(config, entry.group);
        if (entry.own) {
            group.writeEntry(entry.key, entry.before, KConfig::Notify);
        } else {
            group.revertToDefault(entry.key, KConfig::Notify);
        }
    }
    return config->sync();
}

void BatterySaver::tellService(const std::function<void()> &then)
{
    // (as KDE's own page does: PowerDevil reads its settings again and applies them)
    ask(QDBusMessage::createMethodCall(powerName, powerPath, powerName, u"refreshStatus"_s), false, [this, then](const QDBusMessage &message) {
        m_service = message.type() == QDBusMessage::ReplyMessage;
        m_error = m_service ? QString() : u"service"_s;
        // (it answers before the profile and the brightness have really changed)
        QTimer::singleShot(600, this, then);
    });
}

void BatterySaver::apply(const QVariantMap &wanted)
{
    if (m_busy || wanted.isEmpty()) {
        return;
    }
    QList<std::pair<std::pair<QString, QString>, QString>> entries;
    const auto put = [&entries](const QString &group, const QString &key, const QString &value) {
        entries.append({{group, key}, value});
    };
    const auto yes = [](bool on) {
        return on ? u"true"_s : u"false"_s;
    };
    if (wanted.contains(u"profile"_s)) {
        put(u"Performance"_s, u"PowerProfile"_s, wanted[u"profile"_s].toString());
    }
    if (wanted.contains(u"brightness"_s)) {
        const int percent = wanted[u"brightness"_s].toInt();
        put(u"Display"_s, u"UseProfileSpecificDisplayBrightness"_s, yes(percent >= 0));
        if (percent >= 0) {
            // (never so dark that the way back cannot be seen)
            put(u"Display"_s, u"DisplayBrightness"_s, QString::number(std::clamp(percent, 5, 100)));
        }
    }
    const std::pair<QString, std::pair<QString, QString>> times[] = {{u"dim"_s, {u"DimDisplayWhenIdle"_s, u"DimDisplayIdleTimeoutSec"_s}},
                                                                     {u"off"_s, {u"TurnOffDisplayWhenIdle"_s, u"TurnOffDisplayIdleTimeoutSec"_s}}};
    for (const auto &[name, keys] : times) {
        if (wanted.contains(name)) {
            const int seconds = wanted[name].toInt();
            put(u"Display"_s, keys.first, yes(seconds > 0));
            if (seconds > 0) {
                put(u"Display"_s, keys.second, QString::number(seconds));
            }
        }
    }
    m_applied = wanted;
    m_profileBefore = m_currentProfile;
    m_brightnessBefore = m_brightnessNow;
    m_error.clear();
    if (!write(entries)) {
        m_error = u"write"_s;
        Q_EMIT changed();
        return;
    }
    m_canUndo = true;
    setBusy(true);
    tellService([this] {
        read();
        setBusy(false);
    });
}

void BatterySaver::undo()
{
    if (!m_canUndo || m_busy) {
        return;
    }
    m_canUndo = false;
    m_error.clear();
    if (!putBack(powerConfig())) {
        m_error = u"write"_s;
        Q_EMIT changed();
        return;
    }
    m_before.clear();
    setBusy(true);
    tellService([this] {
        // Without a value of its own PowerDevil leaves the profile and the brightness where they are: they go back by
        // hand, but only if they still are what was asked here (the user may have moved them since).
        ask(QDBusMessage::createMethodCall(powerName, profilePath, profileInterface, u"currentProfile"_s), false, [this](const QDBusMessage &message) {
            const QDBusReply<QString> reply(message);
            const QString asked = m_applied.value(u"profile"_s).toString();
            if (reply.isValid() && !asked.isEmpty() && reply.value() == asked && !m_profileBefore.isEmpty() && m_profileBefore != asked) {
                putBackNow(m_profileBefore, -1);
            }
        });
        if (!m_display.isEmpty() && m_applied.value(u"brightness"_s, -1).toInt() >= 0 && m_brightnessBefore >= 0) {
            ask(getAll(screenName, screenPath + u'/' + m_display, screenName + u".Display"_s), false, [this](const QDBusMessage &message) {
                const int now = mapOf(message).value(u"Brightness"_s, -1).toInt();
                const int asked = int(std::round(std::max(5, m_applied[u"brightness"_s].toInt()) / 100.0 * m_brightnessMost));
                if (now >= 0 && std::abs(now - asked) <= 1 && now != m_brightnessBefore) {
                    putBackNow({}, m_brightnessBefore);
                }
            });
        }
        QTimer::singleShot(600, this, [this] {
            read();
            setBusy(false);
        });
    });
}

void BatterySaver::putBackNow(const QString &profile, int brightness)
{
    QDBusMessage message;
    if (!profile.isEmpty()) {
        message = QDBusMessage::createMethodCall(powerName, profilePath, profileInterface, u"setProfile"_s);
        message.setArguments({profile});
    } else {
        message = QDBusMessage::createMethodCall(screenName, screenPath + u'/' + m_display, screenName + u".Display"_s, u"SetBrightness"_s);
        message.setArguments({brightness, 1u}); // (without the notice on the screen)
    }
    ask(message, false, [this](const QDBusMessage &) {
        read();
    });
}

#include "moc_batterysaver.cpp"
