/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// What the home's summary says and does, on scratch folders and a private bus that stands for both the session's and the
// system's: the computer's own are never asked, nor changed.
#include "attention.h"
#include "brightness.h"
#include "changes.h"
#include "checks.h"
#include "computer.h"
#include "computerparts.h"
#include "kwinlight.h"
#include "netlink.h"
#include "nightlight.h"
#include "pagevalues.h"
#include "recentchanges.h"
#include "toppages.h"

#include <KConfigGroup>
#include <KSharedConfig>

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusVirtualObject>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QScopeGuard>
#include <QTest>

using namespace Qt::StringLiterals;

// PowerDevil's brightness, KWin's night light, the history, hostnamed and UPower
class Fake : public QDBusVirtualObject
{
public:
    QStringList displays{u"display0"_s, u"display1"_s};
    int value = 3000;
    int least = 0; // (a panel that goes no lower)
    bool refuse = false;
    bool hold = false; // (the answer waits)
    QList<std::pair<QDBusMessage, int>> held;
    bool holdSecond = false; // (what the second screen says of itself waits)
    QList<QDBusMessage> heldSecond;
    int configured = 0; // (who locks the screen was told to read its settings)
    QList<int> asked;
    QList<uint> flags;
    QVariantMap light;
    QJsonArray entries;
    QString result = u"done"_s;
    QList<QVariantList> undos;
    QVariantMap host;
    // NetworkManager's Wi-Fi: it is switched when the test says so
    bool wifi = true;
    QList<QDBusMessage> wifiAsked;

    void tellWifi(bool on)
    {
        wifi = on;
        QDBusMessage signal = QDBusMessage::createSignal(u"/org/freedesktop/NetworkManager"_s, u"org.freedesktop.DBus.Properties"_s, u"PropertiesChanged"_s);
        signal.setArguments({u"org.freedesktop.NetworkManager"_s, QVariantMap{{u"WirelessEnabled"_s, on}}, QStringList()});
        QDBusConnection(u"fake"_s).send(signal);
    }

    QString introspect(const QString &) const override
    {
        return {};
    }
    void tell(int now)
    {
        value = now;
        QDBusMessage signal = QDBusMessage::createSignal(u"/org/kde/ScreenBrightness"_s, u"org.kde.ScreenBrightness"_s, u"BrightnessChanged"_s);
        signal.setArguments({u"display0"_s, now, u":1.1"_s, QString()});
        QDBusConnection(u"fake"_s).send(signal);
    }
    void release()
    {
        hold = false;
        const auto waiting = std::exchange(held, {});
        for (const auto &[message, wanted] : waiting) {
            value = std::max(least, wanted);
            QDBusConnection(u"fake"_s).send(message.createReply());
        }
    }
    bool handleMessage(const QDBusMessage &message, const QDBusConnection &connection) override
    {
        const QString of = message.arguments().value(0).toString();
        if (message.member() == "GetAll"_L1) {
            QVariantMap map;
            if (of == "org.kde.ScreenBrightness"_L1) {
                map = {{u"DisplaysDBusNames"_s, displays}};
            } else if (of == "org.kde.ScreenBrightness.Display"_L1) {
                const bool own = message.path().endsWith("display0"_L1);
                if (!own && holdSecond) {
                    heldSecond.append(message);
                    return true;
                }
                map = {{u"Label"_s, own ? u"Pannello"_s : u"Dell"_s}, {u"IsInternal"_s, own}, {u"MaxBrightness"_s, 10000}, {u"Brightness"_s, own ? value : 5000}};
            } else if (of == "org.kde.KWin.NightLight"_L1) {
                map = light;
            } else if (of == "org.freedesktop.hostname1"_L1) {
                map = host;
            }
            return connection.send(message.createReply(map));
        }
        if (message.member() == "GetManagedObjects"_L1) {
            const QDBusObjectPath path(u"/org/freedesktop/NetworkManager"_s);
            return connection.send(message.createReply(QVariant::fromValue(NetLink::Objects{{path, {{u"org.freedesktop.NetworkManager"_s, {{u"WirelessEnabled"_s, wifi}}}}}})));
        }
        if (message.member() == "Set"_L1) {
            wifiAsked.append(message);
            return true;
        }
        if (message.member() == "SetBrightness"_L1) {
            const int wanted = message.arguments().at(0).toInt();
            asked.append(wanted);
            flags.append(message.arguments().at(1).toUInt());
            if (refuse) {
                return connection.send(message.createErrorReply(QDBusError::Failed, u"no"_s));
            }
            if (hold) {
                held.append({message, wanted});
                return true;
            }
            value = std::max(least, wanted);
            return connection.send(message.createReply());
        }
        if (message.member() == "configure"_L1) {
            ++configured;
            return connection.send(message.createReply());
        }
        if (message.member() == "Entries"_L1) {
            return connection.send(message.createReply(QString::fromUtf8(QJsonDocument(entries).toJson())));
        }
        if (message.member() == "Undo"_L1) {
            undos.append(message.arguments());
            return connection.send(message.createReply(QString::fromUtf8(QJsonDocument(QJsonObject{{u"result"_s, result}}).toJson())));
        }
        return connection.send(message.createErrorReply(QDBusError::UnknownMethod, u"no"_s));
    }
};

// UPower with one battery, and KWin with a keyboard and what is plugged in
class Hardware : public QDBusVirtualObject
{
public:
    QVariantMap battery{{u"Type"_s, 2U}, {u"PowerSupply"_s, true}, {u"IsPresent"_s, true}};
    int enumerated = 0;
    QStringList inputs{u"event1"_s};
    QStringList mute; // (those that do not answer in time)

    QString introspect(const QString &) const override
    {
        return {};
    }
    bool handleMessage(const QDBusMessage &message, const QDBusConnection &connection) override
    {
        const QString thing = message.path().section(u'/', -1);
        if (message.member() == "EnumerateDevices"_L1) {
            ++enumerated;
            return connection.send(message.createReply(QVariant::fromValue(QList<QDBusObjectPath>{QDBusObjectPath(u"/org/freedesktop/UPower/devices/bay"_s)})));
        }
        if (message.member() == "Get"_L1) {
            return connection.send(inputs.isEmpty() ? message.createErrorReply(QDBusError::UnknownObject, u"no"_s) : message.createReply(QVariant::fromValue(QDBusVariant(inputs))));
        }
        if (message.member() == "GetAll"_L1) {
            if (mute.contains(thing)) {
                return connection.send(message.createErrorReply(QDBusError::NoReply, u"later"_s));
            }
            return connection.send(message.createReply(thing == "bay"_L1 ? battery : QVariantMap{{u"touchpad"_s, false}, {u"touch"_s, false}}));
        }
        return connection.send(message.createErrorReply(QDBusError::UnknownMethod, u"no"_s));
    }
};

class SummaryTest : public QObject
{
    Q_OBJECT

    QTemporaryDir m_dir;
    QProcess m_bus;
    Fake m_fake;

