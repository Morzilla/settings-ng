/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "netlink.h"
#include "powersettings.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusServiceWatcher>
#include <QDBusVariant>
#include <QHash>

#include <algorithm>
#include <utility>

using namespace Qt::StringLiterals;

namespace
{
const QString Service = u"org.freedesktop.NetworkManager"_s;
const QString Path = u"/org/freedesktop/NetworkManager"_s;
const QString Properties = u"org.freedesktop.DBus.Properties"_s;
const QString Device = Service + u".Device"_s;
const QString Wireless = Device + u".Wireless"_s;
const QString Point = Service + u".AccessPoint"_s;
const QString Points = Path + u"/AccessPoint/"_s;
const QString Active = Service + u".Connection.Active"_s;
constexpr int Patience = 4000;
constexpr int PasswordPatience = 5 * 60000;
constexpr int Pause = 250; // (connecting is a dozen of news in a row)

int barsOf(int signal) // (as Nearby::bars)
{
    return signal >= 75 ? 4 : signal >= 55 ? 3 : signal >= 35 ? 2 : signal >= 15 ? 1 : 0;
}

QString pathIn(const QVariantMap &values, const QString &name)
{
    return values.value(name).value<QDBusObjectPath>().path();
}
}

NetLink::NetLink(QObject *parent)
    : QObject(parent)
{
    m_later.setSingleShot(true);
    m_later.setInterval(Pause);
    connect(&m_later, &QTimer::timeout, this, &NetLink::refresh);
    m_unheard.setSingleShot(true);
    m_unheard.setInterval(5000); // (from when it was accepted)
    connect(&m_unheard, &QTimer::timeout, this, [this] {
        if (m_wanted) {
            m_wanted.reset();
            m_failed = true;
            Q_EMIT changed();
        }
    });
    auto system = QDBusConnection::systemBus();
    // (all its objects: no path)
    system.connect(Service, QString(), Properties, u"PropertiesChanged"_s, this, SLOT(heard(QDBusMessage)));
    const QString manager = u"org.freedesktop.DBus.ObjectManager"_s;
    system.connect(Service, u"/org/freedesktop"_s, manager, u"InterfacesAdded"_s, this, SLOT(heard(QDBusMessage)));
    system.connect(Service, u"/org/freedesktop"_s, manager, u"InterfacesRemoved"_s, this, SLOT(heard(QDBusMessage)));
    connect(new QDBusServiceWatcher(Service, system, QDBusServiceWatcher::WatchForOwnerChange, this), &QDBusServiceWatcher::serviceOwnerChanged, this, &NetLink::later);
    refresh();
}

void NetLink::heard(const QDBusMessage &message)
{
    // (what it says all the time and is not shown: the traffic, and the networks around that are not the one in use)
    const QVariant first = message.arguments().value(0);
    if (first.toString() == Device + u".Statistics"_s || first.value<QDBusObjectPath>().path().startsWith(Points)) {
        return;
    }
    if (message.path().startsWith(Points) && std::none_of(m_now.links.cbegin(), m_now.links.cend(), [&message](const QVariant &link) {
            return link.toMap().value(u"point"_s) == message.path();
        })) {
        return;
    }
    later();
}

void NetLink::later()
{
    if (!m_later.isActive()) { // (news that never end are looked at all the same)
        m_later.start();
    }
}

void NetLink::refresh()
{
    if (m_asking) {
        m_again = true;
        return;
    }
    m_asking = true;
    const auto question = QDBusMessage::createMethodCall(Service, u"/org/freedesktop"_s, u"org.freedesktop.DBus.ObjectManager"_s, u"GetManagedObjects"_s);
    PowerSettings::ask(this, question, true, [this](const QDBusMessage &reply) {
        m_asking = false;
        m_running = reply.type() == QDBusMessage::ReplyMessage && reply.signature() == "a{oa{sa{sv}}}"_L1;
        Objects objects;
        if (m_running) {
            reply.arguments().constFirst().value<QDBusArgument>() >> objects;
        }
        const Picture now = pictureOf(objects);
        // (it came late, or was changed elsewhere: what went wrong is over)
        if (now.on == m_asked || now.blocked != m_now.blocked || now.card != m_now.card) {
            m_failed = false;
        }
        m_ready = true;
        m_now = now;
        settle();
        if (std::exchange(m_again, false)) {
            later();
        }
    }, Patience);
}

void NetLink::settle()
{
    // (not before NetworkManager has answered: until then this is how it was)
    if (!m_sending && m_wanted == m_now.on) {
        m_wanted.reset();
        m_unheard.stop();
        m_failed = false;
    }
    Q_EMIT changed();
}

