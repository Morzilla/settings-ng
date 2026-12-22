/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "ngnetwork.h"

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
        endAttempt(u"start"_s);
        m_dropped = {};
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
    connect(NM::settingsNotifier(), &NM::SettingsNotifier::connectionAdded, this, &NgNetwork::later);
    connect(NM::settingsNotifier(), &NM::SettingsNotifier::connectionRemoved, this, &NgNetwork::later);
    read();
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
        dropLate();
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
            one.device = device->uni();
            one.accessPoint = point->uni();
            // (a network just being tried is not a known one yet)
            if (!(m_attempt.isNew && m_attempt.name == one.name)) {
                if (const auto saved = savedFor(one.name, device, connections); saved && saved->path() != m_removed) {
                    one.known = true;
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

void NgNetwork::follow(const QString &name)
{
    const Network *network = m_nearby.find(name);
    m_attempt = Attempt{.name = name, .device = network ? network->device : QString(), .isNew = !network || !network->known};
    if (m_dropped.name == name) {
        m_dropped = {};
    }
    m_patience.start(8000);
    Q_EMIT tryingChanged();
    read();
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
        const auto active = device->activeConnection();
        const auto connection = active ? active->connection() : NM::Connection::Ptr();
        if (!connection || nameOf(connection->settings()) != m_attempt.name) {
            return;
        }
        if (!m_attempt.begun) {
            m_attempt.begun = true;
            m_attempt.device = device->uni();
            m_attempt.connection = connection->path();
            m_patience.start(100000); // (longer than NetworkManager waits for an address)
        }
        m_attempt.active = active->path();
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
    if (!undo(attempt, reason != "address"_L1)) {
        // NetworkManager may have it still to come: it must not connect after all
        m_dropped = attempt;
        m_droppedAt.start();
    }
    read();
}

// What was saved for this attempt alone goes, or a wrong password would be tried again at every start; not when only the
// address was missing ("remove" is false): there the password was right. A network known before is only left. False if
// nothing of the attempt is there yet.
bool NgNetwork::undo(const Attempt &attempt, bool remove)
{
    QString saved = attempt.connection;
    QString path = attempt.active;
    const auto actives = NM::activeConnections();
    for (const NM::ActiveConnection::Ptr &active : actives) {
        const auto connection = active->connection();
        if (!path.isEmpty() || !connection || active->state() > NM::ActiveConnection::Activated) {
            continue;
        }
        const auto settings = connection->settings();
        if (wifiSetting(settings) && !isHotspot(settings) && nameOf(settings) == attempt.name && (attempt.device.isEmpty() || active->devices().contains(attempt.device))) {
            saved = connection->path();
            path = active->path();
        }
    }
    const auto connection = saved.isEmpty() ? NM::Connection::Ptr() : NM::findConnection(saved);
    if (attempt.isNew && remove && connection && !connection->settings()->timestamp().isValid()) {
        m_removed = connection->path();
        connection->remove();
    } else if (!path.isEmpty() && NM::findActiveConnection(path)) {
        NM::deactivateConnection(path);
    }
    return !path.isEmpty();
}

void NgNetwork::dropLate()
{
    constexpr int longEnough = 15000;
    if (!m_dropped.name.isEmpty() && (m_droppedAt.hasExpired(longEnough) || undo(m_dropped, true))) {
        m_dropped = {};
    }
}

void NgNetwork::giveUp()
{
    endAttempt(u"cancelled"_s);
}

void NgNetwork::joinWithNewPassword(const QString &name, const QString &password)
{
    const Network *network = m_nearby.find(name);
    if (!network || !network->known) {
        return;
    }
    const Network target = *network;
    follow(name);
    const auto change = [password, wep = target.wep](NMVariantMapMap &settings) {
        settings[WifiSecurity][wep ? u"wep-key0"_s : u"psk"_s] = password;
    };
    amend(target.connection, change, [this, target](bool done) {
        if (m_attempt.name != target.name) {
            return; // (given up meanwhile)
        }
        if (!done) {
            endAttempt(u"start"_s);
            return;
        }
        whenRefused(NM::activateConnection(target.connection, target.device, target.accessPoint), [this, target] {
            if (m_attempt.name == target.name) {
                endAttempt(u"start"_s);
                m_dropped = {}; // (nothing is to come)
            }
        });
    });
}

void NgNetwork::whenRefused(const QDBusPendingCall &call, const std::function<void()> &then)
{
    auto *watcher = new QDBusPendingCallWatcher(call, this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [then](QDBusPendingCallWatcher *self) {
        self->deleteLater();
        if (self->isError()) {
            then();
        }
    });
}

// (one at a time for each connection: all of it is written back, and the second would undo the first)
void NgNetwork::amend(const QString &path, const Change &change, const std::function<void(bool)> &done)
{
    const auto run = [=, this] {
        amendNow(path, change, [=, this](bool good) {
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

void NgNetwork::amendNow(const QString &path, const Change &change, const std::function<void(bool)> &done)
{
    const auto ask = [path](const QString &method, const QVariantList &arguments = {}) {
        QDBusMessage message = QDBusMessage::createMethodCall(Service, path, SavedInterface, method);
        message.setArguments(arguments);
        return QDBusConnection::systemBus().asyncCall(message);
    };
    const auto then = [this](const QDBusPendingCall &call, const std::function<void(QDBusPendingCallWatcher *)> &next) {
        auto *watcher = new QDBusPendingCallWatcher(call, this);
        connect(watcher, &QDBusPendingCallWatcher::finished, this, [next](QDBusPendingCallWatcher *self) {
            self->deleteLater();
            next(self);
        });
    };
    // (the settings as NetworkManager has them, not as a library reads them: nothing gets lost on the way)
    then(ask(u"GetSettings"_s), [=](QDBusPendingCallWatcher *read) {
        const QDBusPendingReply<NMVariantMapMap> reply = *read;
        if (reply.isError() || reply.value().isEmpty()) {
            done(false);
            return;
        }
        NMVariantMapMap settings = reply.value();
        const auto write = [=](NMVariantMapMap settings) {
            change(settings);
            constexpr uint toDisk = 0x1;
            then(ask(u"Update2"_s, {QVariant::fromValue(settings), toDisk, QVariantMap()}), [done](QDBusPendingCallWatcher *written) {
                done(!written->isError());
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
        if (wanted.isEmpty()) {
            write(settings);
            return;
        }
        if (wanted.size() > 1) {
            wanted.removeAll(QString(WifiSecurity)); // (a company network: its secrets are the 802.1x ones)
        }
        const QString section = wanted.constFirst();
        // (a new password replaces the old one: there is nothing to fetch)
        NMVariantMapMap trial;
        change(trial);
        if (trial.contains(section)) {
            write(settings);
            return;
        }
        then(ask(u"GetSecrets"_s, {section}), [=](QDBusPendingCallWatcher *got) {
            const QDBusPendingReply<NMVariantMapMap> secrets = *got;
            const QVariantMap found = secrets.isError() ? QVariantMap() : secrets.value().value(section);
            if (found.isEmpty()) {
                done(false);
                return;
            }
            NMVariantMapMap whole = settings;
            whole[section].insert(found);
            write(whole);
        });
    });
}

void NgNetwork::setOption(const QString &connection, const QString &option, bool on)
{
    const auto change = [option, on](NMVariantMapMap &settings) {
        if (option == "autoconnect"_L1) {
            settings[u"connection"_s][option] = on;
        } else if (option == "metered"_L1) {
            settings[u"connection"_s][option] = on ? 1 : 2; // (yes, no)
        }
    };
    amend(connection, change, [this](bool done) {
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

#include "ngnetwork.moc"