    QString in(const QString &path) const
    {
        return m_dir.path() + u'/' + path;
    }
    void put(const QString &path, const QByteArray &data)
    {
        QVERIFY(QDir().mkpath(QFileInfo(in(path)).path()));
        QFile file(in(path));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(data);
    }
    // (nothing can be saved: as with a full disk)
    bool readOnly(bool on) const
    {
        const QString file = in(u"config/"_s) + KSharedConfig::openConfig()->name();
        const auto open = QFile::ReadOwner | QFile::WriteOwner;
        return QFile::setPermissions(file, on ? QFile::ReadOwner : open) && QFile::setPermissions(in(u"config"_s), on ? QFile::ReadOwner | QFile::ExeOwner : open | QFile::ExeOwner);
    }
    QDBusConnection fake() const
    {
        return QDBusConnection(u"fake"_s);
    }
    static QStringList keysOf(const QVariantList &items, const QString &what)
    {
        QStringList list;
        for (const QVariant &item : items) {
            list.append(item.toMap().value(what).toString());
        }
        return list;
    }
    static QVariantMap entry(qlonglong id, const QString &title, const QString &state, qlonglong undoOf = 0, bool undoable = true)
    {
        return {{u"id"_s, id}, {u"time"_s, QDateTime()}, {u"undoOf"_s, undoOf}, {u"state"_s, state}, {u"undoable"_s, undoable},
                {u"changes"_s, QVariantList{QVariantMap{{u"title"_s, title}, {u"rank"_s, 1}}}}};
    }
    static QJsonObject json(qlonglong id, const QString &key, const QString &state, qlonglong undoOf = 0)
    {
        return {{u"id"_s, id}, {u"time"_s, 1000 * id}, {u"undoOf"_s, undoOf}, {u"state"_s, state}, {u"undoable"_s, true},
                {u"changes"_s, QJsonArray{QJsonObject{{u"file"_s, u"kwinrc"_s}, {u"group"_s, u"Windows"_s}, {u"key"_s, key}, {u"before"_s, QJsonArray{u"a"_s}}, {u"after"_s, QJsonArray{u"b"_s}}}}}};
    }

private Q_SLOTS:
    void initTestCase()
    {
        put(u"bus.conf"_s,
            "<!DOCTYPE busconfig PUBLIC \"-//freedesktop//DTD D-Bus Bus Configuration 1.0//EN\" \"http://www.freedesktop.org/standards/dbus/1.0/busconfig.dtd\">\n"
            "<busconfig><type>session</type><listen>unix:dir=" + m_dir.path().toUtf8() + "</listen><auth>EXTERNAL</auth><policy context=\"default\">"
            "<allow send_destination=\"*\" eavesdrop=\"true\"/><allow eavesdrop=\"true\"/><allow own=\"*\"/></policy></busconfig>\n");
        m_bus.start(u"dbus-daemon"_s, {u"--config-file="_s + in(u"bus.conf"_s), u"--print-address"_s, u"--nofork"_s});
        QVERIFY(m_bus.waitForReadyRead(5000));
        const QByteArray address = m_bus.readLine().trimmed();
        qputenv("DBUS_SESSION_BUS_ADDRESS", address);
        qputenv("DBUS_SYSTEM_BUS_ADDRESS", address);
        qputenv("XDG_CONFIG_HOME", QFile::encodeName(in(u"config"_s)));
        qputenv("XDG_CONFIG_DIRS", QFile::encodeName(in(u"system"_s)));
        qputenv("XDG_DATA_HOME", QFile::encodeName(in(u"data"_s)));
        QVERIFY(QDir().mkpath(in(u"config"_s)));
        QDBusConnection connection = QDBusConnection::connectToBus(QString::fromLatin1(address), u"fake"_s);
        QVERIFY(connection.registerVirtualObject(u"/"_s, &m_fake, QDBusConnection::SubPath));
        QVERIFY(connection.registerService(u"org.kde.ScreenBrightness"_s));
    }
    void cleanupTestCase()
    {
        QDBusConnection::disconnectFromBus(u"fake"_s);
        m_bus.terminate();
        QVERIFY(m_bus.waitForFinished(5000));
    }

    // --- which computer

    void computer()
    {
        QCOMPARE(Computer::kindOf(u"laptop"_s, false, false), u"laptop"_s);
        QCOMPARE(Computer::kindOf(u"convertible"_s, true, true), u"laptop"_s);
        QCOMPARE(Computer::kindOf(u"desktop"_s, false, false), u"desktop"_s);
        QCOMPARE(Computer::kindOf(QString(), true, true), u"laptop"_s); // (hostnamed does not say)
        QCOMPARE(Computer::kindOf(QString(), false, true), u"desktop"_s);
        QCOMPARE(Computer::firstOf(u"Anna Maria Rossi"_s), u"Anna"_s);
        QCOMPARE(Computer::firstOf(u"  Dott. Anna  Rossi "_s), u"Anna"_s);
        QCOMPARE(Computer::firstOf(QString()), QString());
        QCOMPARE(Computer::firstOf(u"Dott."_s), QString());
    }

    void computerAsked()
    {
        m_fake.host = {{u"Chassis"_s, u"laptop"_s}, {u"PrettyHostname"_s, u" Il  portatile "_s}};
        QVERIFY(fake().registerService(u"org.freedesktop.hostname1"_s));
        Computer computer;
        QVERIFY(!computer.ready());
        QTRY_VERIFY_WITH_TIMEOUT(computer.ready(), 6000);
        QCOMPARE(computer.kind(), u"laptop"_s);
        QCOMPARE(computer.prettyName(), u"Il portatile"_s);
        QVERIFY(computer.battery().isEmpty());
        fake().unregisterService(u"org.freedesktop.hostname1"_s);
    }

    // --- the network

    void network()
    {
        const QString nm = u"org.freedesktop.NetworkManager"_s;
        const auto path = [](const char *end) {
            return QDBusObjectPath(u"/org/freedesktop/NetworkManager"_s + QLatin1StringView(end));
        };
        const auto one = [&path](const char *end) {
            return QVariant::fromValue(QList<QDBusObjectPath>{path(end)});
        };
        QVERIFY(NetLink::pictureOf({}) == NetLink::Picture());
        NetLink::Objects objects;
        objects[path("")][nm] = {{u"WirelessEnabled"_s, true}, {u"WirelessHardwareEnabled"_s, true}, {u"Connectivity"_s, 4u}, {u"PrimaryConnection"_s, QVariant::fromValue(path("/ActiveConnection/2"))}};
        // (no card yet)
        QVERIFY(!NetLink::pictureOf(objects).card);
        objects[path("/Devices/1")] = {{nm + u".Device"_s, {{u"DeviceType"_s, 2u}, {u"Managed"_s, true}}}, {nm + u".Device.Wireless"_s, {{u"Mode"_s, 2u}, {u"ActiveAccessPoint"_s, QVariant::fromValue(path("/AccessPoint/7"))}}}};
        objects[path("/Devices/2")][nm + u".Device"_s] = {{u"DeviceType"_s, 1u}, {u"Managed"_s, true}};
        objects[path("/Devices/3")][nm + u".Device"_s] = {{u"DeviceType"_s, 13u}, {u"Managed"_s, true}}; // (a bridge)
        objects[path("/AccessPoint/7")][nm + u".AccessPoint"_s] = {{u"Ssid"_s, QByteArray("Casa")}, {u"Strength"_s, 60}};
        const QString active = nm + u".Connection.Active"_s;
        objects[path("/ActiveConnection/1")][active] = {{u"Id"_s, u"Casa 1"_s}, {u"State"_s, 2u}, {u"Devices"_s, one("/Devices/1")}};
        objects[path("/ActiveConnection/2")][active] = {{u"Id"_s, u"Cavo"_s}, {u"State"_s, 2u}, {u"Devices"_s, one("/Devices/2")}};
        objects[path("/ActiveConnection/3")][active] = {{u"Id"_s, u"docker0"_s}, {u"State"_s, 2u}, {u"Devices"_s, one("/Devices/3")}};
        auto picture = NetLink::pictureOf(objects);
        QVERIFY(picture.card && picture.on && !picture.blocked);
        QCOMPARE(picture.internet, u"full"_s);
        QCOMPARE(picture.links.size(), 2);
        QCOMPARE(picture.links[0].toMap()[u"kind"_s], u"cable"_s); // (the main one)
        QCOMPARE(picture.links[1].toMap()[u"name"_s], u"Casa"_s); // (as the network says it)
        QCOMPARE(picture.links[1].toMap()[u"bars"_s], 3);
        // the same card making a hotspot is connected to nothing
        objects[path("/Devices/1")][nm + u".Device.Wireless"_s][u"Mode"_s] = 3u;
        picture = NetLink::pictureOf(objects);
        QCOMPARE(picture.links.size(), 1);
        QCOMPARE(picture.hotspot, u"Casa 1"_s);
        // the computer's own mobile card is no phone
        objects[path("/Devices/2")][nm + u".Device"_s][u"DeviceType"_s] = 8u;
        QCOMPARE(NetLink::pictureOf(objects).links[0].toMap()[u"kind"_s], u"mobile"_s);
        objects[path("/Devices/2")][nm + u".Device"_s][u"DeviceType"_s] = 5u;
        QCOMPARE(NetLink::pictureOf(objects).links[0].toMap()[u"kind"_s], u"phone"_s);
    }

