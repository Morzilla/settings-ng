/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "ngnetwork.h"
#include "unproven.h"

#include <KPluginFactory>

#include <NetworkManagerQt/AccessPoint>
#include <NetworkManagerQt/ActiveConnection>
#include <NetworkManagerQt/Connection>
#include <NetworkManagerQt/ConnectionSettings>
#include <NetworkManagerQt/Manager>
#include <NetworkManagerQt/Settings>
#include <NetworkManagerQt/Utils>
#include <NetworkManagerQt/VpnSetting>
#include <NetworkManagerQt/WiredDevice>
#include <NetworkManagerQt/WirelessDevice>
#include <NetworkManagerQt/WirelessNetwork>
#include <NetworkManagerQt/WirelessSetting>

#include <QClipboard>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDateTime>
#include <QGuiApplication>
#include <QMimeData>
#include <QProcess>

#include <memory>

namespace NM = NetworkManager;
using namespace Qt::StringLiterals;

K_PLUGIN_CLASS_WITH_JSON(NgNetwork, "kcm_ngnetwork.json")

namespace
{
constexpr auto Service = "org.freedesktop.NetworkManager"_L1;
constexpr auto SavedInterface = "org.freedesktop.NetworkManager.Settings.Connection"_L1;
constexpr auto WifiSecurity = "802-11-wireless-security"_L1;

NM::WirelessSetting::Ptr wifiSetting(const NM::ConnectionSettings::Ptr &settings)
{
    if (!settings || settings->connectionType() != NM::ConnectionSettings::Wireless) {
        return {};
    }
    return settings->setting(NM::Setting::Wireless).dynamicCast<NM::WirelessSetting>();
}

bool isHotspot(const NM::ConnectionSettings::Ptr &settings)
{
    const auto wifi = wifiSetting(settings);
    return wifi && wifi->mode() != NM::WirelessSetting::Infrastructure;
}

QString nameOf(const NM::ConnectionSettings::Ptr &settings)
{
    const auto wifi = wifiSetting(settings);
    return wifi ? QString::fromUtf8(wifi->ssid()) : settings->id();
}

int lockOf(NM::WirelessSecurityType security)
{
    switch (security) {
    case NM::UnknownSecurity:
    case NM::NoneSecurity:
    case NM::OWE:
        return Network::Open;
    case NM::StaticWep:
    case NM::WpaPsk:
    case NM::Wpa2Psk:
    case NM::SAE:
        return Network::Password;
    default:
        return Network::Company;
    }
}

NM::WirelessSecurityType securityOf(const NM::WirelessDevice::Ptr &device, const NM::AccessPoint::Ptr &point)
{
    if (!point->capabilities().testFlag(NM::AccessPoint::Privacy) && !point->wpaFlags() && !point->rsnFlags()) {
        return NM::NoneSecurity;
    }
    const auto best = NM::findBestWirelessSecurity(device->wirelessCapabilities(), true, false, point->capabilities(), point->wpaFlags(), point->rsnFlags());
    // (locked in a way this card does not know: nothing to type a password for here)
    return best == NM::UnknownSecurity ? NM::WpaEap : best;
}

QString securityWord(NM::WirelessSecurityType security)
{
    switch (security) {
    case NM::NoneSecurity:
        return u"open"_s;
    case NM::OWE:
        return u"owe"_s;
    case NM::StaticWep:
    case NM::DynamicWep:
    case NM::Leap:
        return u"wep"_s;
    case NM::WpaPsk:
        return u"WPA"_s;
    case NM::Wpa2Psk:
        return u"WPA2"_s;
    case NM::SAE:
        return u"WPA3"_s;
    case NM::WpaEap:
    case NM::Wpa2Eap:
        return u"WPA2 Enterprise"_s;
    case NM::Wpa3SuiteB192:
        return u"WPA3 Enterprise"_s;
    default:
        return {};
    }
}

// (the library gives kilobits for a cable too, whatever its header says)
QString speedOf(int kilobits)
{
    if (kilobits <= 0) {
        return {};
    }
    const double megabits = kilobits / 1000.0;
    return megabits >= 1000 ? QLocale().toString(megabits / 1000, 'g', 3) + u" Gbit/s" : QLocale().toString(qRound(megabits)) + u" Mbit/s";
}

QString addressOf(const NM::IpConfig &config)
{
    const auto addresses = config.addresses();
    for (const NM::IpAddress &address : addresses) {
        if (!address.ip().isLinkLocal()) {
            return address.ip().toString();
        }
    }
    return addresses.isEmpty() ? QString() : addresses.constFirst().ip().toString();
}

// what one may want to read or copy, no more: the rest is on KDE's page. The words for each are the page's
QVariantList factsOf(const NM::Device::Ptr &device, const NM::ActiveConnection::Ptr &active)
{
    QVariantList facts;
    const auto add = [&facts](const char *id, const QString &value) {
        if (!value.isEmpty()) {
            facts.append(QVariantMap{{u"id"_s, QString::fromLatin1(id)}, {u"value"_s, value}});
        }
    };
    const NM::IpConfig four = active->ipV4Config();
    const NM::IpConfig six = active->ipV6Config();
    const QString address = addressOf(four);
    add("address", address.isEmpty() ? addressOf(six) : address);
    add("router", four.gateway().isEmpty() ? six.gateway() : four.gateway());
    QStringList dns;
    const auto servers = four.nameservers() + six.nameservers();
    for (const QHostAddress &server : servers) {
        dns.append(server.toString());
    }
    add("dns", dns.join(u", "));
    if (const auto wifi = device.objectCast<NM::WirelessDevice>()) {
        add("speed", speedOf(wifi->bitRate()));
        if (const auto point = wifi->activeAccessPoint()) {
            add("security", securityWord(securityOf(wifi, point)));
        }
    } else if (const auto wired = device.objectCast<NM::WiredDevice>()) {
        add("speed", speedOf(wired->bitRate()));
    }
    return facts;
}

bool isWireGuard(const NM::ActiveConnection::Ptr &active)
{
    return active->type() == NM::ConnectionSettings::WireGuard;
}

// of the saved connections for this name, the one that the card can use now, or else the last used
NM::Connection::Ptr savedFor(const QString &name, const NM::Device::Ptr &device, const NM::Connection::List &connections)
{
    const auto available = device->availableConnections();
    NM::Connection::Ptr best;
    std::pair<bool, QDateTime> bestRank;
    for (const NM::Connection::Ptr &connection : connections) {
        const auto settings = connection->settings();
        if (!wifiSetting(settings) || isHotspot(settings) || nameOf(settings) != name) {
            continue;
        }
        const bool usable = std::any_of(available.cbegin(), available.cend(), [&connection](const NM::Connection::Ptr &other) {
            return other->path() == connection->path();
        });
        const std::pair rank{usable, settings->timestamp()};
        if (!best || rank > bestRank) {
            best = connection;
            bestRank = rank;
        }
    }
    return best;
}
}

