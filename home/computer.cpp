/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "computer.h"
#include "batteries.h"
#include "powersettings.h"

#include <KUser>

#include <QDBusConnection>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusReply>
#include <QDBusServiceWatcher>
#include <QPointer>

using namespace Qt::StringLiterals;

namespace
{
const QString Host = u"org.freedesktop.hostname1"_s;
const QString HostPath = u"/org/freedesktop/hostname1"_s;
const QString UPower = u"org.freedesktop.UPower"_s;
const QString UPowerPath = u"/org/freedesktop/UPower"_s;
const QString Device = u"org.freedesktop.UPower.Device"_s;
const QString Properties = u"org.freedesktop.DBus.Properties"_s;
}

struct Computer::Round {
    explicit Round(Computer *computer)
        : computer(computer)
    {
    }
    // (the last answer lets it go)
    ~Round()
    {
        if (computer) {
            computer->finish(*this);
        }
    }
    QPointer<Computer> computer;
    QVariantMap host;
    QVariantMap upower;
    QVariantMap together;
    QList<QVariantMap> devices;
    bool enumerated = false;
    int stop = -1;
};

Computer::Computer(QObject *parent)
    : QObject(parent)
{
    m_later.setSingleShot(true);
    m_later.setInterval(150);
    connect(&m_later, &QTimer::timeout, this, &Computer::refresh);

    auto system = QDBusConnection::systemBus();
    system.connect(Host, HostPath, Properties, u"PropertiesChanged"_s, this, SLOT(later()));
    // (all its devices: no path)
    system.connect(UPower, QString(), Properties, u"PropertiesChanged"_s, this, SLOT(later()));
    system.connect(UPower, UPowerPath, UPower, u"DeviceAdded"_s, this, SLOT(later()));
    system.connect(UPower, UPowerPath, UPower, u"DeviceRemoved"_s, this, SLOT(later()));
    connect(new QDBusServiceWatcher(UPower, system, QDBusServiceWatcher::WatchForOwnerChange, this), &QDBusServiceWatcher::serviceOwnerChanged, this, &Computer::later);
    QDBusConnection::sessionBus().connect(PowerSettings::Service, PowerSettings::Path, PowerSettings::Service, u"chargeStopThresholdChanged"_s, this, SLOT(later()));
    refresh();
}

void Computer::later()
{
    if (!m_later.isActive()) { // (news that never end are looked at all the same)
        m_later.start();
    }
}

void Computer::refresh()
{
    if (m_round.lock()) {
        m_again = true;
        return;
    }
    const auto round = std::make_shared<Round>(this);
    m_round = round;

    // (this one is not running most of the time, and is there to be started by a question)
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(PowerSettings::getAll(Host, HostPath, Host), 5000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [watcher, round] {
        watcher->deleteLater();
        round->host = PowerSettings::mapOf(watcher->reply());
    });
    PowerSettings::ask(this, PowerSettings::getAll(UPower, UPowerPath, UPower), true, [round](const QDBusMessage &reply) {
        round->upower = PowerSettings::mapOf(reply);
    });
    PowerSettings::ask(this, PowerSettings::getAll(UPower, UPowerPath + u"/devices/DisplayDevice"_s, Device), true, [round](const QDBusMessage &reply) {
        round->together = PowerSettings::mapOf(reply);
    });
    PowerSettings::ask(this, QDBusMessage::createMethodCall(UPower, UPowerPath, UPower, u"EnumerateDevices"_s), true, [this, round](const QDBusMessage &reply) {
        const QDBusReply<QList<QDBusObjectPath>> found(reply);
        round->enumerated = found.isValid();
        const auto paths = found.isValid() ? found.value() : QList<QDBusObjectPath>();
        round->devices.resize(paths.size());
        for (qsizetype i = 0; i < paths.size(); ++i) {
            PowerSettings::ask(this, PowerSettings::getAll(UPower, paths[i].path(), Device), true, [round, i, path = paths[i].path()](const QDBusMessage &reply) {
                round->devices[i] = PowerSettings::mapOf(reply);
                round->devices[i].insert(u"path"_s, path);
            });
        }
    });
    PowerSettings::ask(this, QDBusMessage::createMethodCall(PowerSettings::Service, PowerSettings::Path, PowerSettings::Service, u"chargeStopThreshold"_s), false, [round](const QDBusMessage &reply) {
        const QDBusReply<int> stop(reply);
        round->stop = stop.isValid() ? stop.value() : -1;
    });
}

void Computer::finish(const Round &round)
{
    // (who is not there now may have been before: what it said of the chassis and the name still holds)
    if (!round.host.isEmpty()) {
        m_chassis = round.host.value(u"Chassis"_s).toString();
        m_prettyName = round.host.value(u"PrettyHostname"_s).toString().simplified();
    }
    QVariantMap battery;
    QVariantList accessories;
    if (round.enumerated) {
        const Batteries found = Batteries::read(round.devices, round.together, round.upower, round.stop);
        battery = found.main;
        accessories = found.others;
        const int stop = found.limit.value(u"stop"_s).toInt();
        if (!battery.isEmpty() && stop > 0 && stop < 100) {
            battery.insert(u"stop"_s, stop);
        }
    }
    m_lid = round.upower.value(u"LidIsPresent"_s, m_lid).toBool();
    m_battery = battery;
    m_accessories = accessories;
    m_ready = true;
    Q_EMIT changed();
    if (std::exchange(m_again, false)) {
        later();
    }
}

QString Computer::kindOf(const QString &chassis, bool lid, bool battery)
{
    static const QStringList carried{u"laptop"_s, u"convertible"_s, u"tablet"_s};
    return carried.contains(chassis) || (lid && battery) ? u"laptop"_s : u"desktop"_s;
}

QString Computer::firstOf(const QString &fullName)
{
    const QStringList words = fullName.simplified().split(u' ', Qt::SkipEmptyParts);
    for (const QString &word : words) {
        if (!word.endsWith(u'.')) { // ("Dott.")
            return word;
        }
    }
    return {};
}

bool Computer::ready() const
{
    return m_ready;
}

QString Computer::kind() const
{
    return kindOf(m_chassis, m_lid, !m_battery.isEmpty() && !m_battery.value(u"ups"_s).toBool());
}

QString Computer::prettyName() const
{
    return m_prettyName;
}

QString Computer::firstName() const
{
    static const QString name = firstOf(KUser().property(KUser::FullName).toString());
    return name;
}

QVariantMap Computer::battery() const
{
    return m_battery;
}

QVariantList Computer::accessories() const
{
    return m_accessories;
}

#include "moc_computer.cpp"