    void networkSwitched()
    {
        qDBusRegisterMetaType<QMap<QString, QVariantMap>>();
        qDBusRegisterMetaType<NetLink::Objects>();
        QVERIFY(fake().registerService(u"org.freedesktop.NetworkManager"_s));
        NetLink net;
        QTRY_VERIFY(net.running() && net.on());

        // a password is being typed: nothing has failed, however long it takes
        net.turn(false);
        QTRY_COMPARE(m_fake.wifiAsked.size(), 1);
        QTest::qWait(5600);
        QVERIFY(net.changing() && !net.failed() && !net.on());
        // accepted, and nothing comes of it
        fake().send(m_fake.wifiAsked.takeFirst().createReply());
        QTRY_VERIFY_WITH_TIMEOUT(net.failed(), 7000);
        QVERIFY(net.on() && !net.changing());
        // it was only late
        m_fake.tellWifi(false);
        QTRY_VERIFY(!net.on());
        QVERIFY(!net.failed());

        // refused, and then turned on elsewhere
        net.turn(true);
        QTRY_COMPARE(m_fake.wifiAsked.size(), 1);
        fake().send(m_fake.wifiAsked.takeFirst().createErrorReply(QDBusError::AccessDenied, u"no"_s));
        QTRY_VERIFY(net.failed());
        QVERIFY(!net.on());
        m_fake.tellWifi(true);
        QTRY_VERIFY(net.on() && !net.failed());

        // another choice while a password is being typed: it waits for the answer, or the first could be done last
        net.turn(false);
        QTRY_COMPARE(m_fake.wifiAsked.size(), 1);
        net.turn(true);
        m_fake.tellWifi(true); // (as it was: that is no answer)
        QTest::qWait(600);
        QCOMPARE(m_fake.wifiAsked.size(), 1);
        QVERIFY(net.on() && net.changing());
        m_fake.wifi = false;
        fake().send(m_fake.wifiAsked.takeFirst().createReply());
        QTRY_COMPARE(m_fake.wifiAsked.size(), 1);
        QCOMPARE(m_fake.wifiAsked.constFirst().arguments().at(2).value<QDBusVariant>().variant(), QVariant(true));
        // and that one is refused
        fake().send(m_fake.wifiAsked.takeFirst().createErrorReply(QDBusError::AccessDenied, u"no"_s));
        QTRY_VERIFY(net.failed());
        QTRY_VERIFY(!net.on());
        QTest::qWait(600);
        QVERIFY(net.failed() && !net.changing());

        // the first is refused, and it is as wanted already: nothing more to ask
        m_fake.tellWifi(true);
        QTRY_VERIFY(net.on() && !net.failed());
        net.turn(false);
        QTRY_COMPARE(m_fake.wifiAsked.size(), 1);
        net.turn(true);
        fake().send(m_fake.wifiAsked.takeFirst().createErrorReply(QDBusError::AccessDenied, u"no"_s));
        QTRY_VERIFY(!net.changing());
        QVERIFY(net.on() && !net.failed());
        QVERIFY(m_fake.wifiAsked.isEmpty());
        fake().unregisterService(u"org.freedesktop.NetworkManager"_s);
    }

    // --- the brightness

    void brightnessChoice()
    {
        const Brightness::Screen own{.id = u"a"_s, .label = {}, .internal = true, .now = 1, .most = 10};
        const Brightness::Screen other{.id = u"b"_s, .label = {}, .internal = false, .now = 1, .most = 10};
        const Brightness::Screen broken{.id = u"c"_s, .label = {}, .internal = true, .now = -1, .most = 0};
        QCOMPARE(Brightness::choose({}, {}), -1);
        QCOMPARE(Brightness::choose({broken}, {}), -1);
        QCOMPARE(Brightness::choose({other, own}, {}), 1);
        QCOMPARE(Brightness::choose({broken, other}, {}), 1);
        QCOMPARE(Brightness::choose({own, other}, u"b"_s), 1);
        QCOMPARE(Brightness::choose({own, other}, u"gone"_s), 0);
        QCOMPARE(own.percent(), 10);
        QCOMPARE(own.valueOf(250), 10);
        QCOMPARE(broken.percent(), 0);
    }

    // PowerDevil's words for machines are never what a slider is called
    void brightnessNames()
    {
        const Brightness::Screen upper{.id = u"a"_s, .label = u"Invalid Vendor Codename - RTK DR1602"_s, .internal = false, .now = 1, .most = 10};
        const Brightness::Screen lower{.id = u"b"_s, .label = u"Philips Consumer Electronics Company PHL 245E1"_s, .internal = false, .now = 1, .most = 10};
        const QList<NgScreenNames::Screen> seen{{.plug = u"DP-2"_s, .vendor = u"Philips Consumer Electronics Company"_s, .model = u"PHL 245E1"_s, .millimetres = {527, 296}},
                                                {.plug = u"DP-4"_s, .vendor = u"Invalid Vendor Codename - RTK"_s, .model = u"DR1602"_s, .millimetres = {344, 215}}};
        QCOMPARE(Brightness::namesOf({upper, lower}, seen, true), (QStringList{u"Schermo da 16 pollici"_s, u"Philips 24 pollici"_s}));
        QCOMPARE(Brightness::namesOf({upper, lower}, seen, false), (QStringList{u"16-inch screen"_s, u"Philips 24-inch"_s}));
        // (not seen: what the label says, cleaned)
        for (const QString &name : Brightness::namesOf({upper, lower}, {}, true)) {
            QVERIFY2(!name.isEmpty() && !name.contains(u"Invalid"_s) && !name.contains(u"Company"_s), qPrintable(name));
        }
        // (the twin whose brightness cannot be set still tells them apart)
        auto twins = seen;
        twins.append(seen.first());
        twins.last().plug = u"DP-3"_s;
        twins.last().model = u"PHL 246E1"_s;
        QCOMPARE(Brightness::namesOf({lower}, twins, true), QStringList{u"Philips 24 pollici (PHL 245E1)"_s});
        const Brightness::Screen own{.id = u"c"_s, .label = u"BOE 0x0A1B"_s, .internal = true, .now = 1, .most = 10};
        QCOMPARE(Brightness::namesOf({own, lower}, seen, true).first(), u"Schermo integrato"_s);
    }

