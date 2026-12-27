/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "computerparts.h"

#include <QCoreApplication>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusError>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusReply>
#include <QDBusServiceWatcher>
#include <QDBusVariant>
#include <QDir>
#include <QFile>
#include <QPointer>

#include <algorithm>
#include <array>
#include <memory>

using namespace Qt::StringLiterals;

namespace
{
const QString Properties = u"org.freedesktop.DBus.Properties"_s;
const QString UPower = u"org.freedesktop.UPower"_s;
const QString UPowerPath = u"/org/freedesktop/UPower"_s;
const QString UPowerDevice = u"org.freedesktop.UPower.Device"_s;
const QString KWin = u"org.kde.KWin"_s;
const QString DevicesPath = u"/org/kde/KWin/InputDevice"_s;
const QString DevicesManager = u"org.kde.KWin.InputDeviceManager"_s;
const QString NetworkManager = u"org.freedesktop.NetworkManager"_s;
const QString NetworkManagerPath = u"/org/freedesktop/NetworkManager"_s;
const QString BlueZ = u"org.bluez"_s;
const QString Objects = u"org.freedesktop.DBus.ObjectManager"_s;
constexpr int Patience = 5000;

QByteArray read(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.read(64 * 1024).trimmed() : QByteArray();
}

QStringList foldersIn(const QString &path, const QString &filter = u"*"_s)
{
    return QDir(path).entryList({filter}, QDir::Dirs | QDir::NoDotAndDotDot);
}

// (none of these is started by a question: what is not running has nothing to say)
QDBusMessage question(const QString &service, const QString &path, const QString &interface, const QString &method, const QVariantList &arguments = {})
{
    QDBusMessage message = QDBusMessage::createMethodCall(service, path, interface, method);
    message.setArguments(arguments);
    message.setAutoStartService(service == UPower);
    return message;
}

QStringList pathsOf(const QList<QDBusObjectPath> &paths)
{
    QStringList names;
    for (const QDBusObjectPath &path : paths) {
        names.append(path.path());
    }
    return names;
}
}

ComputerParts::ComputerParts(const QString &root, QObject *parent)
    : QObject(parent)
    , m_root(root)
    , m_battery(batteryIn(root))
    , m_pointers(pointersIn(root))
    , m_wifi(wifiIn(root))
    , m_bluetooth(bluetoothIn(root))
{
    // (what is plugged in comes as several things, one after the other)
    m_soon.setSingleShot(true);
    m_soon.setInterval(150);
    connect(&m_soon, &QTimer::timeout, this, &ComputerParts::askAgain);
}

ComputerParts *ComputerParts::self()
{
    static QPointer<ComputerParts> one;
    if (!one) {
        one = new ComputerParts(QString(), QCoreApplication::instance());
    }
    return one;
}

bool ComputerParts::battery() const
{
    follow(Battery);
    return m_battery;
}

bool ComputerParts::touchpad() const
{
    follow(Pointing);
    return m_pointers.touchpad;
}

bool ComputerParts::touchscreen() const
{
    follow(Pointing);
    return m_pointers.touchscreen;
}

bool ComputerParts::wifi() const
{
    follow(Wifi);
    return m_wifi;
}

bool ComputerParts::bluetooth() const
{
    follow(Bluetooth);
    return m_bluetooth;
}

NgCategories::Has ComputerParts::has() const
{
    return {.battery = battery(), .touchpad = touchpad(), .wifi = wifi()};
}

// --- the kernel and udev

bool ComputerParts::batteryIn(const QString &root)
{
    const QString folder = root + "/sys/class/power_supply"_L1;
    const QStringList names = foldersIn(folder);
    return !QFile::exists(folder) || std::any_of(names.cbegin(), names.cend(), [&folder](const QString &name) {
        const QString path = folder + u'/' + name;
        // ("Device": of something that is attached to it. The computer's own say "System", or nothing)
        return read(path + "/type"_L1) == "Battery" && read(path + "/scope"_L1) != "Device" && read(path + "/present"_L1) != "0";
    });
}