NgNetwork::NgNetwork(QObject *parent, const KPluginMetaData &data)
    : KQuickConfigModule(parent, data)
{
    setButtons(NoAdditionalButton);
    qDBusRegisterMetaType<NMVariantMapMap>();

    // (NetworkManager speaks in bursts: one look after each)
    m_later.setSingleShot(true);
    m_later.setInterval(60);
    connect(&m_later, &QTimer::timeout, this, &NgNetwork::read);
    m_patience.setSingleShot(true);
    connect(&m_patience, &QTimer::timeout, this, [this] {
        endAttempt(m_attempt.begun ? u"timeout"_s : u"start"_s);
    });

    // (Plasma's module gives up in silence, for this page, when the support for a kind of VPN is not installed)
    m_vpnPatience.setSingleShot(true);
    m_vpnPatience.setInterval(5000);
    connect(&m_vpnPatience, &QTimer::timeout, this, [this] {
        for (const QVariant &vpn : std::as_const(m_vpns)) {
            const QVariantMap row = vpn.toMap();
            if (row[u"uuid"_s] == m_vpnAsked && row[u"state"_s] == u"off"_s && !m_vpnErrors.contains(m_vpnAsked)) {
                m_vpnErrors[m_vpnAsked] = u"start"_s;
                later();
            }
        }
    });

    const auto *notifier = NM::notifier();
    connect(notifier, &NM::Notifier::serviceAppeared, this, &NgNetwork::later);
    connect(notifier, &NM::Notifier::serviceDisappeared, this, [this] {
        // (what cannot be undone now is, when the service is back)
        m_running = false;
        for (const Attempt &unproven : std::as_const(m_previous)) {
            m_leftovers[unproven.uuid] = unproven;
        }
        endAttempt(u"start"_s);
        m_dropped.clear();
        m_previous.clear();
        m_removed.clear();
        later();
    });
    connect(notifier, &NM::Notifier::statusChanged, this, &NgNetwork::later);
    connect(notifier, &NM::Notifier::connectivityChanged, this, &NgNetwork::later);
    connect(notifier, &NM::Notifier::connectivityCheckUriChanged, this, &NgNetwork::later);
    connect(notifier, &NM::Notifier::deviceAdded, this, &NgNetwork::later);
    connect(notifier, &NM::Notifier::deviceRemoved, this, [this](const QString &uni) {
        if (!m_attempt.name.isEmpty() && m_attempt.device == uni) {
            endAttempt(u"other"_s);
        }
        later();
    });
    connect(notifier, &NM::Notifier::wirelessEnabledChanged, this, &NgNetwork::later);
    connect(notifier, &NM::Notifier::wirelessHardwareEnabledChanged, this, &NgNetwork::later);
    connect(notifier, &NM::Notifier::activeConnectionsChanged, this, &NgNetwork::later);
    connect(notifier, &NM::Notifier::primaryConnectionChanged, this, &NgNetwork::later);
    connect(NM::settingsNotifier(), &NM::SettingsNotifier::connectionAdded, this, &NgNetwork::savedAdded);
    connect(NM::settingsNotifier(), &NM::SettingsNotifier::connectionRemoved, this, &NgNetwork::later);
    // (the program ends: it waits, once, for what every page hands over)
    connect(Unproven::self(), &Unproven::ending, this, &NgNetwork::handOver);
    read();
}

NgNetwork::~NgNetwork()
{
    handOver();
}

void NgNetwork::handOver()
{
    m_leaving = true;
    for (auto it = m_previous.cbegin(); it != m_previous.cend(); ++it) {
        const bool current = m_attempt.newPassword && m_attempt.connection == it.key();
        Unproven::self()->keep({.uuid = it->uuid, .previous = it->previous, .tries = it->tries, .tried = current && m_attempt.asked, .active = current ? m_attempt.active : QString()});
    }
    for (const Attempt &left : std::as_const(m_leftovers)) {
        if (!left.isNew) {
            Unproven::self()->keep({.uuid = left.uuid, .previous = left.previous, .tries = left.tries});
        }
    }
    m_previous.clear();
    m_leftovers.clear();
    if (m_attempt.newPassword) {
        m_attempt = {};
        m_patience.stop();
    }
}

void NgNetwork::later()
{
    if (!m_later.isActive()) {
        m_later.start();
    }
}

