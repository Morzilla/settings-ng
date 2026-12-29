/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "ngbluetooth.h"

#include <KPluginFactory>

#include <QClipboard>
#include <QCoreApplication>
#include <QDBusArgument>
#include <QDBusConnectionInterface>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QDBusVariant>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QProcess>

using namespace Qt::StringLiterals;

K_PLUGIN_CLASS_WITH_JSON(NgBluetooth, "kcm_ngbluetooth.json")

using ObjectMap = QMap<QDBusObjectPath, QMap<QString, QVariantMap>>;

namespace
{
constexpr auto Bluez = "org.bluez"_L1;
constexpr auto Adapter = "org.bluez.Adapter1"_L1;
constexpr auto Device = "org.bluez.Device1"_L1;
constexpr auto Battery = "org.bluez.Battery1"_L1;
constexpr auto AgentManager = "org.bluez.AgentManager1"_L1;
constexpr auto Properties = "org.freedesktop.DBus.Properties"_L1;
constexpr auto ObjectManager = "org.freedesktop.DBus.ObjectManager"_L1;

constexpr int Quick = 10000;
constexpr int ToStart = 30000;
constexpr int ToConnect = 40000;
// (someone has to read a code and answer: BlueZ itself gives up after a minute)
constexpr int ToPair = 90000;
constexpr int SearchTime = 60000;
constexpr uint VisibleSeconds = 180;

// (every radio of them: with another one free, the Bluetooth can be turned on)
bool hardBlocked()
{
    const QDir radios(u"/sys/class/rfkill"_s);
    const auto entries = radios.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    const auto word = [&radios](const QString &entry, QLatin1StringView file) {
        QFile source(radios.filePath(entry + u'/' + file));
        return source.open(QIODevice::ReadOnly) ? source.readAll().trimmed() : QByteArray();
    };
    bool any = false;
    for (const QString &entry : entries) {
        if (word(entry, "type"_L1) == "bluetooth") {
            if (word(entry, "hard"_L1) != "1") {
                return false;
            }
            any = true;
        }
    }
    return any;
}

// (nor is a code wrong where there was none)
QString reasonWithoutCode(const QDBusError &error, const QString &instead)
{
    const QString reason = BluetoothDevice::reasonOf(error.name(), error.message());
    return reason == "code"_L1 ? instead : reason;
}

// a phone or a computer is paired to give and take files: that it does not "connect" is no failure
bool staysApart(const QString &icon, uint deviceClass)
{
    const uint major = deviceClass >> 8 & 0x1f;
    return icon == "phone"_L1 || icon == "computer"_L1 || major == 1 || major == 2;
}
}