ComputerParts::Pointers ComputerParts::pointersIn(const QString &root)
{
    const QString folder = root + "/sys/class/input"_L1;
    const QStringList events = foldersIn(folder, u"event*"_s);
    Pointers found{.touchpad = false, .touchscreen = false};
    bool told = false;
    for (const QString &event : events) {
        const QByteArray number = read(folder + u'/' + event + "/dev"_L1);
        const QList<QByteArray> lines = number.isEmpty() ? QList<QByteArray>() : read(root + "/run/udev/data/c"_L1 + QString::fromLatin1(number)).split('\n');
        told = told || lines.contains("E:ID_INPUT=1");
        found.touchpad = found.touchpad || lines.contains("E:ID_INPUT_TOUCHPAD=1");
        found.touchscreen = found.touchscreen || lines.contains("E:ID_INPUT_TOUCHSCREEN=1");
    }
    return told ? found : Pointers();
}

bool ComputerParts::wifiIn(const QString &root)
{
    const QString folder = root + "/sys/class/net"_L1;
    const QStringList names = foldersIn(folder);
    return names.isEmpty() || std::any_of(names.cbegin(), names.cend(), [&folder](const QString &name) {
        return QFile::exists(folder + u'/' + name + "/phy80211"_L1) || QFile::exists(folder + u'/' + name + "/wireless"_L1);
    });
}

bool ComputerParts::bluetoothIn(const QString &root)
{
    if (!QFile::exists(root + "/sys/class"_L1) || !foldersIn(root + "/sys/class/bluetooth"_L1, u"hci*"_s).isEmpty()) {
        return true;
    }
    // (kept off by a key of the computer it is no longer there, but its switch is)
    const QString folder = root + "/sys/class/rfkill"_L1;
    const QStringList names = foldersIn(folder);
    return std::any_of(names.cbegin(), names.cend(), [&folder](const QString &name) {
        return read(folder + u'/' + name + "/type"_L1) == "bluetooth";
    });
}

// --- who knows better

bool ComputerParts::isOwnBattery(const QVariantMap &device)
{
    // (Type 2 is a battery, 3 a UPS; PowerSupply: the computer lives on it)
    return device.value(u"Type"_s).toUInt() == 2 && device.value(u"PowerSupply"_s).toBool() && device.value(u"IsPresent"_s, true).toBool();
}

ComputerParts::Pointers ComputerParts::pointersOf(const QList<QVariantMap> &devices)
{
    const auto any = [&devices](const QString &what) {
        return std::any_of(devices.cbegin(), devices.cend(), [&what](const QVariantMap &device) {
            return device.value(what).toBool();
        });
    };
    return {.touchpad = any(u"touchpad"_s), .touchscreen = any(u"touch"_s)};
}

void ComputerParts::follow(Part part) const
{
    if (m_followed & part) {
        return;
    }
    m_followed |= part;
    auto *that = const_cast<ComputerParts *>(this);
    auto system = QDBusConnection::systemBus();
    auto session = QDBusConnection::sessionBus();
    const auto watch = [that](const QString &service, const QDBusConnection &bus) {
        connect(new QDBusServiceWatcher(service, bus, QDBusServiceWatcher::WatchForOwnerChange, that), &QDBusServiceWatcher::serviceOwnerChanged, that, &ComputerParts::later);
    };
    switch (part) {
    case Battery:
        system.connect(UPower, UPowerPath, UPower, u"DeviceAdded"_s, that, SLOT(later()));
        system.connect(UPower, UPowerPath, UPower, u"DeviceRemoved"_s, that, SLOT(later()));
        // (from any of its devices: a bay stays there without its battery)
        system.connect(UPower, QString(), Properties, u"PropertiesChanged"_s, that, SLOT(batteryNews(QString, QVariantMap, QStringList)));
        watch(UPower, system);
        that->askBattery();
        break;
    case Pointing:
        session.connect(KWin, DevicesPath, DevicesManager, u"deviceAdded"_s, that, SLOT(later()));
        session.connect(KWin, DevicesPath, DevicesManager, u"deviceRemoved"_s, that, SLOT(later()));
        watch(KWin, session);
        that->askPointers();
        break;
    case Wifi:
        system.connect(NetworkManager, NetworkManagerPath, NetworkManager, u"DeviceAdded"_s, that, SLOT(later()));
        system.connect(NetworkManager, NetworkManagerPath, NetworkManager, u"DeviceRemoved"_s, that, SLOT(later()));
        // (from any of its devices: 10, not managed, or out of it)
        system.connect(NetworkManager, QString(), NetworkManager + u".Device"_s, u"StateChanged"_s, that, SLOT(networkNews(uint, uint)));
        watch(NetworkManager, system);
        that->askWifi();
        break;
    case Bluetooth:
        system.connect(BlueZ, u"/"_s, Objects, u"InterfacesAdded"_s, that, SLOT(bluetoothNews(QDBusMessage)));
        system.connect(BlueZ, u"/"_s, Objects, u"InterfacesRemoved"_s, that, SLOT(bluetoothNews(QDBusMessage)));
        watch(BlueZ, system);
        that->askBluetooth();
        break;
    }
}