// the devices, networks and connections of now; those already listened to are not listened to twice
void NgNetwork::listen()
{
    const auto devices = NM::networkInterfaces();
    for (const NM::Device::Ptr &device : devices) {
        const NM::Device *one = device.data();
        connect(one, &NM::Device::stateChanged, this, &NgNetwork::deviceState, Qt::UniqueConnection);
        connect(one, &NM::Device::ipV4ConfigChanged, this, &NgNetwork::later, Qt::UniqueConnection);
        connect(one, &NM::Device::ipV6ConfigChanged, this, &NgNetwork::later, Qt::UniqueConnection);
        connect(one, &NM::Device::meteredChanged, this, &NgNetwork::later, Qt::UniqueConnection);
        connect(one, &NM::Device::managedChanged, this, &NgNetwork::later, Qt::UniqueConnection);
        if (const auto wifi = device.objectCast<NM::WirelessDevice>()) {
            connect(wifi.data(), &NM::WirelessDevice::networkAppeared, this, &NgNetwork::later, Qt::UniqueConnection);
            connect(wifi.data(), &NM::WirelessDevice::networkDisappeared, this, &NgNetwork::later, Qt::UniqueConnection);
            connect(wifi.data(), &NM::WirelessDevice::activeAccessPointChanged, this, &NgNetwork::later, Qt::UniqueConnection);
            connect(wifi.data(), &NM::WirelessDevice::bitRateChanged, this, &NgNetwork::later, Qt::UniqueConnection);
            const auto networks = wifi->networks();
            for (const NM::WirelessNetwork::Ptr &network : networks) {
                connect(network.data(), &NM::WirelessNetwork::signalStrengthChanged, this, &NgNetwork::later, Qt::UniqueConnection);
            }
        } else if (const auto wired = device.objectCast<NM::WiredDevice>()) {
            connect(wired.data(), &NM::WiredDevice::carrierChanged, this, &NgNetwork::later, Qt::UniqueConnection);
            connect(wired.data(), &NM::WiredDevice::bitRateChanged, this, &NgNetwork::later, Qt::UniqueConnection);
        }
    }
    const auto actives = NM::activeConnections();
    for (const NM::ActiveConnection::Ptr &active : actives) {
        connect(active.data(), &NM::ActiveConnection::stateChanged, this, &NgNetwork::later, Qt::UniqueConnection);
        connect(active.data(), &NM::ActiveConnection::ipV4ConfigChanged, this, &NgNetwork::later, Qt::UniqueConnection);
        connect(active.data(), &NM::ActiveConnection::ipV6ConfigChanged, this, &NgNetwork::later, Qt::UniqueConnection);
        if (const auto vpn = active.objectCast<NM::VpnConnection>()) {
            connect(vpn.data(), &NM::VpnConnection::stateChanged, this, &NgNetwork::vpnState, Qt::UniqueConnection);
        }
    }
    const auto connections = NM::listConnections();
    for (const NM::Connection::Ptr &connection : connections) {
        connect(connection.data(), &NM::Connection::updated, this, &NgNetwork::later, Qt::UniqueConnection);
    }
}