NgBluetooth::NgBluetooth(QObject *parent, const KPluginMetaData &data)
    : KQuickConfigModule(parent, data)
{
    setButtons(NoAdditionalButton);
    qDBusRegisterMetaType<QMap<QString, QVariantMap>>();
    qDBusRegisterMetaType<ObjectMap>();

    m_later.setSingleShot(true);
    m_later.setInterval(30);
    connect(&m_later, &QTimer::timeout, this, &NgBluetooth::picture);
    m_turnPatience.setSingleShot(true);
    m_turnPatience.setInterval(6000);
    connect(&m_turnPatience, &QTimer::timeout, this, [this] {
        const bool done = m_turning == "on"_L1 ? m_on : adaptersOn().isEmpty();
        m_turnFailed = done ? QString() : m_turning;
        m_turning.clear();
        refresh();
        Q_EMIT turningChanged();
        later();
    });
    m_searchTime.setSingleShot(true);
    m_searchTime.setInterval(SearchTime);
    connect(&m_searchTime, &QTimer::timeout, this, &NgBluetooth::stopSearch);

    connect(&m_agent, &PairingAgent::asked, this, [this](const QString &kind, const QString &code, int entered) {
        if (!m_pairing.isEmpty()) {
            m_codeAsked = m_codeAsked || kind != "allow"_L1;
            setPairing(kind, code, entered);
        }
    });
    connect(&m_agent, &PairingAgent::withdrawn, this, [this] {
        if (!m_pairing.isEmpty()) {
            setPairing(u"begin"_s);
        }
    });

    auto bus = QDBusConnection::systemBus();
    bus.connect(Bluez, {}, ObjectManager, u"InterfacesAdded"_s, this, SLOT(interfacesAdded(QDBusMessage)));
    bus.connect(Bluez, {}, ObjectManager, u"InterfacesRemoved"_s, this, SLOT(interfacesRemoved(QDBusMessage)));
    bus.connect(Bluez, {}, Properties, u"PropertiesChanged"_s, this, SLOT(propertiesChanged(QDBusMessage)));
    auto *watcher = new QDBusServiceWatcher(Bluez, bus, QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(watcher, &QDBusServiceWatcher::serviceOwnerChanged, this, [this](const QString &, const QString &, const QString &owner) {
        lost();
        m_ready = owner.isEmpty();
        if (!owner.isEmpty()) {
            read();
        } else {
            later();
        }
    });
    if (bus.interface() && bus.interface()->isServiceRegistered(Bluez)) {
        read();
    } else {
        m_ready = true;
    }
    m_blocked = hardBlocked();
}

NgBluetooth::~NgBluetooth()
{
    leave();
    if (!m_pairing.isEmpty()) {
        // (BlueZ finishes connecting by itself: only the agent goes with the page)
        call(u"/org/bluez"_s, AgentManager, u"UnregisterAgent"_s, {QVariant::fromValue(QDBusObjectPath(m_agent.path()))}, Quick);
    }
}

// --- what BlueZ says

void NgBluetooth::read()
{
    const int mine = ++m_reading;
    const auto question = QDBusMessage::createMethodCall(Bluez, u"/"_s, ObjectManager, u"GetManagedObjects"_s);
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(question, Quick), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, mine, watcher] {
        watcher->deleteLater();
        if (mine != m_reading) {
            return;
        }
        const QDBusPendingReply<ObjectMap> reply = *watcher;
        m_objects.clear();
        m_running = !reply.isError();
        m_ready = true;
        m_starting = false;
        const QString error = reply.error().name();
        m_silent = !m_running && !error.endsWith("ServiceUnknown"_L1) && !error.endsWith("NameHasNoOwner"_L1);
        if (m_silent) {
            QTimer::singleShot(3000, this, [this, mine] {
                if (mine == m_reading) {
                    read();
                }
            });
        }
        if (m_running) {
            const ObjectMap objects = reply.value();
            for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
                m_objects.insert(it.key().path(), it.value());
            }
        }
        picture();
    });
}

void NgBluetooth::lost()
{
    ++m_reading;
    m_running = false;
    m_silent = false;
    m_objects.clear();
    m_attempts.clear();
    m_failures.clear();
    m_arrivals.clear();
    if (!m_pairing.isEmpty()) {
        endPairing(u"off"_s);
    }
    endSearch({});
}

void NgBluetooth::later()
{
    if (!m_later.isActive()) {
        m_later.start();
    }
}

void NgBluetooth::interfacesAdded(const QDBusMessage &message)
{
    const auto arguments = message.arguments();
    if (arguments.size() < 2) {
        return;
    }
    const QString path = qdbus_cast<QDBusObjectPath>(arguments.at(0)).path();
    const auto interfaces = qdbus_cast<QMap<QString, QVariantMap>>(arguments.at(1));
    for (auto it = interfaces.cbegin(); it != interfaces.cend(); ++it) {
        m_objects[path].insert(it.key(), it.value());
    }
    later();
}

void NgBluetooth::interfacesRemoved(const QDBusMessage &message)
{
    const auto arguments = message.arguments();
    if (arguments.size() < 2) {
        return;
    }
    const QString path = qdbus_cast<QDBusObjectPath>(arguments.at(0)).path();
    const auto object = m_objects.find(path);
    if (object == m_objects.end()) {
        return;
    }
    const auto interfaces = qdbus_cast<QStringList>(arguments.at(1));
    for (const QString &interface : interfaces) {
        object->remove(interface);
    }
    if (interfaces.contains(Device)) {
        m_attempts.remove(path);
        m_arrivals.removeAll(path);
        if (m_pairing.value(u"path"_s).toString() == path) {
            endPairing(u"gone"_s);
        }
    }
    if (object->isEmpty()) {
        m_objects.erase(object);
    }
    later();
}