void ComputerParts::later()
{
    if (!m_soon.isActive()) {
        m_soon.start();
    }
}

void ComputerParts::batteryNews(const QString &interface, const QVariantMap &changed, const QStringList &unsaid)
{
    if (interface == UPowerDevice && std::ranges::any_of(std::array{u"IsPresent"_s, u"Type"_s, u"PowerSupply"_s}, [&](const QString &property) {
            return changed.contains(property) || unsaid.contains(property);
        })) {
        later();
    }
}

void ComputerParts::bluetoothNews(const QDBusMessage &message)
{
    // ("/org/bluez/hci0"; its devices are one step further)
    if (message.arguments().value(0).value<QDBusObjectPath>().path().count(u'/') == 3) {
        later();
    }
}

void ComputerParts::networkNews(uint now, uint before)
{
    constexpr uint Unmanaged = 10;
    if (now <= Unmanaged || before <= Unmanaged) {
        later();
    }
}

void ComputerParts::askAgain()
{
    if (m_followed & Battery) {
        askBattery();
    }
    if (m_followed & Pointing) {
        askPointers();
    }
    if (m_followed & Wifi) {
        askWifi();
    }
    if (m_followed & Bluetooth) {
        askBluetooth();
    }
}

void ComputerParts::ask(const QDBusConnection &bus, const QDBusMessage &message, const std::function<void(const QDBusMessage &)> &then)
{
    auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(message, Patience), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [watcher, then] {
        watcher->deleteLater();
        then(watcher->reply());
    });
}

void ComputerParts::askEach(const QDBusConnection &bus, const QString &service, const QStringList &paths, const QString &interface, const std::function<void(const QList<QVariantMap> &, bool)> &then)
{
    struct Round {
        qsizetype missing;
        QList<QVariantMap> found;
        bool silent = false;
    };
    const auto round = std::make_shared<Round>(Round{paths.size(), {}});
    if (paths.isEmpty()) {
        then({}, false);
    }
    for (const QString &path : paths) {
        ask(bus, question(service, path, Properties, u"GetAll"_s, {interface}), [round, then](const QDBusMessage &reply) {
            // (one unplugged meanwhile has no answer)
            if (reply.type() == QDBusMessage::ReplyMessage) {
                round->found.append(qdbus_cast<QVariantMap>(reply.arguments().value(0)));
            } else {
                const auto error = QDBusError(reply).type();
                round->silent = round->silent || error == QDBusError::NoReply || error == QDBusError::Timeout || error == QDBusError::TimedOut;
            }
            if (--round->missing == 0) {
                then(round->found, round->silent);
            }
        });
    }
}

template<typename T>
void ComputerParts::take(T &mine, const T &now)
{
    if (mine != now) {
        mine = now;
        Q_EMIT changed();
    }
}