void NgNetwork::read()
{
    const auto *bus = QDBusConnection::systemBus().interface();
    m_running = bus && bus->isServiceRegistered(Service).value();
    if (m_running) {
        listen();
        tidyLeftovers();
    }

    QVariantList links;
    QVariantList ports;
    QVariantList vpns;
    QVariantMap hotspot;
    QHash<QString, qint64> since;
    m_wifiCard = false;

    const auto primary = m_running ? NM::primaryConnection() : NM::ActiveConnection::Ptr();
    const auto actives = m_running ? NM::activeConnections() : NM::ActiveConnection::List();
    for (const NM::ActiveConnection::Ptr &active : actives) {
        const auto connection = active->connection();
        if (!connection || active->vpn() || isWireGuard(active) || active->devices().isEmpty() || active->state() == NM::ActiveConnection::Deactivated) {
            continue;
        }
        const auto device = NM::findNetworkInterface(active->devices().constFirst());
        if (!device) {
            continue;
        }
        const auto settings = connection->settings();
        QString kind;
        switch (device->type()) {
        case NM::Device::Wifi:
            kind = u"wifi"_s;
            break;
        case NM::Device::Ethernet:
            kind = u"cable"_s;
            break;
        case NM::Device::Modem:
        case NM::Device::Bluetooth:
            kind = u"phone"_s;
            break;
        default:
            // (bridges, containers' networks and the like are nobody's "connection")
            continue;
        }
        if (isHotspot(settings)) {
            hotspot[u"on"_s] = active->state() == NM::ActiveConnection::Activated;
            hotspot[u"starting"_s] = active->state() == NM::ActiveConnection::Activating;
            hotspot[u"name"_s] = nameOf(settings);
            hotspot[u"path"_s] = active->path();
            continue;
        }
        const bool connecting = active->state() == NM::ActiveConnection::Activating;
        if (connecting) {
            since[active->path()] = m_since.value(active->path(), QDateTime::currentMSecsSinceEpoch());
        }
        // (asking the library for the security of a cable's connection is a crash)
        const auto security = wifiSetting(settings) ? NM::securityTypeFromConnectionSetting(settings) : NM::UnknownSecurity;
        // (NetworkManager calls that step the same for a network without a password)
        const bool asksPassword = device->state() == NM::Device::NeedAuth && (!wifiSetting(settings) || lockOf(security) != Network::Open);
        const auto metered = device->metered();
        QVariantMap link{
            {u"name"_s, nameOf(settings)},
            {u"kind"_s, kind},
            {u"state"_s, connecting ? u"connecting"_s : active->state() == NM::ActiveConnection::Activated ? u"connected"_s : u"leaving"_s},
            // (what is being waited for: the password's check, an address…)
            {u"step"_s, asksPassword ? u"password"_s : device->state() >= NM::Device::ConfiguringIp && device->state() < NM::Device::Activated ? u"address"_s : u"link"_s},
            {u"since"_s, since.value(active->path())},
            {u"path"_s, active->path()},
            {u"device"_s, device->uni()},
            {u"connection"_s, connection->path()},
            {u"uuid"_s, connection->uuid()},
            {u"autoconnect"_s, settings->autoconnect()},
            {u"metered"_s, metered == NM::Device::Yes || metered == NM::Device::GuessYes},
        };
        if (const auto wifi = device.objectCast<NM::WirelessDevice>()) {
            const auto point = wifi->activeAccessPoint();
            const auto network = wifi->findNetwork(nameOf(settings));
            link[u"bars"_s] = Nearby::bars(point ? point->signalStrength() : network ? network->signalStrength() : 0);
            link[u"security"_s] = int(security);
            link[u"locked"_s] = lockOf(security) != Network::Open;
            link[u"shareable"_s] = lockOf(security) != Network::Company && security != NM::StaticWep;
            if (kind == "wifi"_L1) {
                hotspot[u"busyWith"_s] = nameOf(settings);
            }
        }
        if (active->state() == NM::ActiveConnection::Activated) {
            link[u"facts"_s] = factsOf(device, active);
        }
        if (primary && primary->path() == active->path()) {
            links.prepend(link);
        } else {
            links.append(link);
        }
    }
    m_since = since;

    const auto devices = m_running ? NM::networkInterfaces() : NM::Device::List();
    for (const NM::Device::Ptr &device : devices) {
        if (device->type() == NM::Device::Wifi) {
            m_wifiCard = m_wifiCard || device->managed();
            const auto wifi = device.objectCast<NM::WirelessDevice>();
            if (device->managed() && wifi->wirelessCapabilities().testFlag(NM::WirelessDevice::ApCap)) {
                hotspot[u"can"_s] = true;
            }
            // (Plasma's hotspot takes a card at rest, if there is one: then no network is left for it)
            if (device->state() == NM::Device::Disconnected) {
                hotspot.remove(u"busyWith"_s);
            }
        } else if (device->type() == NM::Device::Ethernet && device->managed()) {
            const auto wired = device.objectCast<NM::WiredDevice>();
            const auto state = device->state();
            ports.append(QVariantMap{
                {u"device"_s, device->uni()},
                {u"card"_s, device->interfaceName()},
                {u"speed"_s, speedOf(wired->bitRate())},
                {u"state"_s,
                 state == NM::Device::Activated                                       ? u"connected"_s
                     : state >= NM::Device::Preparing && state < NM::Device::Activated ? u"connecting"_s
                     : wired->carrier()                                                ? u"off"_s
                                                                                       : u"unplugged"_s},
            });
        }
    }

    const auto connections = m_running ? NM::listConnections() : NM::Connection::List();
    for (const NM::Connection::Ptr &connection : connections) {
        const auto settings = connection->settings();
        const auto type = settings->connectionType();
        if (type != NM::ConnectionSettings::Vpn && type != NM::ConnectionSettings::WireGuard) {
            continue;
        }
        QString kind = u"WireGuard"_s;
        if (type == NM::ConnectionSettings::Vpn) {
            const auto vpn = settings->setting(NM::Setting::Vpn).dynamicCast<NM::VpnSetting>();
            kind = vpn ? vpn->serviceType().section(u'.', -1) : QString();
            if (kind == "openvpn"_L1) {
                kind = u"OpenVPN"_s;
            }
        }
        QVariantMap row{
            {u"name"_s, connection->name()},
            {u"kind"_s, kind},
            {u"connection"_s, connection->path()},
            {u"uuid"_s, connection->uuid()},
            {u"state"_s, u"off"_s},
            {u"error"_s, m_vpnErrors.value(connection->uuid())},
        };
        for (const NM::ActiveConnection::Ptr &active : actives) {
            if (active->uuid() == connection->uuid() && active->state() <= NM::ActiveConnection::Activated) {
                row[u"path"_s] = active->path();
                row[u"state"_s] = active->state() == NM::ActiveConnection::Activated ? u"on"_s : u"connecting"_s;
            }
        }
        // (it works: what went wrong before is over)
        if (row[u"state"_s] == u"on"_s) {
            m_vpnErrors.remove(connection->uuid());
            row[u"error"_s] = QString();
        }
        vpns.append(row);
    }
    std::sort(vpns.begin(), vpns.end(), [](const QVariant &a, const QVariant &b) {
        return QString::localeAwareCompare(a.toMap()[u"name"_s].toString(), b.toMap()[u"name"_s].toString()) < 0;
    });

    readWifi();

    const QVariantList shown{m_running, m_wifiCard, wifiOn(), wifiBlocked(), internet(), signInPage(), links, ports, vpns, hotspot};
    if (shown != m_shown) {
        m_shown = shown;
        m_links = links;
        m_ports = ports;
        m_vpns = vpns;
        m_hotspot = hotspot;
        Q_EMIT changed();
    }
}

void NgNetwork::readWifi()
{
    QList<Network> heard;
    const auto devices = m_running && NM::isWirelessEnabled() ? NM::networkInterfaces() : NM::Device::List();
    const auto connections = m_running ? NM::listConnections() : NM::Connection::List();
    for (const NM::Device::Ptr &device : devices) {
        const auto wifi = device.objectCast<NM::WirelessDevice>();
        if (!wifi || !device->managed()) {
            continue;
        }
        const auto active = device->activeConnection();
        const auto activeSettings = active && active->connection() ? active->connection()->settings() : NM::ConnectionSettings::Ptr();
        const auto networks = wifi->networks();
        for (const NM::WirelessNetwork::Ptr &network : networks) {
            const auto point = network->referenceAccessPoint();
            // (one's own hotspot is no network to join)
            if (!point || point->mode() == NM::AccessPoint::ApMode || (isHotspot(activeSettings) && nameOf(activeSettings) == network->ssid())) {
                continue;
            }
            Network one;
            one.name = network->ssid();
            one.signal = network->signalStrength();
            const auto security = securityOf(wifi, point);
            one.lock = lockOf(security);
            one.wep = security == NM::StaticWep;
            one.sae = security == NM::SAE && !(point->rsnFlags() | point->wpaFlags()).testFlag(NM::AccessPoint::KeyMgmtPsk);
            one.device = device->uni();
            one.accessPoint = point->uni();
            // (a network just being tried is not a known one yet)
            if (!(m_attempt.isNew && m_attempt.name == one.name)) {
                if (const auto saved = savedFor(one.name, device, connections); saved && !m_removed.contains(saved->path())) {
                    one.known = true;
                    // (saved as WPA2, it keeps to WPA2's rules)
                    one.sae = one.sae && NM::securityTypeFromConnectionSetting(saved->settings()) == NM::SAE;
                    one.connection = saved->path();
                }
            }
            if (activeSettings && nameOf(activeSettings) == one.name) {
                one.state = active->state() == NM::ActiveConnection::Activated    ? Network::Connected
                    : active->state() == NM::ActiveConnection::Activating ? Network::Connecting
                                                                          : Network::Idle;
            }
            // (from the click on, also before NetworkManager says anything)
            if (m_attempt.name == one.name && one.state == Network::Idle) {
                one.state = Network::Connecting;
            }
            heard.append(one);
        }
    }
    m_nearby.setNetworks(heard);
}

