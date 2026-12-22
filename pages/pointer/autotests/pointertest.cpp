/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Which devices are pointers and of what kind, and what is left to point with
#include "devices.h"

#include <QTest>

using namespace Qt::StringLiterals;
using namespace NgPointers;

namespace
{
constexpr uint Usb = 3, Bluetooth = 5, Ps2 = 0x11, I2c = 0x18;

Device make(const QString &sysName, const QString &name, QVariantMap more = {}, const QByteArray &bits = "0", uint bus = Usb, bool uhid = false)
{
    QVariantMap properties{{u"name"_s, name}, {u"pointer"_s, true}, {u"enabled"_s, true}, {u"supportedButtons"_s, 7}, {u"supportsPointerAcceleration"_s, true}};
    properties.insert(more);
    return {sysName, kindOf(properties, bits), properties, bus, uhid};
}
Device touchpad(QVariantMap more = {})
{
    more.insert(u"touchpad"_s, true);
    return make(u"event10"_s, u"SynPS/2 Synaptics TouchPad"_s, more, "5", Ps2);
}
Device stick(QVariantMap more = {})
{
    return make(u"event11"_s, u"TPPS/2 Elan TrackPoint"_s, more, "21", Ps2);
}
Device mouse(QVariantMap more = {})
{
    return make(u"event6"_s, u"Logitech USB Receiver Mouse"_s, more);
}
}

class PointerTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void kinds()
    {
        QCOMPARE(touchpad().kind, Kind::Touchpad);
        QCOMPARE(mouse().kind, Kind::Mouse);
        QCOMPARE(stick().kind, Kind::Stick);
        // (by the kernel's word alone, and by the name alone)
        QCOMPARE(make(u"e"_s, u"AlpsPS/2 ALPS"_s, {}, "20").kind, Kind::Stick);
        QCOMPARE(make(u"e"_s, u"ALPS DualPoint Stick"_s, {}, "").kind, Kind::Stick);
        QCOMPARE(make(u"e"_s, u"Mouse"_s, {}, "20 0").kind, Kind::Mouse);
        // a receiver's volume keys, as KWin describes them
        QCOMPARE(make(u"e"_s, u"Logitech USB Receiver Consumer Control"_s, {{u"supportedButtons"_s, 0}, {u"supportsPointerAcceleration"_s, false}, {u"supportsNaturalScroll"_s, true}}).kind,
                 Kind::None);
        QCOMPARE(make(u"e"_s, u"Keyboard"_s, {{u"pointer"_s, false}}).kind, Kind::None);
        // a virtual machine's tablet has no speed, but it clicks
        QCOMPARE(make(u"e"_s, u"QEMU USB Tablet"_s, {{u"supportsPointerAcceleration"_s, false}}).kind, Kind::Mouse);
    }

    void support()
    {
        const Device bare = mouse({{u"supportsPointerAcceleration"_s, false}});
        for (const auto *property : {"enabled", "pointerAcceleration", "tapToClick", "naturalScroll", "scrollFactor", "leftHanded", "disableWhileTyping", "disableEventsOnExternalMouse", "nothing"}) {
            QVERIFY2(!bare.supports(QString::fromLatin1(property)), property);
        }
        QVERIFY(touchpad({{u"tapFingerCount"_s, 3}}).supports(u"tapToClick"_s));
        QVERIFY(mouse({{u"supportsNaturalScroll"_s, true}}).supports(u"scrollFactor"_s));
    }

    void whatIsLeft()
    {
        const QStringList pad{u"event10"_s};
        QCOMPARE(leftWithout({touchpad()}, pad), Left::Nothing);
        QCOMPARE(leftWithout({touchpad(), mouse()}, pad), Left::Outside);
        QCOMPARE(leftWithout({touchpad(), mouse(), stick()}, pad), Left::BuiltIn);
        QCOMPARE(leftWithout({touchpad(), stick({{u"enabled"_s, false}})}, pad), Left::Nothing);
        QCOMPARE(leftWithout({touchpad(), mouse({{u"isVirtual"_s, true}})}, pad), Left::Nothing);
        // a touchpad that rests while a mouse is there is no way out
        QCOMPARE(leftWithout({touchpad({{u"disableEventsOnExternalMouse"_s, true}}), stick(), mouse()}, {u"event11"_s}), Left::Outside);
        QCOMPARE(leftWithout({touchpad({{u"disableEventsOnExternalMouse"_s, true}}), stick()}, {u"event11"_s}), Left::BuiltIn);
    }

    void bluetooth()
    {
        // KWin calls it virtual, as anything under /devices/virtual
        const Device mx = make(u"event20"_s, u"MX Master 3"_s, {{u"isVirtual"_s, true}}, "0", Bluetooth, true);
        QVERIFY(!mx.isVirtual());
        QVERIFY(hasMouse({mx}));
        QCOMPARE(leftWithout({touchpad(), mx}, {u"event10"_s}), Left::Outside);
        // what a program makes is not one, whatever bus it says it is on
        const Device made = make(u"event21"_s, u"A program's mouse"_s, {{u"isVirtual"_s, true}}, "0", Usb);
        QVERIFY(!hasMouse({made}));
    }

    void outside()
    {
        // a touchpad or a stick that can go away is no surer than a mouse
        const Device magic = make(u"event23"_s, u"Magic Trackpad"_s, {{u"touchpad"_s, true}}, "5", Bluetooth, true);
        const Device keys = make(u"event24"_s, u"ThinkPad Compact Keyboard TrackPoint"_s, {}, "21", Usb);
        QCOMPARE(leftWithout({touchpad(), magic}, {u"event10"_s}), Left::Outside);
        QCOMPARE(leftWithout({touchpad(), keys}, {u"event10"_s}), Left::Outside);
        QCOMPARE(leftWithout({touchpad(), magic}, {u"event23"_s}), Left::BuiltIn);
    }

    void ghosts()
    {
        const QVariantMap group{{u"deviceGroupId"_s, u"g"_s}};
        QVariantMap pad = group;
        pad.insert(u"touchpad"_s, true);
        const Device elan = make(u"event22"_s, u"ELAN0672:00 04F3:3187 Touchpad"_s, pad, "5", I2c);
        const Device ghost = make(u"event21"_s, u"ELAN0672:00 04F3:3187 Mouse"_s, group, "0", I2c);
        const auto left = withoutGhosts({elan, ghost, mouse(), stick()});
        QCOMPARE(left.size(), 3);
        QVERIFY(std::none_of(left.cbegin(), left.cend(), [](const Device &device) {
            return device.sysName == u"event21"_s;
        }));
        // alone, or the receiver of a keyboard with a touchpad: a mouse
        QCOMPARE(withoutGhosts({ghost}).size(), 1);
        QCOMPARE(withoutGhosts({make(u"a"_s, u"K400 Touchpad"_s, pad, "5"), make(u"b"_s, u"K400 Mouse"_s, group)}).size(), 2);
    }

    void resting()
    {
        const Device pad = touchpad({{u"disableEventsOnExternalMouse"_s, true}});
        const Device off = mouse({{u"enabled"_s, false}});
        // being told to, it rests even if the mouse is off: not to be counted on
        QCOMPARE(leftWithout({pad, off}, {}), Left::Nothing);
        // but there is no saying that nothing is on
        QVERIFY(!isStranded({pad, off}));
        QVERIFY(isStranded({touchpad({{u"enabled"_s, false}}), off}));
        QVERIFY(!isStranded({}));
        // a mouse on the old round plug puts nothing to rest
        const Device old = make(u"event6"_s, u"PS/2 Generic Mouse"_s, {}, "0", Ps2);
        QVERIFY(!hasMouse({old}));
        QCOMPARE(leftWithout({pad, old}, {u"event6"_s}), Left::BuiltIn);
        QVERIFY(hasMouse({off}) && !hasMouse({off}, true));
    }

    void oneThingInTheHand()
    {
        const QVariantMap group{{u"deviceGroupId"_s, u"g"_s}};
        const auto entries = entriesOf({make(u"event1"_s, u"Razer Viper Mouse"_s, group), make(u"event2"_s, u"Razer Viper"_s, group), make(u"event3"_s, u"Logitech M185"_s, group), stick(),
                                        make(u"event4"_s, u"Logitech M185"_s)},
                                       Kind::Mouse);
        QCOMPARE(entries.size(), 2);
        QCOMPARE(entries[0].name, u"Razer Viper"_s);
        QCOMPARE(entries[0].sysNames, QStringList({u"event1"_s, u"event2"_s}));
        QCOMPARE(entries[1].sysNames, QStringList({u"event3"_s, u"event4"_s}));
    }
};

QTEST_GUILESS_MAIN(PointerTest)
#include "pointertest.moc"