    // two screens, two sliders: each moves its own
    void brightnessOfEach()
    {
        m_fake.value = 3000;
        m_fake.asked.clear();
        Brightness brightness;
        QSignalSpy ids(&brightness, &Brightness::idsChanged);
        QTRY_COMPARE(brightness.ids(), (QStringList{u"display0"_s, u"display1"_s}));
        QCOMPARE(brightness.current(), u"display0"_s);
        const qsizetype told = ids.size();
        brightness.setOf(u"display1"_s, 80);
        QCOMPARE(brightness.screens().at(1).toMap().value(u"percent"_s).toInt(), 80);
        QCOMPARE(brightness.percent(), 30);
        QTRY_COMPARE(m_fake.asked, QList<int>{8000});
        brightness.setOf(u"gone"_s, 10); // (nobody to tell)
        QTest::qWait(150);
        QCOMPARE(m_fake.asked.size(), 1);
        QCOMPARE(ids.size(), told); // (the sliders stay: no new list under the hand)
        m_fake.asked.clear();
        m_fake.flags.clear();
        m_fake.value = 3000;
    }

    // a screen that did not answer once, and does when it is read again: it has a slider again
    void brightnessSpeaksAgain()
    {
        m_fake.displays = {u"display0"_s, u"display1"_s};
        Brightness brightness;
        QTRY_COMPARE(brightness.ids().size(), 2);
        m_fake.holdSecond = true;
        brightness.setOf(u"display1"_s, 80);
        QTRY_COMPARE(m_fake.heldSecond.size(), 1);
        brightness.refresh();
        QTRY_COMPARE(m_fake.heldSecond.size(), 2);
        fake().send(m_fake.heldSecond.takeLast().createErrorReply(QDBusError::NoReply, u"later"_s));
        QTRY_COMPARE(brightness.ids(), QStringList{u"display0"_s});
        QSignalSpy ids(&brightness, &Brightness::idsChanged);
        m_fake.holdSecond = false;
        fake().send(m_fake.heldSecond.takeFirst().createReply(QVariantMap{{u"Label"_s, u"Dell"_s}, {u"MaxBrightness"_s, 10000}, {u"Brightness"_s, 8000}}));
        QTRY_COMPARE(brightness.ids().size(), 2);
        QCOMPARE(ids.size(), 1);
        m_fake.asked.clear();
        m_fake.flags.clear();
    }

    void brightnessFollowsAndSets()
    {
        m_fake.value = 3000;
        Brightness brightness;
        QVERIFY(!brightness.available());
        QTRY_VERIFY(brightness.available());
        QCOMPARE(brightness.percent(), 30);
        QCOMPARE(brightness.label(), u"Pannello"_s);
        QVERIFY(brightness.internal());
        QCOMPARE(brightness.screens().size(), 2);

        // the keys of the computer
        m_fake.tell(4200);
        QTRY_COMPARE(brightness.percent(), 42);

        // a hand on the slider: one question at a time, the last one wins, and no notice on the screen
        m_fake.hold = true;
        brightness.set(50);
        QCOMPARE(brightness.percent(), 50);
        QTRY_COMPARE(m_fake.asked.size(), 1);
        brightness.set(55);
        brightness.set(60);
        brightness.set(70);
        QCOMPARE(brightness.percent(), 70);
        m_fake.release();
        QTRY_COMPARE(m_fake.value, 7000);
        QCOMPARE(m_fake.asked, (QList<int>{5000, 7000}));
        QCOMPARE(m_fake.flags, (QList<uint>{1, 1}));
        QTest::qWait(150);
        QCOMPARE(brightness.percent(), 70);
        QVERIFY(!brightness.failed());

        // what is shown is what is there: a panel that goes no lower, one that refuses
        m_fake.least = 3500;
        brightness.set(5);
        QTRY_COMPARE(brightness.percent(), 35);
        QVERIFY(brightness.failed());
        m_fake.least = 0;
        m_fake.refuse = true;
        brightness.set(80);
        QTRY_VERIFY(brightness.failed() && brightness.percent() == 35);
        m_fake.refuse = false;
        // the keys move it: the refusal is over
        m_fake.tell(9000);
        QTRY_COMPARE(brightness.percent(), 90);
        QVERIFY(!brightness.failed());

        // refused, but another one had been asked for meanwhile: that one is done
        m_fake.hold = true;
        m_fake.asked.clear();
        brightness.set(50);
        QTRY_COMPARE(m_fake.held.size(), 1);
        brightness.set(75);
        m_fake.hold = false;
        fake().send(m_fake.held.takeFirst().first.createErrorReply(QDBusError::Failed, u"no"_s));
        QTRY_COMPARE(m_fake.asked, (QList<int>{5000, 7500}));
        QTest::qWait(150);
        QCOMPARE(brightness.percent(), 75);
        QVERIFY(!brightness.failed());

        // the keys of the computer while the other screen is still being asked: what this one had answered is old
        m_fake.holdSecond = true;
        brightness.refresh();
        QTRY_COMPARE(m_fake.heldSecond.size(), 1);
        QTest::qWait(100);
        m_fake.tell(2000);
        QTRY_COMPARE(brightness.percent(), 20);
        m_fake.holdSecond = false;
        fake().send(m_fake.heldSecond.takeFirst().createReply(QVariantMap{{u"Label"_s, u"Altro"_s}, {u"MaxBrightness"_s, 10000}, {u"Brightness"_s, 5000}}));
        QTRY_COMPARE(brightness.screens().at(1).toMap().value(u"label"_s).toString(), u"Altro"_s);
        QCOMPARE(brightness.percent(), 20);

        // the screen goes and comes back while the answer is on its way: nothing is asked of it that nobody wants
        m_fake.asked.clear();
        m_fake.hold = true;
        brightness.set(60);
        QTRY_COMPARE(m_fake.asked.size(), 1);
        m_fake.displays = {u"display1"_s};
        brightness.refresh();
        QTRY_COMPARE(brightness.current(), u"display1"_s);
        m_fake.displays = {u"display0"_s, u"display1"_s};
        brightness.refresh();
        QTRY_COMPARE(brightness.current(), u"display0"_s);
        m_fake.release();
        QTest::qWait(200);
        QCOMPARE(m_fake.asked, QList<int>{6000});

        brightness.setCurrent(u"display1"_s);
        QCOMPARE(brightness.percent(), 50);
        QCOMPARE(brightness.label(), u"Dell"_s);
        m_fake.displays = {};
        brightness.refresh();
        QTRY_VERIFY(!brightness.available());
        brightness.set(10); // (nobody to tell)
        m_fake.displays = {u"display0"_s};
    }

    // --- the night light