void NgNetwork::begin(Attempt attempt)
{
    // (one at a time: whatever there is of the one before goes first)
    endAttempt(u"cancelled"_s);
    attempt.id = ++m_attempts;
    m_attempt = attempt;
    m_patience.start(8000);
    Q_EMIT tryingChanged();
    read();
}

void NgNetwork::follow(const QString &name, const QString &device)
{
    begin({.name = name, .device = device, .isNew = true});
    m_attempt.awaited = 1;
    // (one given up just now may still come before this one: the last to come is the good one)
    m_dropped.removeIf([this](const Attempt &dropped) {
        if (dropped.name != m_attempt.name) {
            return false;
        }
        m_attempt.awaited += dropped.awaited;
        return true;
    });
}

// Plasma's module does not say what it has saved: it is what appears with that name after the click
void NgNetwork::savedAdded(const QString &path)
{
    later();
    const auto connection = NM::findConnection(path);
    const auto settings = connection ? connection->settings() : NM::ConnectionSettings::Ptr();
    if (!wifiSetting(settings) || isHotspot(settings)) {
        return;
    }
    const QString name = nameOf(settings);
    if (m_attempt.awaited > 0 && m_attempt.name == name) {
        --m_attempt.awaited;
        if (!m_attempt.connection.isEmpty()) {
            forget(m_attempt.connection, name);
        }
        m_attempt.connection = path;
        m_attempt.uuid = connection->uuid();
        m_attempt.active.clear();
        m_attempt.begun = false;
        return;
    }
    // (given up before it came: it must not connect after all)
    constexpr int longEnough = 15000;
    m_dropped.removeIf([](const Attempt &dropped) {
        return dropped.since.hasExpired(longEnough);
    });
    const auto dropped = std::find_if(m_dropped.begin(), m_dropped.end(), [&name](const Attempt &one) {
        return one.name == name;
    });
    if (dropped != m_dropped.end()) {
        if (--dropped->awaited == 0) {
            m_dropped.erase(dropped);
        }
        forget(path, name);
    }
}

// whether what this card is doing is the attempt, and not something else for the same network
bool NgNetwork::isAttempt(const NM::Device *device)
{
    const auto active = device->activeConnection();
    if (!active) {
        return false;
    }
    if (m_attempt.isNew) {
        const auto connection = active->connection();
        if (!connection || connection->path() != m_attempt.connection) {
            return false;
        }
        m_attempt.active = active->path();
    }
    return active->path() == m_attempt.active;
}

void NgNetwork::deviceState(NM::Device::State now, NM::Device::State, NM::Device::StateChangeReason reason)
{
    later();
    const auto *device = qobject_cast<NM::WirelessDevice *>(sender());
    // (another card has its own comings and goings)
    if (m_attempt.name.isEmpty() || !device || (!m_attempt.device.isEmpty() && device->uni() != m_attempt.device)) {
        return;
    }
    if (now >= NM::Device::Preparing && now <= NM::Device::Activated) {
        if (!isAttempt(device)) {
            return;
        }
        if (!m_attempt.begun) {
            m_attempt.begun = true;
            m_attempt.device = device->uni();
            m_patience.start(100000); // (longer than NetworkManager waits for an address)
        }
        // (an address is asked for only with the right password: the old one is not needed any more)
        if (m_attempt.newPassword && now >= NM::Device::ConfiguringIp) {
            m_previous.remove(m_attempt.connection);
            m_unread.remove(m_attempt.uuid);
        }
        if (now == NM::Device::Activated) {
            endAttempt({});
        } else if (now == NM::Device::NeedAuth && (reason == NM::Device::AuthSupplicantDisconnectReason || reason == NM::Device::AuthSupplicantFailedReason)) {
            // (asked again after a try: the password was refused. Plasma's own question for a new one goes away with the attempt)
            endAttempt(u"password"_s);
        }
        return;
    }
    // (before that it is the network of before going away)
    if (!m_attempt.begun) {
        return;
    }
    switch (reason) {
    case NM::Device::NoSecretsReason:
    case NM::Device::AuthSupplicantDisconnectReason:
    case NM::Device::AuthSupplicantFailedReason:
        endAttempt(u"password"_s);
        break;
    case NM::Device::AuthSupplicantTimeoutReason:
        endAttempt(u"timeout"_s);
        break;
    case NM::Device::ConfigUnavailableReason:
    case NM::Device::ConfigExpiredReason:
    case NM::Device::DhcpStartFailedReason:
    case NM::Device::DhcpErrorReason:
    case NM::Device::DhcpFailedReason:
        endAttempt(u"address"_s);
        break;
    case NM::Device::SsidNotFound:
        endAttempt(u"gone"_s);
        break;
    default:
        endAttempt(u"other"_s);
    }
}