void NgBluetooth::propertiesChanged(const QDBusMessage &message)
{
    const auto arguments = message.arguments();
    const auto object = m_objects.find(message.path());
    if (arguments.size() < 3 || object == m_objects.end()) {
        return;
    }
    const QString interface = arguments.at(0).toString();
    QVariantMap &properties = (*object)[interface];
    const auto news = qdbus_cast<QVariantMap>(arguments.at(1));
    for (auto it = news.cbegin(); it != news.cend(); ++it) {
        properties.insert(it.key(), it.value());
    }
    const auto dropped = qdbus_cast<QStringList>(arguments.at(2));
    for (const QString &name : dropped) {
        properties.remove(name);
    }
    if (interface == Device && news.contains(u"Connected"_s)) {
        const bool connected = news.value(u"Connected"_s).toBool();
        // (whichever of the two did not work, it has now)
        if (connected || m_failures.value(message.path()) == "still"_L1) {
            m_failures.remove(message.path());
        }
    }
    later();
}

QVariant NgBluetooth::value(const QString &path, QLatin1StringView interface, QLatin1StringView property) const
{
    return m_objects.value(path).value(interface).value(property);
}

QString NgBluetooth::nameOf(const QString &path) const
{
    return value(path, Device, "Alias"_L1).toString();
}

QStringList NgBluetooth::adaptersOn() const
{
    QStringList result;
    for (auto it = m_objects.cbegin(); it != m_objects.cend(); ++it) {
        if (it->contains(Adapter) && it->value(Adapter).value(u"Powered"_s).toBool()) {
            result.append(it.key());
        }
    }
    return result;
}

// the ones not yet as they were asked to be
QStringList NgBluetooth::adaptersToTurn() const
{
    if (m_turning != "on"_L1) {
        return adaptersOn();
    }
    // (an adapter that one keeps off stays off)
    const bool some = std::any_of(m_wereOn.cbegin(), m_wereOn.cend(), [this](const QString &path) {
        return m_objects.value(path).contains(Adapter);
    });
    QStringList result;
    for (auto it = m_objects.cbegin(); it != m_objects.cend(); ++it) {
        if (it->contains(Adapter) && !it->value(Adapter).value(u"Powered"_s).toBool() && (!some || m_wereOn.contains(it.key()))) {
            result.append(it.key());
        }
    }
    return result;
}

// one that is on, if there are several; the same as before as long as it can be
void NgBluetooth::chooseAdapter()
{
    const QStringList on = adaptersOn();
    if (m_objects.value(m_main).contains(Adapter) && (on.isEmpty() || on.contains(m_main) || !m_turning.isEmpty())) {
        return;
    }
    m_main = on.value(0);
    for (auto it = m_objects.cbegin(); m_main.isEmpty() && it != m_objects.cend(); ++it) {
        if (it->contains(Adapter)) {
            m_main = it.key();
        }
    }
}

