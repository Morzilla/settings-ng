/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The lists of the Bluetooth devices: their order, and that nothing moves while they are held; BlueZ's errors in plain
// words; what each device is
#include "devices.h"

#include <QAbstractItemModelTester>
#include <QJSEngine>
#include <QSignalSpy>
#include <QTest>

using namespace Qt::StringLiterals;

namespace
{
BluetoothDevice make(const QString &name, bool connected = false)
{
    BluetoothDevice device;
    device.path = u"/org/bluez/hci0/"_s + name;
    device.name = name;
    device.connected = connected;
    return device;
}

QList<BluetoothDevice> sorted(QList<BluetoothDevice> devices)
{
    BluetoothDevice::sort(devices);
    return devices;
}

QStringList names(const Devices &model)
{
    QStringList result;
    for (int row = 0; row < model.rowCount(); ++row) {
        result.append(model.data(model.index(row), Devices::NameRole).toString());
    }
    return result;
}
}

class DevicesTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void connectedFirst()
    {
        Devices model;
        QAbstractItemModelTester tester(&model);
        QSignalSpy removed(&model, &QAbstractItemModel::rowsRemoved);
        model.setDevices(sorted({make(u"mouse"_s), make(u"cuffie"_s), make(u"telefono"_s, true)}));
        QCOMPARE(names(model), QStringList({u"telefono"_s, u"cuffie"_s, u"mouse"_s}));
        model.setDevices(sorted({make(u"mouse"_s, true), make(u"cuffie"_s), make(u"telefono"_s)}));
        QCOMPARE(names(model), QStringList({u"mouse"_s, u"cuffie"_s, u"telefono"_s}));
        QCOMPARE(removed.count(), 0);
    }

    void nothingMovesWhileHeld()
    {
        Devices model;
        QAbstractItemModelTester tester(&model);
        model.setDevices(sorted({make(u"a"_s, true), make(u"b"_s), make(u"c"_s)}));
        model.setHeld(true);
        model.setDevices(sorted({make(u"a"_s), make(u"c"_s, true), make(u"0"_s)}));
        QCOMPARE(names(model), QStringList({u"a"_s, u"b"_s, u"c"_s, u"0"_s}));
        QVERIFY(!model.data(model.index(0), Devices::ConnectedRole).toBool());
        QVERIFY(model.data(model.index(1), Devices::GoneRole).toBool());
        QVERIFY(model.data(model.index(2), Devices::ConnectedRole).toBool());
        model.setHeld(false);
        QCOMPARE(names(model), QStringList({u"c"_s, u"0"_s, u"a"_s}));
    }

    void aForgottenOneGoesAtOnce()
    {
        Devices model;
        QAbstractItemModelTester tester(&model);
        model.setDevices(sorted({make(u"a"_s), make(u"b"_s), make(u"c"_s)}));
        model.setHeld(true);
        model.drop(u"/org/bluez/hci0/b"_s);
        QCOMPARE(names(model), QStringList({u"a"_s, u"c"_s}));
        model.setDevices(sorted({make(u"a"_s), make(u"c"_s)}));
        QCOMPARE(model.count(), 2);
    }

    void inputs()
    {
        BluetoothDevice device;
        QVERIFY(!device.isInput());
        device.icon = u"input-gaming"_s;
        QVERIFY(!device.isInput());
        device.icon = u"input-mouse"_s;
        QVERIFY(device.isInput());
        device = {};
        device.deviceClass = 0x002540; // (a keyboard)
        QVERIFY(device.isInput());
        device.deviceClass = 0x240404; // (a headset)
        QVERIFY(!device.isInput());
        device.appearance = 0x3c2;
        QVERIFY(device.isInput());
    }

    void reasons_data()
    {
        QTest::addColumn<QString>("error");
        QTest::addColumn<QString>("message");
        QTest::addColumn<QString>("reason");
        const auto row = [](const char *error, const char *message, const char *reason) {
            QTest::addRow("%s %s", error, message) << QString::fromLatin1(error) << QString::fromLatin1(message) << QString::fromLatin1(reason);
        };
        row("org.bluez.Error.Failed", "br-connection-page-timeout", "silent");
        row("org.bluez.Error.Failed", "Host is down", "silent");
        row("org.bluez.Error.Failed", "br-connection-key-missing", "keys");
        row("org.bluez.Error.NotAvailable", "br-connection-profile-unavailable", "service");
        row("org.bluez.Error.Failed", "br-connection-refused", "refused");
        row("org.bluez.Error.NotReady", "Resource Not Ready", "off");
        row("org.bluez.Error.InProgress", "In Progress", "busy");
        row("org.bluez.Error.AuthenticationFailed", "Authentication Failed", "code");
        row("org.bluez.Error.AuthenticationRejected", "Authentication Rejected", "refused");
        row("org.bluez.Error.ConnectionAttemptFailed", "Page Timeout", "silent");
        row("org.freedesktop.DBus.Error.NoReply", "Did not receive a reply", "silent");
        row("org.freedesktop.DBus.Error.UnknownObject", "Unknown object", "gone");
        row("org.bluez.Error.Failed", "Input/output error", "other");
    }
    void reasons()
    {
        QFETCH(QString, error);
        QFETCH(QString, message);
        QTEST(BluetoothDevice::reasonOf(error, message), "reason");
    }

    void kinds()
    {
        QJSEngine engine;
        const QJSValue module = engine.importModule(QStringLiteral(KINDS));
        QVERIFY2(!module.isError(), qPrintable(module.toString()));
        const auto kind = [&module](bool audio, uint deviceClass, const QString &icon, int appearance) {
            return module.property(u"nameOf"_s).call({audio, deviceClass, icon, appearance}).toString();
        };
        QCOMPARE(kind(true, 0x240404, u"audio-headset"_s, 0), u"headphones"_s);
        QCOMPARE(kind(true, 0x240414, u"audio-card"_s, 0), u"speaker"_s);
        QCOMPARE(kind(true, 0, {}, 0), u"headphones"_s);
        QCOMPARE(kind(true, 0x08043c, u"video-display"_s, 0), u"screen"_s);
        QCOMPARE(kind(false, 0x000430, u"camera-video"_s, 0), u"camera"_s);
        QCOMPARE(kind(false, 0x002580, u"input-mouse"_s, 0), u"mouse"_s);
        QCOMPARE(kind(false, 0, u"input-keyboard"_s, 0x3c1), u"keyboard"_s);
        QCOMPARE(kind(false, 0x5a020c, u"phone"_s, 0), u"phone"_s);
        QCOMPARE(kind(false, 0, {}, 0xc0), u"watch"_s);
        QCOMPARE(kind(false, 0, {}, 0), u"other"_s);

        // the home tells what one points and types with as the page does
        struct Input {
            uint deviceClass;
            QString icon;
            int appearance;
            bool input;
        };
        const QString none = u"preferences-system-bluetooth"_s;
        for (const Input &one : {Input{0x002580, u"input-mouse"_s, 0, true}, {0, u"input-keyboard"_s, 0, true}, {0x002594, u"input-tablet"_s, 0, true}, {0x002508, u"input-gaming"_s, 0x3c4, false},
                                 {0x0025c0, none, 0, true}, {0, none, 0x3c5, true}, {0, none, 0x3c4, false}, {0x240404, u"audio-headset"_s, 0, false}}) {
            BluetoothDevice device;
            device.icon = one.icon;
            device.deviceClass = one.deviceClass;
            device.appearance = one.appearance;
            QCOMPARE(device.isInput(), one.input);
            QCOMPARE(module.property(u"isInput"_s).call({one.deviceClass, one.icon, one.appearance}).toBool(), one.input);
        }
    }
};

QTEST_GUILESS_MAIN(DevicesTest)
#include "devicestest.moc"