void NgNetwork::endAttempt(const QString &reason)
{
    const Attempt attempt = std::exchange(m_attempt, {});
    m_patience.stop();
    if (attempt.name.isEmpty()) {
        return;
    }
    if (reason.isEmpty()) {
        m_previous.remove(attempt.connection);
        m_unread.remove(attempt.uuid);
        Q_EMIT tryingChanged();
        read();
        Q_EMIT joined(attempt.name);
        return;
    }
    // (first of all: the page opens the row, and an open row stays even when its network is gone)
    if (reason != "cancelled"_L1) {
        Q_EMIT joinFailed(attempt.name, reason);
    }
    Q_EMIT tryingChanged();
    undo(attempt, reason != "address"_L1);
    if (attempt.newPassword && m_unread.contains(attempt.uuid)) {
        Q_EMIT notPutBack(attempt.name);
    }
    read();
}

// What was saved for this attempt alone goes, or a wrong password would be tried again at every start; not when only the
// address was missing ("remove" is false): there the password was right. A network known before is only left, and has its
// old password back unless the new one has proved right.
void NgNetwork::undo(const Attempt &attempt, bool remove)
{
    if (!m_running) {
        if (attempt.isNew && remove && !attempt.uuid.isEmpty()) {
            m_leftovers[attempt.uuid] = attempt;
        }
        return;
    }
    const auto connection = attempt.connection.isEmpty() ? NM::Connection::Ptr() : NM::findConnection(attempt.connection);
    if (attempt.isNew && remove && connection && !connection->settings()->timestamp().isValid()) {
        forget(attempt.connection, attempt.name);
    } else if (!attempt.active.isEmpty() && NM::findActiveConnection(attempt.active)) {
        leave(attempt.active, attempt.name);
    }
    putBack(attempt.connection, attempt.name);
    if (attempt.awaited > 0) {
        m_dropped.append(attempt);
        m_dropped.last().since.start();
    }
}

void NgNetwork::forget(const QString &path, const QString &name)
{
    const auto connection = NM::findConnection(path);
    if (!connection) {
        return;
    }
    m_removed.insert(path);
    whenRefused(connection->remove(), [this, path, name, uuid = connection->uuid()] {
        if (!m_running) {
            m_leftovers[uuid] = {.name = name, .isNew = true, .uuid = uuid};
            return;
        }
        if (!NM::findConnection(path)) {
            return; // (gone by itself meanwhile)
        }
        // (still there: it is shown again, and at least it does not stay connected)
        m_removed.remove(path);
        const auto actives = NM::activeConnections();
        for (const NM::ActiveConnection::Ptr &active : actives) {
            if (active->connection() && active->connection()->path() == path) {
                leave(active->path(), name);
            }
        }
        Q_EMIT notUndone(name);
        later();
    });
}

void NgNetwork::leave(const QString &path, const QString &name)
{
    whenRefused(NM::deactivateConnection(path), [this, path, name] {
        const auto active = NM::findActiveConnection(path);
        if (active && active->state() <= NM::ActiveConnection::Activated) {
            Q_EMIT notUndone(name);
        }
    });
}

void NgNetwork::putBack(const QString &connection, const QString &name)
{
    if (!m_previous.contains(connection)) {
        return;
    }
    // (tried again meanwhile with another password: that attempt puts it back, if it fails)
    const auto taken = [this, connection] {
        return m_attempt.newPassword && m_attempt.connection == connection;
    };
    const auto change = [this, connection, taken](NMVariantMapMap &settings, const QVariantMap &) {
        if (taken() || !m_previous.contains(connection)) {
            return false;
        }
        settings[WifiSecurity].insert(m_previous.value(connection).previous);
        return true;
    };
    amend(connection, change, Secrets::PutBack, [this, connection, taken, name](bool done) {
        if (done) {
            m_previous.remove(connection);
        } else if (!taken() && m_previous.remove(connection)) {
            Q_EMIT notUndone(name);
        }
    });
}

// after NetworkManager went away in the middle of an attempt
void NgNetwork::tidyLeftovers()
{
    const QStringList uuids = m_leftovers.keys();
    for (const QString &uuid : uuids) {
        const auto connection = NM::findConnectionByUuid(uuid);
        if (!connection) {
            continue;
        }
        const Attempt attempt = m_leftovers.take(uuid);
        if (!attempt.isNew) {
            m_previous[connection->path()] = attempt;
            putBack(connection->path(), attempt.name);
        } else if (!connection->settings()->timestamp().isValid()) {
            forget(connection->path(), attempt.name);
        }
    }
}

void NgNetwork::giveUp()
{
    endAttempt(u"cancelled"_s);
}

void NgNetwork::joinSaved(const QString &name, const QString &connection, const QString &device, const QString &accessPoint, const QString &password)
{
    const auto saved = NM::findConnection(connection);
    begin({.name = name, .device = device, .connection = connection, .uuid = saved ? saved->uuid() : QString()});
    // (left with the page while it was being tried: the page follows it again, also when it is tried as it is saved)
    if (const auto kept = Unproven::self()->take(m_attempt.uuid); !kept.previous.isEmpty()) {
        m_previous[connection] = {.name = name, .uuid = m_attempt.uuid, .previous = kept.previous, .tries = kept.tries};
        m_attempt.newPassword = true;
    }
    if (password.isEmpty()) {
        activate(accessPoint);
        return;
    }
    const bool wep = saved && wifiSetting(saved->settings()) && NM::securityTypeFromConnectionSetting(saved->settings()) == NM::StaticWep;
    const QString key = wep ? u"wep-key0"_s : u"psk"_s;
    m_attempt.newPassword = true;
    const auto unread = std::make_shared<bool>(false);
    const auto change = [this, attempt = m_attempt, key, password, unread](NMVariantMapMap &settings, const QVariantMap &before) {
        if (m_attempt.id != attempt.id) {
            return false; // (given up meanwhile)
        }
        const QString old = before.value(key).toString();
        // (that of an attempt given up just now is not the old one)
        if (m_previous.contains(attempt.connection) || m_unread.contains(attempt.uuid)) {
            // (it is known already, or lost)
        } else if (old.isEmpty()) {
            *unread = true;
        } else if (old != password) {
            m_previous[attempt.connection] = {.name = attempt.name, .uuid = attempt.uuid, .previous = {{key, old}}};
        }
        if (const auto kept = m_previous.find(attempt.connection); kept != m_previous.end()) {
            kept->tries.append(password);
        }
        settings[WifiSecurity][key] = password;
        return true;
    };
    amend(connection, change, Secrets::Replaced, [this, id = m_attempt.id, uuid = m_attempt.uuid, accessPoint, name, unread](bool done) {
        if (done && *unread) {
            m_unread.insert(uuid);
        }
        if (m_attempt.id != id) {
            // (given up while it was being written; one more attempt with it says so at its end)
            if (done && *unread && m_attempt.uuid != uuid) {
                Q_EMIT notPutBack(name);
            }
            return;
        }
        if (done) {
            activate(accessPoint);
        } else {
            endAttempt(u"start"_s);
        }
    });
}