void NgBluetooth::picture()
{
    m_later.stop();
    m_adapters = 0;
    m_connected = 0;
    m_nameless = 0;
    m_inputs.clear();
    m_knownNow.clear();
    chooseAdapter();
    const QString adapter = m_main;
    m_on = value(adapter, Adapter, "Powered"_L1).toBool();

    const bool visible = m_on && value(adapter, Adapter, "Discoverable"_L1).toBool();
    if (visible != m_visible) {
        m_visible = visible;
        if (!visible) {
            m_visibleUntil = 0;
        }
    }

    QList<BluetoothDevice> known;
    QList<BluetoothDevice> near;
    for (auto it = m_objects.cbegin(); it != m_objects.cend(); ++it) {
        if (it->contains(Adapter)) {
            ++m_adapters;
        }
        const auto found = it->constFind(Device);
        if (found == it->cend()) {
            continue;
        }
        const QVariantMap &properties = *found;
        const QString its = properties.value(u"Adapter"_s).value<QDBusObjectPath>().path();
        if (!value(its, Adapter, "Powered"_L1).toBool()) {
            continue;
        }
        BluetoothDevice device;
        device.path = it.key();
        device.address = properties.value(u"Address"_s).toString();
        device.name = properties.value(u"Alias"_s).toString();
        // (without a name BlueZ gives the address, with dashes)
        device.named = !device.name.isEmpty() && (properties.contains(u"Name"_s) || device.name != QString(device.address).replace(u':', u'-'));
        if (device.name.isEmpty()) {
            device.name = device.address;
        }
        device.icon = properties.value(u"Icon"_s).toString();
        device.deviceClass = properties.value(u"Class"_s).toUInt();
        device.appearance = properties.value(u"Appearance"_s).toInt();
        device.uuids = properties.value(u"UUIDs"_s).toStringList();
        device.connected = properties.value(u"Connected"_s).toBool();
        device.trusted = properties.value(u"Trusted"_s).toBool();
        device.blocked = properties.value(u"Blocked"_s).toBool();
        device.action = m_attempts.value(device.path).action;
        device.failure = m_failures.value(device.path);
        if (device.connected && it->contains(Battery)) {
            device.battery = it->value(Battery).value(u"Percentage"_s, -1).toInt();
        }
        // (turning Bluetooth off cuts the ones of the other adapters too)
        if (device.connected && device.isInput()) {
            m_inputs.append(device.name);
        }
        if (its != adapter) {
            continue;
        }
        const bool pairing = m_pairing.value(u"path"_s).toString() == device.path;
        const bool added = m_added.value(u"path"_s).toString() == device.path;
        const bool paired = properties.value(u"Paired"_s).toBool() || device.trusted;
        if (paired || (!pairing && !device.connected)) {
            m_tried.remove(device.path);
        }
        // (a device connects before it is paired, and for a while after it could not be: it stays where one is looking at it)
        const bool mine = !pairing && (paired || (device.connected && !m_tried.contains(device.path)));
        if (mine) {
            known.append(device);
            m_connected += device.connected;
            m_knownNow.insert(device.path, device.connected);
        }
        if (m_searched && (!mine || added)) {
            m_nameless += !device.named;
            if (device.named || m_showNameless || pairing || added) {
                near.append(device);
                if (!m_arrivals.contains(device.path)) {
                    m_arrivals.append(device.path);
                }
            }
        }
    }
    const QString added = m_added.value(u"path"_s).toString();
    if (!m_knownNow.contains(added)) {
        m_added.clear();
    } else if (!m_knownNow.value(added).toBool()) {
        m_added.insert(u"apart"_s, true);
    } else if (m_added.value(u"apart"_s).toBool()) {
        // (it has connected since: nothing of it is left to say)
        m_added.insert(u"outcome"_s, QString());
    }
    BluetoothDevice::sort(known);
    std::sort(near.begin(), near.end(), [this](const BluetoothDevice &a, const BluetoothDevice &b) {
        return a.named != b.named ? a.named : m_arrivals.indexOf(a.path) < m_arrivals.indexOf(b.path);
    });
    m_known.setDevices(known);
    m_nearby.setDevices(near);

    if (!m_turning.isEmpty() && m_on == (m_turning == "on"_L1) && adaptersToTurn().isEmpty()) {
        m_turning.clear();
        m_turnPatience.stop();
        Q_EMIT turningChanged();
    }
    if (m_on && m_turning.isEmpty()) {
        m_wereOn.clear();
    }
    if (!m_turnFailed.isEmpty() && m_on == (m_turnFailed == "on"_L1)) {
        m_turnFailed.clear();
        Q_EMIT turningChanged();
    }
    if (!m_on) {
        endSearch({});
        if (!m_pairing.isEmpty()) {
            endPairing(u"off"_s);
        }
    }
    Q_EMIT changed();
}

// --- what one asks of it

void NgBluetooth::call(const QString &path, QLatin1StringView interface, const QString &method, const QVariantList &arguments, int timeout, const Done &done)
{
    auto question = QDBusMessage::createMethodCall(Bluez, path, interface, method);
    question.setArguments(arguments);
    // (nothing of this is worth starting BlueZ for, if it has just gone)
    question.setAutoStartService(false);
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(question, timeout), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [watcher, done] {
        watcher->deleteLater();
        if (done) {
            done(watcher->error());
        }
    });
}