    void doing()
    {
        const QDateTime now = QDateTime::fromSecsSinceEpoch(1'800'000'000);
        const auto doing = [&](QVariantMap values) {
            QVariantMap all{{u"enabled"_s, true}, {u"mode"_s, 1u}, {u"daylight"_s, true}, {u"scheduledTransitionDateTime"_s, qulonglong(1'800'003'600)}};
            all.insert(values);
            return KWinLight::doingOf(all, now);
        };
        QCOMPARE(doing({{u"enabled"_s, false}}).what, u"off"_s);
        QCOMPARE(doing({{u"inhibited"_s, true}}).what, u"paused"_s);
        QCOMPARE(doing({{u"mode"_s, 0u}}).what, u"always"_s);
        QVERIFY(!doing({{u"mode"_s, 0u}}).until.isValid());
        QCOMPARE(doing({}).what, u"day"_s);
        QCOMPARE(doing({}).until, now.addSecs(3600));
        QCOMPARE(doing({{u"daylight"_s, false}}).what, u"night"_s);
        const auto warming = doing({{u"daylight"_s, false}, {u"previousTransitionDateTime"_s, qulonglong(1'799'999'400)}, {u"previousTransitionDuration"_s, 1'800'000u}});
        QCOMPARE(warming.what, u"warming"_s);
        QCOMPARE(warming.until, now.addSecs(1200));
    }

    void nightLight()
    {
        NightLight nobody;
        QTRY_COMPARE(nobody.state(), u"none"_s);
        QVERIFY(!nobody.on());

        m_fake.light = {{u"available"_s, true}, {u"enabled"_s, false}, {u"mode"_s, 1u}, {u"daylight"_s, false}};
        QVERIFY(fake().registerService(u"org.kde.KWin.NightLight"_s));
        QTRY_COMPARE(nobody.state(), u"here"_s);
        nobody.turn(true);
        QVERIFY(nobody.on());
        QVERIFY(nobody.changing());
        QVERIFY(!nobody.warm()); // (it is not so yet)
        QCOMPARE(KConfig(u"kwinrc"_s).group(u"NightColor"_s).readEntry("Active", false), true);
        QDBusMessage signal = QDBusMessage::createSignal(u"/org/kde/KWin/NightLight"_s, u"org.freedesktop.DBus.Properties"_s, u"PropertiesChanged"_s);
        signal.setArguments({u"org.kde.KWin.NightLight"_s, QVariantMap{{u"enabled"_s, true}}, QStringList()});
        fake().send(signal);
        QTRY_VERIFY(!nobody.changing());
        QVERIFY(nobody.on() && !nobody.warm());
        QCOMPARE(nobody.error(), QString());
        // warm by what is on the screen, told once and not at each step: in the morning it stays so for a while
        QSignalSpy told(&nobody, &NightLight::changed);
        const auto warmth = [&](uint kelvin, const QVariantMap &others = {}) {
            QVariantMap values{{u"currentTemperature"_s, kelvin}};
            values.insert(others);
            signal.setArguments({u"org.kde.KWin.NightLight"_s, values, QStringList()});
            fake().send(signal);
        };
        warmth(6000);
        QTRY_VERIFY(nobody.warm());
        QCOMPARE(told.size(), 1);
        warmth(5000);
        QTest::qWait(100);
        QCOMPARE(told.size(), 1);
        const qint64 seconds = QDateTime::currentSecsSinceEpoch();
        warmth(5500, {{u"daylight"_s, true}, {u"previousTransitionDateTime"_s, qulonglong(seconds - 60)}, {u"previousTransitionDuration"_s, 1'800'000u}});
        QTRY_COMPARE(nobody.doing(), u"cooling"_s);
        QVERIFY(nobody.warm());
        warmth(6500);
        QTRY_VERIFY(!nobody.warm());

        // written, but KWin does not follow
        nobody.turn(false);
        QTRY_COMPARE_WITH_TIMEOUT(nobody.error(), u"unheard"_s, 5000);
        QVERIFY(nobody.on());
        // it was only late
        signal.setArguments({u"org.kde.KWin.NightLight"_s, QVariantMap{{u"enabled"_s, false}}, QStringList()});
        fake().send(signal);
        QTRY_VERIFY(!nobody.on());
        QCOMPARE(nobody.error(), QString());
        fake().unregisterService(u"org.kde.KWin.NightLight"_s);
    }

    // --- what there is to put right

    void attention()
    {
        const QVariantMap bad{{u"ok"_s, false}};
        const QVariantMap good{{u"ok"_s, true}};
        const Attention::Can all{{u"kcm_nglock"_s, u"kcm_firewall"_s, u"kcm_ngpower"_s, u"kcm_ngcontrol"_s, u"kcm_updates"_s}, true, true};
        QVariantMap facts{{u"nightLight"_s, bad}, {u"disk"_s, bad}, {u"firewall"_s, bad}, {u"search"_s, bad}, {u"battery"_s, good}, {u"updates"_s, bad}, {u"bluetooth"_s, bad}, {u"lock"_s, QVariantMap{{u"ok"_s, false}, {u"on"_s, false}}}};
        QVariantList items = Attention::itemsOf(facts, all);
        QCOMPARE(keysOf(items, u"key"_s), (QStringList{u"disk"_s, u"lock"_s, u"updates"_s, u"firewall"_s, u"nightLight"_s, u"search"_s, u"bluetooth"_s}));
        // (the page of the search is not there: nothing is offered)
        QCOMPARE(keysOf(items, u"action"_s), (QStringList{u"space"_s, u"fix"_s, u"updates"_s, u"open"_s, u"fix"_s, QString(), u"bluetooth"_s}));
        QCOMPARE(items.at(5).toMap().value(u"page"_s).toString(), QString());

        // it locks, but asks for nothing; or who manages the computer keeps it off: on its page
        facts = {{u"lock"_s, QVariantMap{{u"ok"_s, false}, {u"on"_s, true}}}, {u"disk"_s, bad}, {u"updates"_s, bad}};
        items = Attention::itemsOf(facts, {all.pages, false, false});
        QCOMPARE(keysOf(items, u"action"_s), (QStringList{u"open"_s, u"open"_s, u"open"_s}));
        QCOMPARE(keysOf(items, u"page"_s), (QStringList{u"kcm_ngcontrol"_s, u"kcm_nglock"_s, u"kcm_updates"_s}));
        items = Attention::itemsOf({{u"lock"_s, QVariantMap{{u"ok"_s, false}, {u"on"_s, false}, {u"locked"_s, true}}}}, all);
        QCOMPARE(keysOf(items, u"action"_s), QStringList{u"open"_s});
        QVERIFY(Attention::itemsOf({{u"battery"_s, good}}, all).isEmpty());
    }

    void ignored()
    {
        const auto clear = qScopeGuard([] {
            for (const QString &key : NgChecks::ignored()) {
                NgChecks::setIgnored(key, false);
            }
        });
        QVERIFY(NgChecks::ignored().isEmpty());
        for (const char *key : {"disk", "updates", "firewall", "battery", "bluetooth", "nightLight"}) {
            QVERIFY(NgChecks::setIgnored(QString::fromLatin1(key), true));
        }
        QVERIFY(NgChecks::setIgnored(u"disk"_s, true)); // (once)
        const QVariantMap bad{{u"ok"_s, false}};
        const QVariantMap good{{u"ok"_s, true}};
        // the disk has room again and the updates are installed: next time it is told. Bluetooth and the night light come and
        // go, and the firewall could not be read
        QCOMPARE(NgChecks::stillIgnored({{u"disk"_s, good}, {u"battery"_s, bad}, {u"nightLight"_s, good}}), (QStringList{u"firewall"_s, u"battery"_s, u"bluetooth"_s, u"nightLight"_s}));
        QCOMPARE(NgChecks::ignored().size(), 4);
        QCOMPARE(KConfig(KSharedConfig::openConfig()->name(), KConfig::SimpleConfig).group(u"Checkup"_s).readEntry("Ignored", QStringList()).size(), 4);
        QVERIFY(NgChecks::setIgnored(u"bluetooth"_s, false));
        QVERIFY(NgChecks::setIgnored(u"nightLight"_s, false));

        // in the home
        Attention attention({});
        attention.check();
        QTRY_VERIFY_WITH_TIMEOUT(attention.ready(), 6000);
        const int total = attention.total();
        const int good0 = attention.good();
        const int before = int(attention.ignored().size());
        attention.ignore(u"bluetooth"_s); // (it is not there)
        QCOMPARE(attention.justIgnored(), QString());
        attention.tellBluetooth(true, false);
        QCOMPARE(attention.total(), total + 1);
        attention.ignore(u"bluetooth"_s);
        QCOMPARE(attention.justIgnored(), u"bluetooth"_s);
        QCOMPARE(attention.total(), total);
        QCOMPARE(attention.good(), good0);
        QCOMPARE(int(attention.ignored().size()), before + 1);
        QVERIFY(attention.ignored().contains(u"bluetooth"_s));
        QVERIFY(!keysOf(attention.items(), u"key"_s).contains(u"bluetooth"_s));
        // on again: it is one of those in order
        attention.tellBluetooth(true, true);
        QCOMPARE(attention.good(), good0 + 1);
        QCOMPARE(int(attention.ignored().size()), before);
        attention.tellBluetooth(true, false);
        QCOMPARE(int(attention.ignored().size()), before + 1);
        attention.takeBack();
        QCOMPARE(attention.justIgnored(), QString());
        QCOMPARE(attention.total(), total + 1);
        QVERIFY(keysOf(attention.items(), u"key"_s).contains(u"bluetooth"_s));
        QVERIFY(!NgChecks::ignored().contains(u"bluetooth"_s));
        // only what was just ignored can be taken back here
        attention.ignore(u"bluetooth"_s);
        attention.dismiss();
        attention.takeBack();
        QVERIFY(NgChecks::ignored().contains(u"bluetooth"_s));
        // changed in the page "Check-up"
        QVERIFY(NgChecks::setIgnored(u"bluetooth"_s, false));
        attention.check();
        QTRY_COMPARE_WITH_TIMEOUT(attention.total(), total + 1, 6000);

        // "Undo" that cannot be written is told, and can be tried again
        attention.ignore(u"bluetooth"_s);
        QVERIFY(readOnly(true));
        attention.takeBack();
        const bool still = attention.stillIgnored();
        const QString just = attention.justIgnored();
        QVERIFY(readOnly(false));
        QVERIFY(still);
        QCOMPARE(just, u"bluetooth"_s);
        attention.takeBack();
        QVERIFY(!attention.stillIgnored());
        QCOMPARE(attention.justIgnored(), QString());
        QVERIFY(!NgChecks::ignored().contains(u"bluetooth"_s));
    }

    void solvedButNotWritten()
    {
        const auto clear = qScopeGuard([this] {
            readOnly(false);
            for (const QString &key : NgChecks::ignored()) {
                NgChecks::setIgnored(key, false);
            }
        });
        const auto written = [] {
            return KConfig(KSharedConfig::openConfig()->name(), KConfig::SimpleConfig).group(u"Checkup"_s).readEntry("Ignored", QStringList());
        };
        for (const QString &key : NgChecks::ignored()) {
            QVERIFY(NgChecks::setIgnored(key, false));
        }
        QVERIFY(NgChecks::setIgnored(u"search"_s, true));
        QVERIFY(NgChecks::setIgnored(u"battery"_s, true));
        const QVariantMap bad{{u"ok"_s, false}};
        const QVariantMap good{{u"ok"_s, true}};
        QVERIFY(readOnly(true));
        QCOMPARE(NgChecks::stillIgnored({{u"search"_s, good}, {u"battery"_s, bad}}), QStringList{u"battery"_s});
        QCOMPARE(written().size(), 2);
        // off again before it could be written: it is told
        QCOMPARE(NgChecks::stillIgnored({{u"search"_s, bad}, {u"battery"_s, bad}}), QStringList{u"battery"_s});
        QCOMPARE(NgChecks::ignored(), QStringList{u"battery"_s});
        QVERIFY(readOnly(false));
        QCOMPARE(NgChecks::stillIgnored({{u"search"_s, bad}, {u"battery"_s, bad}}), QStringList{u"battery"_s});
        QCOMPARE(written(), QStringList{u"battery"_s});
        // and it can be ignored anew
        QVERIFY(NgChecks::setIgnored(u"search"_s, true));
        QCOMPARE(NgChecks::stillIgnored({{u"search"_s, bad}, {u"battery"_s, bad}}), (QStringList{u"battery"_s, u"search"_s}));
    }

    void lockPutRight()
    {
        if (QStandardPaths::findExecutable(u"kwin_wayland"_s).isEmpty()) {
            QSKIP("the lock of the screen is read only with Plasma");
        }
        put(u"config/kscreenlockerrc"_s, "[Daemon]\nAutolock=false\nTimeout=0\n");
        Attention attention({});
        attention.check();
        QTRY_VERIFY_WITH_TIMEOUT(attention.ready(), 6000);
        const int total = attention.total();
        const int good = attention.good();
        QVERIFY(keysOf(attention.items(), u"key"_s).contains(u"lock"_s));
        attention.tellBluetooth(true, false);
        QCOMPARE(attention.total(), total + 1);
        QCOMPARE(attention.good(), good);
        QVERIFY(!attention.facts().contains(u"bluetooth"_s));
        attention.tellBluetooth(false, false);
        // written, but nobody who locks the screen has read it
        attention.act(u"lock"_s);
        QTRY_COMPARE_WITH_TIMEOUT(attention.outcome().value(u"result"_s).toString(), u"unsure"_s, 6000);
        QVERIFY(keysOf(attention.items(), u"key"_s).contains(u"lock"_s));
        QCOMPARE(attention.good(), good);
        QVERIFY(fake().registerService(u"org.kde.screensaver"_s));
        const auto gone = qScopeGuard([this] {
            fake().unregisterService(u"org.kde.screensaver"_s);
        });
        put(u"config/kscreenlockerrc"_s, "[Daemon]\nAutolock=false\nTimeout=0\n");
        attention.act(u"lock"_s);
        QCOMPARE(attention.acting(), u"lock"_s);
        QTRY_COMPARE_WITH_TIMEOUT(attention.outcome().value(u"result"_s).toString(), u"done"_s, 6000);
        QCOMPARE(m_fake.configured, 1);
        QCOMPARE(attention.outcome().value(u"key"_s).toString(), u"lock"_s);
        QCOMPARE(attention.acting(), QString());
        QCOMPARE(attention.good(), good + 1);
        QCOMPARE(KConfig(u"kscreenlockerrc"_s).group(u"Daemon"_s).readEntry("Timeout", 0), 5);

        // what came of it goes with it
        attention.check();
        QTRY_VERIFY_WITH_TIMEOUT(attention.outcome().isEmpty(), 6000);

        // fixed by who manages the computer
        put(u"config/kscreenlockerrc"_s, "[Daemon]\nAutolock[$i]=false\n");
        attention.dismiss();
        QVERIFY(attention.outcome().isEmpty());
        attention.check();
        QTRY_VERIFY_WITH_TIMEOUT(keysOf(attention.items(), u"key"_s).contains(u"lock"_s), 6000);
        attention.act(u"lock"_s);
        QVERIFY(attention.outcome().isEmpty()); // (there was nothing to do from here)
    }

    // --- the last changes

    void pickedChanges()
    {
        const auto ids = [](const QVariantList &items) {
            return keysOf(items, u"id"_s);
        };
        const auto actions = [](const QVariantList &items) {
            return keysOf(items, u"action"_s);
        };
        QVERIFY(RecentChanges::pick({}, 2).isEmpty());
        QVariantList items = RecentChanges::pick({entry(3, u"C"_s, u"now"_s), entry(2, u"B"_s, u"changed"_s), entry(1, u"A"_s, u"now"_s)}, 2);
        QCOMPARE(ids(items), (QStringList{u"3"_s, u"2"_s}));
        QCOMPARE(actions(items), (QStringList{u"undo"_s, u"look"_s}));

        // an undo goes with what it took back, which keeps its place: and is what is taken back to do it again
        items = RecentChanges::pick({entry(4, u"B"_s, u"now"_s, 2), entry(3, u"C"_s, u"now"_s), entry(2, u"B"_s, u"back"_s)}, 2);
        QCOMPARE(ids(items), (QStringList{u"3"_s, u"2"_s}));
        QCOMPARE(actions(items), (QStringList{u"undo"_s, u"redo"_s}));
        QCOMPARE(items.at(1).toMap().value(u"with"_s).toLongLong(), 4);
        // done again: it is as it was changed the first time
        items = RecentChanges::pick({entry(5, u"B"_s, u"now"_s, 4), entry(4, u"B"_s, u"back"_s, 2), entry(2, u"B"_s, u"now"_s)}, 2);
        QCOMPARE(ids(items), QStringList{u"2"_s});
        QCOMPARE(actions(items), QStringList{u"undo"_s});
        // and taken back once more
        items = RecentChanges::pick({entry(6, u"B"_s, u"now"_s, 2), entry(5, u"B"_s, u"back"_s, 4), entry(4, u"B"_s, u"now"_s, 2), entry(2, u"B"_s, u"back"_s)}, 2);
        QCOMPARE(items.at(0).toMap().value(u"with"_s).toLongLong(), 6);

        // put back by force, over something chosen in between: taking that back would set that again, not this
        const auto values = [](QJsonObject entry, const QString &before, const QString &after) {
            QJsonObject change = entry[u"changes"_s].toArray().at(0).toObject();
            change[u"before"_s] = QJsonArray{before};
            change[u"after"_s] = QJsonArray{after};
            entry[u"changes"_s] = QJsonArray{change};
            return entry;
        };
        const auto picked = [&values](const QString &between) {
            const QJsonArray list{values(json(3, u"FocusPolicy"_s, u"now"_s, 1), between, u"ClickToFocus"_s), values(json(1, u"FocusPolicy"_s, u"back"_s), u"ClickToFocus"_s, u"FocusFollowsMouse"_s)};
            return RecentChanges::pick(NgChanges::entries(QString::fromUtf8(QJsonDocument(list).toJson())), 2);
        };
        items = picked(u"FocusFollowsMouse"_s);
        QCOMPARE(actions(items), QStringList{u"redo"_s});
        items = picked(u"FocusUnderMouse"_s);
        QCOMPARE(ids(items), QStringList{u"1"_s});
        QCOMPARE(actions(items), QStringList{u"look"_s});
        QCOMPARE(items.at(0).toMap().value(u"with"_s).toLongLong(), 0);

        // put back by hand: there is no undo to take back
        items = RecentChanges::pick({entry(2, u"B"_s, u"back"_s)}, 2);
        QCOMPARE(actions(items), QStringList{QString()});
        // what was taken back is no longer kept: it stands alone
        items = RecentChanges::pick({entry(9, u"B"_s, u"now"_s, 2)}, 2);
        QCOMPARE(ids(items), QStringList{u"9"_s});
        // too long to be kept
        items = RecentChanges::pick({entry(1, u"A"_s, u"now"_s, 0, false)}, 2);
        QCOMPARE(actions(items), QStringList{QString()});
        // the same setting tried several times is told once
        items = RecentChanges::pick({entry(3, u"A"_s, u"now"_s), entry(2, u"A"_s, u"changed"_s), entry(1, u"B"_s, u"now"_s)}, 2);
        QCOMPARE(ids(items), (QStringList{u"3"_s, u"1"_s}));
    }

    void recentChanges()
    {
        RecentChanges changes;
        QCOMPARE(changes.state(), u"asking"_s);
        QTRY_COMPARE(changes.state(), u"off"_s);
        QVERIFY(fake().registerService(u"org.ng.settings.history"_s));
        QTRY_COMPARE(changes.state(), u"empty"_s);
        m_fake.entries = {json(7, u"FocusPolicy"_s, u"now"_s), json(6, u"Placement"_s, u"now"_s)};
        fake().send(QDBusMessage::createSignal(u"/History"_s, u"org.ng.settings.history"_s, u"Changed"_s));
        QTRY_COMPARE(changes.state(), u"ready"_s);
        QCOMPARE(changes.items().size(), 2);
        changes.takeBack(99); // (not one of them)
        QCOMPARE(changes.working(), 0);
        changes.takeBack(6);
        QCOMPARE(changes.working(), 6);
        changes.takeBack(7); // (one at a time)
        QTRY_COMPARE(changes.outcome().value(u"result"_s).toString(), u"done"_s);
        changes.takeBack(6); // (the second half of a double click)
        QTest::qWait(100);
        QCOMPARE(m_fake.undos, (QList<QVariantList>{{qlonglong(6), false}}));
        QTRY_COMPARE(changes.working(), 0);
        m_fake.result = u"changed"_s;
        changes.takeBack(7);
        QTRY_COMPARE(changes.outcome().value(u"result"_s).toString(), u"changed"_s);
        fake().unregisterService(u"org.ng.settings.history"_s);
        QTRY_COMPARE(changes.state(), u"off"_s);
        QVERIFY(changes.items().isEmpty());
    }

    // --- what this computer has

    void hardwareComesAndGoes()
    {
        const auto udev = [this](const QByteArray &event, const QByteArray &number, const QByteArray &data) {
            put(u"parts/sys/class/input/"_s + QString::fromLatin1(event) + u"/dev"_s, number);
            put(u"parts/run/udev/data/c"_s + QString::fromLatin1(number), data);
        };
        udev("event1", "13:65", "E:ID_INPUT=1\nE:ID_INPUT_KEYBOARD=1");
        QVERIFY(QDir().mkpath(in(u"parts/sys/class/power_supply"_s)));
        Hardware hardware;
        const QString name = u"hardware"_s;
        QDBusConnection connection = QDBusConnection::connectToBus(qEnvironmentVariable("DBUS_SESSION_BUS_ADDRESS"), name);
        const auto off = qScopeGuard([&] {
            QDBusConnection::disconnectFromBus(name);
        });
        QVERIFY(connection.registerVirtualObject(u"/"_s, &hardware, QDBusConnection::SubPath));
        QVERIFY(connection.registerService(u"org.freedesktop.UPower"_s) && connection.registerService(u"org.kde.KWin"_s));

        // the battery is taken out of its bay, which stays there; how full it is counts for nothing
        ComputerParts parts(in(u"parts"_s));
        QTRY_VERIFY(parts.battery());
        const auto tell = [&](const QVariantMap &changed) {
            hardware.battery.insert(changed);
            QDBusMessage signal = QDBusMessage::createSignal(u"/org/freedesktop/UPower/devices/bay"_s, u"org.freedesktop.DBus.Properties"_s, u"PropertiesChanged"_s);
            signal.setArguments({u"org.freedesktop.UPower.Device"_s, changed, QStringList()});
            connection.send(signal);
        };
        QTest::qWait(400); // (the services have just come)
        const int asked = hardware.enumerated;
        tell({{u"Percentage"_s, 50.0}});
        QTest::qWait(400);
        QCOMPARE(hardware.enumerated, asked);
        tell({{u"IsPresent"_s, false}});
        QTRY_VERIFY(!parts.battery());
        tell({{u"IsPresent"_s, true}});
        QTRY_VERIFY(parts.battery());

        // a screen to be touched is plugged in, and KWin does not say in time what it is: udev does
        QVERIFY(!parts.touchscreen());
        QTest::qWait(300);
        const auto plugged = [&](const char *what) {
            connection.send(QDBusMessage::createSignal(u"/org/kde/KWin/InputDevice"_s, u"org.kde.KWin.InputDeviceManager"_s, QString::fromLatin1(what)));
        };
        udev("event2", "13:66", "E:ID_INPUT=1\nE:ID_INPUT_TOUCHSCREEN=1");
        hardware.inputs.append(u"event2"_s);
        hardware.mute = {u"event2"_s};
        plugged("deviceAdded");
        QTRY_VERIFY(parts.touchscreen());
        QVERIFY(!parts.touchpad());
        // nor does it say what is there at all: the same
        QVERIFY(QDir(in(u"parts/sys/class/input/event2"_s)).removeRecursively());
        hardware.inputs.clear();
        plugged("deviceRemoved");
        QTRY_VERIFY(!parts.touchscreen());
    }

    // --- the pages at hand

    void topPages()
    {
        const QStringList usual{u"a"_s, u"b"_s, u"c"_s, u"d"_s, u"e"_s, u"f"_s, u"g"_s};
        QCOMPARE(TopPages::choose({}, {}, usual, usual), usual.first(6));
        QCOMPARE(TopPages::choose({u"g"_s, u"gone"_s}, {u"c"_s, u"g"_s}, usual, usual), (QStringList{u"g"_s, u"c"_s, u"a"_s, u"b"_s, u"d"_s, u"e"_s}));
        QCOMPARE(TopPages::choose({}, {}, usual, {u"b"_s}), QStringList{u"b"_s});

        // pinned: kept on the disk, those of a page that is not here now too
        KSharedConfig::openConfig()->group(u"NG"_s).writeEntry("PinnedPages", QStringList{u"gone"_s});
        QVariantList all;
        for (const QString &id : usual) {
            all.append(QVariantMap{{u"id"_s, id}, {u"name"_s, id}});
        }
        TopPages pages(all);
        pages.setFrequent({u"c"_s, u"d"_s});
        QCOMPARE(keysOf(pages.pages(), u"id"_s), (QStringList{u"c"_s, u"d"_s}));
        QCOMPARE(pages.pin(u"d"_s, true), QString());
        QCOMPARE(keysOf(pages.pages(), u"id"_s), (QStringList{u"d"_s, u"c"_s}));
        QCOMPARE(keysOf(pages.pages(), u"pinned"_s), (QStringList{u"true"_s, u"false"_s}));
        const auto saved = [] {
            return KConfig(KSharedConfig::openConfig()->name(), KConfig::SimpleConfig).group(u"NG"_s).readEntry("PinnedPages", QStringList());
        };
        QCOMPARE(saved(), (QStringList{u"gone"_s, u"d"_s}));
        QCOMPARE(pages.pin(u"nobody"_s, true), u"unknown"_s);
        for (const QString &id : {u"a"_s, u"b"_s, u"c"_s, u"e"_s, u"f"_s}) {
            QCOMPARE(pages.pin(id, true), QString());
        }
        QVERIFY(pages.full());
        QCOMPARE(pages.pin(u"g"_s, true), u"full"_s);
        QCOMPARE(pages.pin(u"d"_s, false), QString());
        QVERIFY(!pages.full() && !pages.pinned().contains(u"d"_s));
    }

    // a page that is no longer for this computer goes from those at hand, and comes back
    void pagesComeAndGo()
    {
        KSharedConfig::openConfig()->group(u"NG"_s).deleteEntry("PinnedPages");
        const QVariantMap mouse{{u"id"_s, u"kcm_ngpointer"_s}, {u"name"_s, u"Mouse"_s}};
        const QVariantMap touch{{u"id"_s, u"kcm_touchpad"_s}, {u"name"_s, u"Touchpad"_s}};
        TopPages pages({mouse});
        pages.setFrequent({u"kcm_touchpad"_s, u"kcm_ngpointer"_s});
        QCOMPARE(keysOf(pages.pages(), u"id"_s), QStringList{u"kcm_ngpointer"_s});
        pages.setAll({mouse, touch});
        QCOMPARE(keysOf(pages.pages(), u"id"_s), (QStringList{u"kcm_touchpad"_s, u"kcm_ngpointer"_s}));
        pages.setAll({mouse});
        QCOMPARE(keysOf(pages.pages(), u"id"_s), QStringList{u"kcm_ngpointer"_s});
        // (also when it was the only one)
        pages.setAll({});
        QVERIFY(pages.pages().isEmpty());
        QSignalSpy told(&pages, &TopPages::pagesChanged);
        pages.setAll({touch});
        QCOMPARE(keysOf(pages.pages(), u"id"_s), QStringList{u"kcm_touchpad"_s});
        QCOMPARE(told.size(), 1);
    }

    void shortcuts()
    {
        put(u"config/keys"_s,
            "[kwin]\n_k_friendly_name=KWin\nA=Meta+A,Meta+A,One\nB=Meta+B,none,Two\nC=none,Meta+C,Three\nD=none,,Four\nE=Meta+W\\tMeta+Q,Meta+W\\tMeta+Q,Five, six\n"
            "[services][org.x.desktop]\n_launch=Meta+E\n_k_friendly_name=X\n");
        QCOMPARE(PageValues::shortcuts(KConfig(in(u"config/keys"_s), KConfig::SimpleConfig)).value(u"count"_s).toInt(), 3);
        QCOMPARE(PageValues::shortcuts(KConfig(in(u"config/nothing"_s), KConfig::SimpleConfig)).value(u"count"_s).toInt(), 0);
    }

    void browser()
    {
        put(u"apps/fox.desktop"_s, "[Desktop Entry]\nType=Application\nName=Volpe\nExec=x\n");
        put(u"apps/lion.desktop"_s, "[Desktop Entry]\nType=Application\nName=Leone\nExec=x\n");
        put(u"one"_s, "[Default Applications]\nx-scheme-handler/https=gone.desktop;../apps/fox.desktop;\n[Added Associations]\nx-scheme-handler/https=lion.desktop;\n");
        put(u"two"_s, "[Default Applications]\nx-scheme-handler/https=fox.desktop\n");
        const QStringList folders{in(u"apps"_s)};
        const auto name = [&](const QStringList &lists) {
            return PageValues::browser(lists, folders).value(u"name"_s).toString();
        };
        QCOMPARE(name({in(u"two"_s)}), u"Volpe"_s);
        QCOMPARE(name({in(u"one"_s), in(u"two"_s)}), u"Leone"_s); // (what is gone, or is not a name, is passed over)
        QCOMPARE(name({in(u"none"_s)}), QString());
        // taken away by the user, though the system still has it: the next one
        put(u"own/fox.desktop"_s, "[Desktop Entry]\nType=Application\nName=Volpe\nHidden=true\n");
        put(u"three"_s, "[Default Applications]\nx-scheme-handler/https=fox.desktop;lion.desktop\n");
        QCOMPARE(PageValues::browser({in(u"three"_s)}, {in(u"own"_s), in(u"apps"_s)}).value(u"name"_s).toString(), u"Leone"_s);
        // no longer for these addresses, as a list that decides first says; its own defaults hold all the same
        put(u"four"_s, "[Added Associations]\nx-scheme-handler/https=fox.desktop\n[Removed Associations]\nx-scheme-handler/https=fox.desktop\n");
        QCOMPARE(name({in(u"four"_s), in(u"three"_s)}), u"Leone"_s);
        QCOMPARE(name({in(u"two"_s), in(u"four"_s)}), u"Volpe"_s);
        put(u"kde-mimeapps.list"_s, "[Added Associations]\nx-scheme-handler/https=fox.desktop\n[Removed Associations]\nx-scheme-handler/https=lion.desktop\n");
        QCOMPARE(name({in(u"kde-mimeapps.list"_s), in(u"one"_s)}), u"Leone"_s);
        QVERIFY(PageValues::browser({}, folders).isEmpty());
    }
};

QTEST_MAIN(SummaryTest)
#include "summarytest.moc"