void NgNetwork::activate(const QString &accessPoint)
{
    const auto wifi = NM::findNetworkInterface(m_attempt.device).objectCast<NM::WirelessDevice>();
    // (one that is no longer there would be refused: NetworkManager finds another)
    const QString point = wifi && wifi->findAccessPoint(accessPoint) ? accessPoint : u"/"_s;
    m_patience.start(8000);
    m_attempt.asked = true;
    whenAnswered(NM::activateConnection(m_attempt.connection, m_attempt.device, point), [this, id = m_attempt.id, name = m_attempt.name](const QDBusPendingCall &call) {
        const QDBusPendingReply<QDBusObjectPath> reply = call;
        if (m_attempt.id != id) {
            if (!reply.isError() && !m_leaving) {
                leave(reply.value().path(), name);
            }
            return;
        }
        if (reply.isError()) {
            endAttempt(u"start"_s);
            return;
        }
        m_attempt.active = reply.value().path();
        // (it may already be over)
        const auto device = NM::findNetworkInterface(m_attempt.device);
        if (device && device->state() == NM::Device::Activated && isAttempt(device.data())) {
            endAttempt({});
        }
    });
}

void NgNetwork::whenAnswered(const QDBusPendingCall &call, const std::function<void(const QDBusPendingCall &)> &then)
{
    auto *watcher = new QDBusPendingCallWatcher(call, this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [then](QDBusPendingCallWatcher *self) {
        self->deleteLater();
        then(*self);
    });
}

void NgNetwork::whenRefused(const QDBusPendingCall &call, const std::function<void()> &then)
{
    whenAnswered(call, [then](const QDBusPendingCall &answer) {
        if (answer.isError()) {
            then();
        }
    });
}

// (one at a time for each connection: all of it is written back, and the second would undo the first)
void NgNetwork::amend(const QString &path, const Change &change, Secrets secrets, const std::function<void(bool)> &done)
{
    const auto run = [=, this] {
        amendNow(path, change, secrets, [=, this](bool good) {
            auto &waiting = m_amends[path];
            waiting.removeFirst();
            const auto next = waiting.isEmpty() ? std::function<void()>() : waiting.constFirst();
            if (!next) {
                m_amends.remove(path);
            }
            done(good);
            if (next) {
                next();
            }
        });
    };
    auto &waiting = m_amends[path];
    waiting.append(run);
    if (waiting.size() == 1) {
        run();
    }
}

void NgNetwork::amendNow(const QString &path, const Change &change, Secrets secrets, const std::function<void(bool)> &done)
{
    const auto ask = [path](const QString &method, const QVariantList &arguments = {}, int timeout = -1) {
        QDBusMessage message = QDBusMessage::createMethodCall(Service, path, SavedInterface, method);
        message.setArguments(arguments);
        return QDBusConnection::systemBus().asyncCall(message, timeout);
    };
    // (the settings as NetworkManager has them, not as a library reads them: nothing gets lost on the way)
    whenAnswered(ask(u"GetSettings"_s), [=, this](const QDBusPendingCall &read) {
        const QDBusPendingReply<NMVariantMapMap> reply = read;
        if (reply.isError() || reply.value().isEmpty()) {
            done(false);
            return;
        }
        const NMVariantMapMap settings = reply.value();
        const auto write = [=, this](NMVariantMapMap settings, const QVariantMap &before) {
            if (!change(settings, before)) {
                done(false);
                return;
            }
            constexpr uint toDisk = 0x1;
            constexpr uint noAutoconnect = 0x20; // (NetworkManager would try it at once, after a "Cancel" too)
            const uint flags = secrets == Secrets::PutBack ? toDisk | noAutoconnect : toDisk;
            whenAnswered(ask(u"Update2"_s, {QVariant::fromValue(settings), flags, QVariantMap()}), [done](const QDBusPendingCall &written) {
                done(!written.isError());
            });
        };
        // A password kept in the user's own wallet must travel with the change: Plasma takes settings that come back
        // without it as "forget it". One kept by NetworkManager stays by itself when it is left out.
        constexpr uint inTheWallet = 0x1;
        QStringList wanted;
        for (const QString &section : {QString(WifiSecurity), u"802-1x"_s}) {
            const QVariantMap map = settings.value(section);
            for (auto it = map.cbegin(); it != map.cend(); ++it) {
                if (it.key().endsWith("-flags"_L1) && (it.value().toUInt() & inTheWallet)) {
                    wanted.append(section);
                    break;
                }
            }
        }
        if (secrets == Secrets::Replaced) {
            // (the old one, to put it back if need be; a wallet that stays closed does not hold up the attempt)
            whenAnswered(ask(u"GetSecrets"_s, {QString(WifiSecurity)}, wanted.isEmpty() ? -1 : 5000), [=](const QDBusPendingCall &got) {
                const QDBusPendingReply<NMVariantMapMap> found = got;
                write(settings, found.isError() ? QVariantMap() : found.value().value(WifiSecurity));
            });
            return;
        }
        if (wanted.isEmpty() || secrets == Secrets::PutBack) {
            write(settings, {});
            return;
        }
        if (wanted.size() > 1) {
            wanted.removeAll(QString(WifiSecurity)); // (a company network: its secrets are the 802.1x ones)
        }
        const QString section = wanted.constFirst();
        whenAnswered(ask(u"GetSecrets"_s, {section}), [=](const QDBusPendingCall &got) {
            const QDBusPendingReply<NMVariantMapMap> reply = got;
            const QVariantMap found = reply.isError() ? QVariantMap() : reply.value().value(section);
            if (found.isEmpty()) {
                done(false);
                return;
            }
            NMVariantMapMap whole = settings;
            whole[section].insert(found);
            write(whole, {});
        });
    });
}