void NgBluetooth::set(const QString &path, QLatin1StringView interface, const QString &property, const QVariant &value, const Done &done)
{
    call(path, Properties, u"Set"_s, {QString(interface), property, QVariant::fromValue(QDBusVariant(value))}, Quick, done);
}

void NgBluetooth::refresh()
{
    const bool blocked = hardBlocked();
    if (blocked != m_blocked) {
        m_blocked = blocked;
        Q_EMIT changed();
    }
}

void NgBluetooth::startService()
{
    m_starting = true;
    Q_EMIT changed();
    auto question = QDBusMessage::createMethodCall(u"org.freedesktop.DBus"_s, u"/org/freedesktop/DBus"_s, u"org.freedesktop.DBus"_s, u"StartServiceByName"_s);
    question.setArguments({QString(Bluez), 0U});
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(question, ToStart), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        watcher->deleteLater();
        if (watcher->isError()) {
            m_starting = false;
            Q_EMIT changed();
            Q_EMIT refused(u"service"_s);
        } else {
            // (it may have been there already: then nothing else says so)
            read();
        }
    });
}

void NgBluetooth::turn(bool on)
{
    // (one thing at a time: asked for before the other is over, it would find things as they were)
    if (!m_turning.isEmpty()) {
        return;
    }
    m_turning = on ? u"on"_s : u"off"_s;
    m_turnFailed.clear();
    m_turnPatience.start();
    if (!on) {
        m_wereOn = adaptersOn();
        cancelPairing();
        stopSearch();
    }
    refresh();
    Q_EMIT turningChanged();
    power(8);
}

// (an adapter just let free by the switch of all radios takes a moment before it listens)
void NgBluetooth::power(int tries)
{
    if (m_turning.isEmpty() || tries == 0) {
        return;
    }
    const QStringList adapters = adaptersToTurn();
    for (const QString &path : adapters) {
        set(path, Adapter, u"Powered"_s, m_turning == "on"_L1);
    }
    if (!adapters.isEmpty() || m_adapters == 0) {
        QTimer::singleShot(700, this, [this, tries] {
            power(tries - 1);
        });
    }
}

namespace
{
// (of the program, whichever page began them)
int searches = 0;

// Refused, it is asked once more: the radio would go on searching as long as the program is open. The page may be gone by
// then, and a search begun meanwhile is not the one to stop.
void stopDiscovery(const QString &adapter, bool again = true)
{
    auto question = QDBusMessage::createMethodCall(Bluez, adapter, Adapter, u"StopDiscovery"_s);
    question.setAutoStartService(false);
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(question, Quick), qApp);
    QObject::connect(watcher, &QDBusPendingCallWatcher::finished, qApp, [watcher, adapter, again, search = searches] {
        watcher->deleteLater();
        if (watcher->isError() && again) {
            QTimer::singleShot(700, qApp, [adapter, search] {
                if (searches == search) {
                    stopDiscovery(adapter, false);
                }
            });
        }
    });
}
}

void NgBluetooth::search()
{
    if (m_searching || !m_on) {
        return;
    }
    m_searchAdapter = m_main;
    m_added.clear();
    m_searching = true;
    m_searched = true;
    m_searchEnd.clear();
    m_searchTime.start();
    ++searches;
    call(m_searchAdapter, Adapter, u"StartDiscovery"_s, {}, Quick, [this](const QDBusError &error) {
        // (in progress: it was searching already)
        if (error.isValid() && BluetoothDevice::reasonOf(error.name(), error.message()) != "busy"_L1) {
            endSearch(u"failed"_s);
        }
    });
    Q_EMIT searchingChanged();
    later();
}

void NgBluetooth::stopSearch()
{
    if (m_searching) {
        stopDiscovery(m_searchAdapter);
        endSearch(u"done"_s);
    }
}

void NgBluetooth::endSearch(const QString &how)
{
    m_searchTime.stop();
    if (m_searching || (how.isEmpty() && !m_searchEnd.isEmpty())) {
        m_searching = false;
        m_searchEnd = how;
        Q_EMIT searchingChanged();
    }
}