void ComputerParts::askBattery()
{
    const int turn = ++m_turns[Battery];
    const auto bus = QDBusConnection::systemBus();
    ask(bus, question(UPower, UPowerPath, UPower, u"EnumerateDevices"_s), [this, turn, bus](const QDBusMessage &reply) {
        const QDBusReply<QList<QDBusObjectPath>> devices(reply);
        if (turn != m_turns[Battery]) {
            return;
        }
        if (!devices.isValid()) {
            take(m_battery, batteryIn(m_root));
            return;
        }
        askEach(bus, UPower, pathsOf(devices.value()), UPowerDevice, [this, turn](const QList<QVariantMap> &found, bool silent) {
            if (turn == m_turns[Battery]) {
                take(m_battery, std::any_of(found.cbegin(), found.cend(), &ComputerParts::isOwnBattery) || (silent && batteryIn(m_root)));
            }
        });
    });
}

void ComputerParts::askPointers()
{
    const int turn = ++m_turns[Pointing];
    const auto bus = QDBusConnection::sessionBus();
    ask(bus, question(KWin, DevicesPath, Properties, u"Get"_s, {DevicesManager, u"devicesSysNames"_s}), [this, turn, bus](const QDBusMessage &reply) {
        QStringList paths = reply.arguments().value(0).value<QDBusVariant>().variant().toStringList();
        if (turn != m_turns[Pointing]) {
            return;
        }
        // (not a session of KWin's, or one that shows nothing: udev's word, as it is now)
        if (reply.type() != QDBusMessage::ReplyMessage || paths.isEmpty()) {
            take(m_pointers, pointersIn(m_root));
            return;
        }
        for (QString &path : paths) {
            path.prepend(DevicesPath + u'/');
        }
        askEach(bus, KWin, paths, u"org.kde.KWin.InputDevice"_s, [this, turn](const QList<QVariantMap> &found, bool silent) {
            if (turn == m_turns[Pointing]) {
                Pointers now = pointersOf(found);
                if (silent || found.isEmpty()) { // (one that says nothing may have been plugged in just now: udev knows it)
                    const Pointers seen = pointersIn(m_root);
                    now = {.touchpad = now.touchpad || seen.touchpad, .touchscreen = now.touchscreen || seen.touchscreen};
                }
                take(m_pointers, now);
            }
        });
    });
}

void ComputerParts::askWifi()
{
    const int turn = ++m_turns[Wifi];
    const auto bus = QDBusConnection::systemBus();
    ask(bus, question(NetworkManager, NetworkManagerPath, NetworkManager, u"GetDevices"_s), [this, turn, bus](const QDBusMessage &reply) {
        const QDBusReply<QList<QDBusObjectPath>> devices(reply);
        if (turn != m_turns[Wifi]) {
            return;
        }
        if (!devices.isValid()) {
            take(m_wifi, wifiIn(m_root));
            return;
        }
        askEach(bus, NetworkManager, pathsOf(devices.value()), u"org.freedesktop.NetworkManager.Device"_s, [this, turn](const QList<QVariantMap> &found, bool silent) {
            // (2: Wi-Fi. Not managed: one that NetworkManager leaves alone, or does so for a moment, as it starts or wakes up)
            if (turn == m_turns[Wifi]) {
                take(m_wifi, std::any_of(found.cbegin(), found.cend(), [](const QVariantMap &device) {
                         return device.value(u"DeviceType"_s).toUInt() == 2 && device.value(u"Managed"_s, true).toBool();
                     }) || (silent && wifiIn(m_root)));
            }
        });
    });
}

void ComputerParts::askBluetooth()
{
    const int turn = ++m_turns[Bluetooth];
    ask(QDBusConnection::systemBus(), question(BlueZ, u"/"_s, Objects, u"GetManagedObjects"_s), [this, turn](const QDBusMessage &reply) {
        if (turn != m_turns[Bluetooth]) {
            return;
        }
        bool found = bluetoothIn(m_root);
        if (reply.type() == QDBusMessage::ReplyMessage) {
            const auto objects = reply.arguments().value(0).value<QDBusArgument>();
            objects.beginMap();
            while (!objects.atEnd()) {
                QDBusObjectPath path;
                QMap<QString, QVariantMap> interfaces;
                objects.beginMapEntry();
                objects >> path >> interfaces;
                objects.endMapEntry();
                found = found || interfaces.contains(u"org.bluez.Adapter1"_s);
            }
            objects.endMap();
        }
        take(m_bluetooth, found);
    });
}

#include "moc_computerparts.cpp"