void NgNetwork::setOption(const QString &connection, const QString &option, bool on)
{
    const auto change = [option, on](NMVariantMapMap &settings, const QVariantMap &) {
        if (option == "autoconnect"_L1) {
            settings[u"connection"_s][option] = on;
        } else if (option == "metered"_L1) {
            settings[u"connection"_s][option] = on ? 1 : 2; // (yes, no)
        }
        return true;
    };
    amend(connection, change, Secrets::Kept, [this](bool done) {
        if (!done) {
            Q_EMIT optionFailed();
        }
        later();
    });
}

void NgNetwork::connectPort(const QString &uni)
{
    const auto device = NM::findNetworkInterface(uni);
    if (!device) {
        return;
    }
    const auto saved = device->availableConnections();
    const QDBusPendingCall call = saved.isEmpty() ? QDBusPendingCall(NM::addAndActivateConnection({}, uni, u"/"_s))
                                                  : QDBusPendingCall(NM::activateConnection(saved.constFirst()->path(), uni, u"/"_s));
    whenRefused(call, [this, uni] {
        Q_EMIT refused(uni);
    });
}

void NgNetwork::disconnectLink(const QString &active)
{
    m_vpnPatience.stop();
    whenRefused(NM::deactivateConnection(active), [this, active] {
        Q_EMIT refused(active);
    });
}

void NgNetwork::vpnAsked(const QString &uuid)
{
    m_vpnAsked = uuid;
    m_vpnErrors.remove(uuid);
    m_vpnPatience.start();
    later();
}

void NgNetwork::vpnState(NM::VpnConnection::State state, NM::VpnConnection::StateChangeReason reason)
{
    later();
    const auto *vpn = qobject_cast<NM::VpnConnection *>(sender());
    if (!vpn || vpn->uuid() != m_vpnAsked || (state != NM::VpnConnection::Failed && state != NM::VpnConnection::Disconnected)) {
        return;
    }
    switch (reason) {
    case NM::VpnConnection::NoneReason:
    case NM::VpnConnection::UserDisconnectedReason:
    case NM::VpnConnection::ConnectionRemovedReason:
        return;
    case NM::VpnConnection::NoSecretsReason:
    case NM::VpnConnection::LoginFailedReason:
        m_vpnErrors[m_vpnAsked] = u"password"_s;
        break;
    case NM::VpnConnection::ConnectTimeoutReason:
        m_vpnErrors[m_vpnAsked] = u"timeout"_s;
        break;
    default:
        m_vpnErrors[m_vpnAsked] = u"other"_s;
    }
}

void NgNetwork::checkInternet()
{
    if (m_running) {
        NM::checkConnectivity();
    }
}

void NgNetwork::copy(const QString &text)
{
    QGuiApplication::clipboard()->setText(text);
}

void NgNetwork::copySecret(const QString &text)
{
    auto *data = new QMimeData;
    data->setText(text);
    // (Plasma's clipboard keeps no history of what carries this)
    data->setData(u"x-kde-passwordManagerHint"_s, "secret");
    QGuiApplication::clipboard()->setMimeData(data);
}

// another page of the settings (the program is unique: started again with a page, the open window shows it)
void NgNetwork::openPage(const QString &pluginId, const QString &uuid)
{
    QStringList arguments{pluginId};
    if (!uuid.isEmpty()) {
        arguments << u"--args"_s << u"Uuid="_s + uuid;
    }
    QProcess::startDetached(QCoreApplication::applicationFilePath(), arguments);
}

bool NgNetwork::running() const
{
    return m_running;
}

bool NgNetwork::wifiCard() const
{
    return m_wifiCard;
}

bool NgNetwork::wifiOn() const
{
    return m_running && NM::isWirelessEnabled();
}

bool NgNetwork::wifiBlocked() const
{
    return m_running && !NM::isWirelessHardwareEnabled();
}

QString NgNetwork::internet() const
{
    switch (m_running ? NM::connectivity() : NM::UnknownConnectivity) {
    case NM::Full:
        return u"full"_s;
    case NM::NoConnectivity:
        return u"none"_s;
    case NM::Limited:
        return u"limited"_s;
    case NM::Portal:
        return u"portal"_s;
    default:
        return u"unknown"_s;
    }
}

QString NgNetwork::signInPage() const
{
    return m_running ? NM::connectivityCheckUri() : QString();
}

QVariantList NgNetwork::links() const
{
    return m_links;
}

QVariantList NgNetwork::ports() const
{
    return m_ports;
}

QVariantList NgNetwork::vpns() const
{
    return m_vpns;
}

QVariantMap NgNetwork::hotspot() const
{
    return m_hotspot;
}

Nearby *NgNetwork::nearby()
{
    return &m_nearby;
}

QString NgNetwork::trying() const
{
    return m_attempt.name;
}

ComputerParts *NgNetwork::parts() const
{
    return ComputerParts::self();
}

#include "ngnetwork.moc"