void NgBluetooth::connectDevice(const QString &path)
{
    if (!m_attempts.value(path).action.isEmpty() || !m_objects.contains(path)) {
        return;
    }
    const int number = ++m_number;
    m_attempts.insert(path, {number, u"connecting"_s});
    m_failures.remove(path);
    const bool blocked = value(path, Device, "Blocked"_L1).toBool();
    if (blocked) {
        set(path, Device, u"Blocked"_s, false);
    }
    later();
    call(path, Device, u"Connect"_s, {}, ToConnect, [this, path, number, blocked](const QDBusError &error) {
        if (blocked && error.isValid() && !value(path, Device, "Connected"_L1).toBool()) {
            set(path, Device, u"Blocked"_s, true); // (as it was: it was let in only to connect now)
        }
        if (m_attempts.value(path).number != number) {
            return;
        }
        m_attempts.remove(path);
        if (error.isValid() && !value(path, Device, "Connected"_L1).toBool() && !error.name().endsWith("AlreadyConnected"_L1)) {
            if (error.type() == QDBusError::NoReply) {
                call(path, Device, u"Disconnect"_s, {}, Quick); // (nothing goes on behind what is told)
            }
            m_failures.insert(path, reasonWithoutCode(error, u"other"_s));
        }
        later();
    });
}

void NgBluetooth::disconnectDevice(const QString &path)
{
    const int number = ++m_number;
    m_attempts.insert(path, {number, u"disconnecting"_s});
    m_failures.remove(path);
    later();
    call(path, Device, u"Disconnect"_s, {}, Quick, [this, path, number](const QDBusError &error) {
        if (m_attempts.value(path).number == number) {
            m_attempts.remove(path);
            if (error.isValid() && value(path, Device, "Connected"_L1).toBool()) {
                m_failures.insert(path, u"still"_s);
            }
            later();
        }
    });
}

void NgBluetooth::clearFailure(const QString &path)
{
    if (m_failures.remove(path)) {
        later();
    }
}

void NgBluetooth::setTrusted(const QString &path, bool trusted)
{
    set(path, Device, u"Trusted"_s, trusted, [this](const QDBusError &error) {
        if (error.isValid()) {
            Q_EMIT refused(u"trusted"_s);
        }
    });
}

void NgBluetooth::rename(const QString &path, const QString &name)
{
    set(path, Device, u"Alias"_s, name.trimmed(), [this](const QDBusError &error) {
        if (error.isValid()) {
            Q_EMIT refused(u"name"_s);
        }
    });
}

void NgBluetooth::forget(const QString &path)
{
    const QString adapter = value(path, Device, "Adapter"_L1).value<QDBusObjectPath>().path();
    if (adapter.isEmpty()) {
        return;
    }
    call(adapter, Adapter, u"RemoveDevice"_s, {QVariant::fromValue(QDBusObjectPath(path))}, Quick, [this, path](const QDBusError &error) {
        if (error.isValid() && m_objects.contains(path)) {
            Q_EMIT refused(u"forget"_s);
            return;
        }
        m_failures.remove(path);
        m_objects.remove(path);
        m_known.drop(path);
        later();
    });
}

// --- pairing

void NgBluetooth::setPairing(const QString &stage, const QString &code, int entered)
{
    m_pairing.insert(u"stage"_s, stage);
    m_pairing.insert(u"code"_s, code);
    m_pairing.insert(u"entered"_s, entered);
    Q_EMIT pairingChanged();
}