NetLink::Picture NetLink::pictureOf(const Objects &objects)
{
    Picture picture;
    const QVariantMap manager = objects.value(QDBusObjectPath(Path)).value(Service);
    if (manager.isEmpty()) {
        return picture;
    }
    picture.on = manager.value(u"WirelessEnabled"_s).toBool();
    picture.blocked = !manager.value(u"WirelessHardwareEnabled"_s, true).toBool();
    static const QHash<uint, QString> Internet{{1, u"none"_s}, {2, u"portal"_s}, {3, u"limited"_s}, {4, u"full"_s}};
    picture.internet = Internet.value(manager.value(u"Connectivity"_s).toUInt(), u"unknown"_s);
    for (const auto &object : objects) {
        const QVariantMap device = object.value(Device);
        picture.card = picture.card || (device.value(u"DeviceType"_s).toUInt() == 2 && device.value(u"Managed"_s).toBool());
    }

    const QString primary = pathIn(manager, u"PrimaryConnection"_s);
    for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
        const QVariantMap active = it->value(Active);
        const uint state = active.value(u"State"_s).toUInt(); // (1: connecting, 2: connected)
        if (active.isEmpty() || active.value(u"Vpn"_s).toBool() || (state != 1 && state != 2)) {
            continue;
        }
        const auto devices = qdbus_cast<QList<QDBusObjectPath>>(active.value(u"Devices"_s));
        const auto interfaces = objects.value(devices.value(0));
        QString kind;
        switch (interfaces.value(Device).value(u"DeviceType"_s).toUInt()) {
        case 1:
            kind = u"cable"_s;
            break;
        case 2:
            kind = u"wifi"_s;
            break;
        case 5: // (a phone, by Bluetooth)
            kind = u"phone"_s;
            break;
        case 8: // (a modem: the computer's own, with its SIM, as well as a key)
            kind = u"mobile"_s;
            break;
        default:
            // (bridges, containers' networks and the like are nobody's "connection")
            continue;
        }
        QString name = active.value(u"Id"_s).toString();
        const QVariantMap wireless = interfaces.value(Wireless);
        if (wireless.value(u"Mode"_s).toUInt() == 3) {
            picture.hotspot = name;
            continue;
        }
        QVariantMap link{{u"kind"_s, kind}, {u"connecting"_s, state == 1}};
        // (while it connects the card has no network yet: the connection says which one it is trying)
        QString path = pathIn(wireless, u"ActiveAccessPoint"_s);
        if (!path.startsWith(Points)) {
            path = pathIn(active, u"SpecificObject"_s);
        }
        if (const QVariantMap point = objects.value(QDBusObjectPath(path)).value(Point); !point.isEmpty()) {
            link[u"point"_s] = path;
            // (the connection may have been given another name)
            if (const QString heard = QString::fromUtf8(point.value(u"Ssid"_s).toByteArray()); !heard.isEmpty()) {
                name = heard;
            }
            link[u"bars"_s] = barsOf(point.value(u"Strength"_s).toUInt());
        }
        link[u"name"_s] = name;
        if (it.key().path() == primary) {
            picture.links.prepend(link);
        } else {
            picture.links.append(link);
        }
    }
    return picture;
}

void NetLink::turn(bool on)
{
    m_wanted = on;
    m_asked = on;
    m_failed = false;
    m_unheard.stop();
    Q_EMIT changed();
    if (!m_sending) {
        send();
    }
}

void NetLink::send()
{
    m_sending = true;
    const bool sent = m_asked;
    auto message = QDBusMessage::createMethodCall(Service, Path, Properties, u"Set"_s);
    message << Service << u"WirelessEnabled"_s << QVariant::fromValue(QDBusVariant(sent));
    // (it may ask for a password, and that takes as long as it takes: nothing has failed until it answers)
    // (and only one at a time: with two, the first could be done last)
    PowerSettings::ask(this, message, true, [this, sent](const QDBusMessage &reply) {
        m_sending = false;
        const bool refused = reply.type() == QDBusMessage::ErrorMessage;
        if (refused && sent == m_asked) {
            m_wanted.reset();
            m_failed = true;
            Q_EMIT changed();
        } else if (sent != m_asked && !(refused && m_now.on == m_asked)) {
            send(); // (another choice meanwhile; not if nothing was changed and it is so already: a password for nothing)
        } else {
            m_unheard.start();
        }
        later();
    }, PasswordPatience);
}

void NetLink::dismiss()
{
    if (m_failed) {
        m_failed = false;
        Q_EMIT changed();
    }
}

bool NetLink::ready() const
{
    return m_ready;
}

bool NetLink::running() const
{
    return m_running;
}

bool NetLink::card() const
{
    return m_now.card;
}

bool NetLink::on() const
{
    return m_wanted.value_or(m_now.on);
}

bool NetLink::changing() const
{
    return m_wanted.has_value();
}

bool NetLink::blocked() const
{
    return m_now.blocked;
}

bool NetLink::failed() const
{
    return m_failed;
}

QVariantList NetLink::links() const
{
    return m_now.links;
}

QString NetLink::hotspot() const
{
    return m_now.hotspot;
}

QString NetLink::internet() const
{
    return m_now.internet;
}

#include "moc_netlink.cpp"