void NgBluetooth::pair(const QString &path)
{
    if (!m_pairing.isEmpty() || !m_objects.contains(path)) {
        return;
    }
    // (while it searches, the radio has little time for one device)
    stopSearch();
    const int number = ++m_pairNumber;
    m_failures.remove(path);
    m_added.clear();
    m_codeAsked = false;
    m_tried.insert(path);
    m_pairing = {{u"path"_s, path}, {u"name"_s, nameOf(path)}};
    setPairing(u"begin"_s);

    auto bus = QDBusConnection::systemBus();
    if (!m_agent.begin(path, bus.interface()->serviceOwner(Bluez))) {
        endPairing(u"other"_s);
        return;
    }
    call(u"/org/bluez"_s, AgentManager, u"RegisterAgent"_s, {QVariant::fromValue(QDBusObjectPath(m_agent.path())), u"KeyboardDisplay"_s}, Quick,
         [this, path, number](const QDBusError &refusal) {
             if (number != m_pairNumber || m_pairing.isEmpty()) {
                 return;
             }
             if (refusal.isValid()) {
                 endPairing(u"other"_s);
                 return;
             }
             call(path, Device, u"Pair"_s, {}, ToPair, [this, path, number](const QDBusError &error) {
                 if (number != m_pairNumber || m_pairing.isEmpty()) {
                     return;
                 }
                 if (!error.isValid() || error.name().endsWith("AlreadyExists"_L1) || value(path, Device, "Paired"_L1).toBool()) {
                     joinPaired(path);
                     return;
                 }
                 if (error.type() == QDBusError::NoReply) {
                     call(path, Device, u"CancelPairing"_s, {}, Quick);
                 }
                 endPairing(m_codeAsked ? BluetoothDevice::reasonOf(error.name(), error.message()) : reasonWithoutCode(error, u"unpaired"_s));
             });
         });
}

void NgBluetooth::joinPaired(const QString &path)
{
    setPairing(u"connect"_s);
    // (without this it could not come back by itself when it is turned on)
    setTrusted(path, true);
    const int number = m_pairNumber;
    call(path, Device, u"Connect"_s, {}, ToConnect, [this, path, number](const QDBusError &error) {
        if (number != m_pairNumber || m_pairing.isEmpty()) {
            return;
        }
        const bool failed = error.isValid() && !error.name().endsWith("AlreadyConnected"_L1) && !value(path, Device, "Connected"_L1).toBool()
            && !staysApart(value(path, Device, "Icon"_L1).toString(), value(path, Device, "Class"_L1).toUInt());
        if (failed) {
            m_failures.insert(path, reasonWithoutCode(error, u"other"_s));
        }
        endPairing(failed ? u"half"_s : QString());
    });
}

void NgBluetooth::endPairing(const QString &failure)
{
    const QString path = m_pairing.value(u"path"_s).toString();
    const QString name = m_pairing.value(u"name"_s).toString();
    ++m_pairNumber;
    m_pairing.clear();
    m_agent.end();
    const bool done = failure.isEmpty() || failure == "half"_L1 || failure == "later"_L1;
    if (done) {
        m_added = {{u"path"_s, path}, {u"outcome"_s, failure}};
    }
    call(u"/org/bluez"_s, AgentManager, u"UnregisterAgent"_s, {QVariant::fromValue(QDBusObjectPath(m_agent.path()))}, Quick);
    if (done) {
        picture(); // (its row goes on from one thing to the other)
    } else {
        later();
    }
    Q_EMIT pairingChanged();
    if (failure != "cancel"_L1) {
        Q_EMIT paired(path, name, failure);
    }
}

void NgBluetooth::answer(bool yes)
{
    if (m_pairing.isEmpty()) {
        return;
    }
    if (yes) {
        m_agent.accept();
        setPairing(u"begin"_s);
    } else {
        cancelPairing();
    }
}

void NgBluetooth::answerCode(const QString &code)
{
    if (!m_pairing.isEmpty()) {
        m_agent.write(code);
        setPairing(u"begin"_s);
    }
}

void NgBluetooth::cancelPairing()
{
    if (m_pairing.isEmpty()) {
        return;
    }
    const QString path = m_pairing.value(u"path"_s).toString();
    const bool already = m_pairing.value(u"stage"_s) == "connect"_L1;
    m_agent.refuse();
    if (already && value(path, Device, "Connected"_L1).toBool()) {
        endPairing({}); // (it has connected meanwhile: a mouse or a keyboard may be in use already)
        return;
    }
    call(path, Device, already ? u"Disconnect"_s : u"CancelPairing"_s, {}, Quick);
    endPairing(already ? u"later"_s : u"cancel"_s);
}

void NgBluetooth::clearAdded()
{
    m_added.clear();
    later();
}

void NgBluetooth::leave()
{
    stopSearch();
    // (paired already: it may as well finish)
    if (m_pairing.value(u"stage"_s) != "connect"_L1) {
        cancelPairing();
    }
    m_failures.clear();
    m_added.clear();
    if (!m_turnFailed.isEmpty()) {
        m_turnFailed.clear();
        Q_EMIT turningChanged();
    }
    later();
}

// --- this computer

void NgBluetooth::setComputerName(const QString &name)
{
    set(m_main, Adapter, u"Alias"_s, name.trimmed(), [this](const QDBusError &error) {
        if (error.isValid()) {
            Q_EMIT refused(u"computer"_s);
        }
    });
}

void NgBluetooth::setVisible(bool visible)
{
    const QString adapter = m_main;
    const Done done = [this, visible](const QDBusError &error) {
        if (error.isValid()) {
            m_visibleUntil = 0;
            Q_EMIT refused(u"visible"_s);
        } else if (visible) {
            m_visibleUntil = QDateTime::currentMSecsSinceEpoch() + VisibleSeconds * 1000.0;
            Q_EMIT changed();
        }
    };
    if (!visible) {
        set(adapter, Adapter, u"Discoverable"_s, false, done);
        return;
    }
    // (visible only once its end is sure: without the limit it would stay so for as long as the adapter is set to)
    set(adapter, Adapter, u"DiscoverableTimeout"_s, VisibleSeconds, [this, adapter, done](const QDBusError &error) {
        if (error.isValid()) {
            done(error);
        } else {
            set(adapter, Adapter, u"Discoverable"_s, true, done);
        }
    });
}

// --- elsewhere

void NgBluetooth::openWizard()
{
    QProcess::startDetached(u"bluedevil-wizard"_s, {});
}

void NgBluetooth::openPage(const QString &pluginId)
{
    // (the program is unique: started again with a page, the window that is open shows it)
    QProcess::startDetached(QCoreApplication::applicationFilePath(), {pluginId});
}

void NgBluetooth::copy(const QString &text)
{
    QGuiApplication::clipboard()->setText(text);
}

// --- the properties

bool NgBluetooth::ready() const
{
    return m_ready;
}

bool NgBluetooth::running() const
{
    return m_running;
}

QString NgBluetooth::waiting() const
{
    return !m_ready ? u"answer"_s : m_starting ? u"start"_s : m_silent ? u"silent"_s : QString();
}

int NgBluetooth::adapters() const
{
    return m_adapters;
}

bool NgBluetooth::on() const
{
    return m_on;
}

bool NgBluetooth::blocked() const
{
    return m_blocked;
}

QString NgBluetooth::turning() const
{
    return m_turning;
}

QString NgBluetooth::turnFailed() const
{
    return m_turnFailed;
}

QString NgBluetooth::computerName() const
{
    return value(m_main, Adapter, "Alias"_L1).toString();
}

bool NgBluetooth::visible() const
{
    return m_visible;
}

double NgBluetooth::visibleUntil() const
{
    return m_visibleUntil;
}

Devices *NgBluetooth::known()
{
    return &m_known;
}

Devices *NgBluetooth::nearby()
{
    return &m_nearby;
}

int NgBluetooth::connectedCount() const
{
    return m_connected;
}

QVariantMap NgBluetooth::knownNow() const
{
    return m_knownNow;
}

int NgBluetooth::nameless() const
{
    return m_nameless;
}

bool NgBluetooth::showNameless() const
{
    return m_showNameless;
}

void NgBluetooth::setShowNameless(bool show)
{
    if (m_showNameless != show) {
        m_showNameless = show;
        // (asked for by hand: also while the list is held)
        const bool held = m_nearby.held();
        m_nearby.setHeld(false);
        picture();
        m_nearby.setHeld(held);
    }
}

QStringList NgBluetooth::inputsInUse() const
{
    return m_inputs;
}

bool NgBluetooth::searching() const
{
    return m_searching;
}

QString NgBluetooth::searchEnd() const
{
    return m_searchEnd;
}

QVariantMap NgBluetooth::pairing() const
{
    return m_pairing;
}

QVariantMap NgBluetooth::added() const
{
    return m_added;
}

ComputerParts *NgBluetooth::parts() const
{
    return ComputerParts::self();
}

#include "ngbluetooth.moc"
