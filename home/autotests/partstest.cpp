/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// What is said on a computer with and without a battery, a touchpad, Wi-Fi; and what screens are called. On scratch
// folders in place of the kernel's: this computer's own are never read.
#include "computerparts.h"
#include "ngcategories.h"
#include "screennames.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

#include <algorithm>
#include <array>
#include <climits>

using namespace Qt::StringLiterals;
using NgScreenNames::Screen;

class PartsTest : public QObject
{
    Q_OBJECT

    static void put(const QTemporaryDir &root, const QString &path, const QByteArray &data)
    {
        const QString file = root.path() + u'/' + path;
        QVERIFY(QDir().mkpath(file.section(u'/', 0, -2)));
        QFile out(file);
        QVERIFY(out.open(QIODevice::WriteOnly));
        out.write(data + '\n');
    }

private Q_SLOTS:
    void init()
    {
        QLocale::setDefault(QLocale(QLocale::Italian, QLocale::Italy));
    }

    // --- what the computer has

    void battery()
    {
        // (nothing to read: nothing is said to be missing)
        QTemporaryDir empty;
        QVERIFY(ComputerParts::batteryIn(empty.path()));
        // a desktop, its wireless mouse and its UPS
        QTemporaryDir desktop;
        QVERIFY(QDir().mkpath(desktop.path() + u"/sys/class/power_supply"_s));
        QVERIFY(!ComputerParts::batteryIn(desktop.path()));
        put(desktop, u"sys/class/power_supply/hidpp_battery_0/type"_s, "Battery");
        put(desktop, u"sys/class/power_supply/hidpp_battery_0/scope"_s, "Device");
        put(desktop, u"sys/class/power_supply/ups/type"_s, "UPS");
        put(desktop, u"sys/class/power_supply/AC/type"_s, "Mains");
        QVERIFY(!ComputerParts::batteryIn(desktop.path()));
        put(desktop, u"sys/class/power_supply/BAT0/type"_s, "Battery");
        QVERIFY(ComputerParts::batteryIn(desktop.path()));
        // (its bay is there, the battery is not)
        put(desktop, u"sys/class/power_supply/BAT0/present"_s, "0");
        QVERIFY(!ComputerParts::batteryIn(desktop.path()));
    }

    void ownBattery()
    {
        const QVariantMap laptop{{u"Type"_s, 2u}, {u"PowerSupply"_s, true}, {u"IsPresent"_s, true}};
        QVERIFY(ComputerParts::isOwnBattery(laptop));
        auto other = laptop;
        other[u"PowerSupply"_s] = false; // (headphones that say "battery")
        QVERIFY(!ComputerParts::isOwnBattery(other));
        other = laptop;
        other[u"Type"_s] = 5u; // (a mouse)
        QVERIFY(!ComputerParts::isOwnBattery(other));
        other[u"Type"_s] = 3u; // (a UPS)
        QVERIFY(!ComputerParts::isOwnBattery(other));
        other = laptop;
        other[u"IsPresent"_s] = false;
        QVERIFY(!ComputerParts::isOwnBattery(other));
    }

    void pointers()
    {
        QTemporaryDir root;
        // (udev says nothing: everything may be there)
        QVERIFY(ComputerParts::pointersIn(root.path()).touchpad);
        put(root, u"sys/class/input/event3/dev"_s, "13:67");
        QVERIFY(ComputerParts::pointersIn(root.path()).touchpad);
        put(root, u"run/udev/data/c13:67"_s, "E:ID_INPUT=1\nE:ID_INPUT_MOUSE=1");
        QCOMPARE(ComputerParts::pointersIn(root.path()), (ComputerParts::Pointers{.touchpad = false, .touchscreen = false}));
        put(root, u"sys/class/input/event4/dev"_s, "13:68");
        put(root, u"run/udev/data/c13:68"_s, "E:ID_INPUT=1\nE:ID_INPUT_TOUCHPAD=1");
        QCOMPARE(ComputerParts::pointersIn(root.path()), (ComputerParts::Pointers{.touchpad = true, .touchscreen = false}));

        QCOMPARE(ComputerParts::pointersOf({{{u"pointer"_s, true}, {u"touchpad"_s, false}}}), (ComputerParts::Pointers{.touchpad = false, .touchscreen = false}));
        QCOMPARE(ComputerParts::pointersOf({{{u"pointer"_s, true}}, {{u"touchpad"_s, true}}, {{u"touch"_s, true}}}), (ComputerParts::Pointers{.touchpad = true, .touchscreen = true}));
    }

    void networks()
    {
        QTemporaryDir root;
        QVERIFY(ComputerParts::wifiIn(root.path()));
        QVERIFY(QDir().mkpath(root.path() + u"/sys/class/net/enp1s0"_s));
        QVERIFY(!ComputerParts::wifiIn(root.path()));
        QVERIFY(!ComputerParts::bluetoothIn(root.path()));
        QVERIFY(QDir().mkpath(root.path() + u"/sys/class/net/wlp2s0/phy80211"_s));
        QVERIFY(ComputerParts::wifiIn(root.path()));
        // (switched off by a key: the adapter is gone, its switch is not)
        put(root, u"sys/class/rfkill/rfkill0/type"_s, "wlan");
        QVERIFY(!ComputerParts::bluetoothIn(root.path()));
        put(root, u"sys/class/rfkill/rfkill1/type"_s, "bluetooth");
        QVERIFY(ComputerParts::bluetoothIn(root.path()));
    }

    // --- the names

    void names()
    {
        const NgCategories::Has laptop;
        const NgCategories::Has desktop{.battery = false, .touchpad = false, .wifi = false};
        const QString power = u"kcm_ngpower"_s;
        const QString pointer = u"kcm_ngpointer"_s;
        const QString network = u"kcm_ngnetwork"_s;
        QCOMPARE(NgCategories::nameOf(power, laptop), u"Energia e batteria"_s);
        QCOMPARE(NgCategories::nameOf(power, desktop), u"Energia"_s);
        QCOMPARE(NgCategories::nameOf(pointer, laptop), u"Mouse e touchpad"_s);
        QCOMPARE(NgCategories::nameOf(pointer, desktop), u"Mouse"_s);
        QVERIFY(NgCategories::nameOf(network, laptop).startsWith(u"Wi"_s));
        QCOMPARE(NgCategories::nameOf(network, desktop), u"Rete"_s);
        QCOMPARE(NgCategories::iconOf(power, laptop), u"battery-symbolic"_s);
        QCOMPARE(NgCategories::iconOf(power, desktop), QString());
        QLocale::setDefault(QLocale::c());
        QCOMPARE(NgCategories::nameOf(power, laptop), u"Power & battery"_s);
        QCOMPARE(NgCategories::nameOf(power, desktop), u"Power"_s);
        QCOMPARE(NgCategories::nameOf(pointer, desktop), u"Mouse"_s);
        // (what is not ours to name keeps its own)
        QCOMPARE(NgCategories::nameOf(u"kcm_somebody_elses"_s, laptop), QString());
    }

    // in each category our pages, then KDE's others, then the advanced ones
    void order()
    {
        const auto &pages = NgCategories::pages();
        QHash<QString, std::array<int, 3>> lowest;
        QHash<QString, std::array<int, 3>> highest;
        const auto groupOf = [](const QString &id) {
            return NgCategories::isAdvanced(id) ? 2 : id.startsWith("kcm_ng"_L1) ? 0 : 1;
        };
        for (auto it = pages.cbegin(); it != pages.cend(); ++it) {
            const int group = groupOf(it.key());
            if (!lowest.contains(it->category)) {
                lowest[it->category].fill(INT_MAX);
                highest[it->category].fill(INT_MIN);
            }
            lowest[it->category][group] = std::min(lowest[it->category][group], it->weight);
            highest[it->category][group] = std::max(highest[it->category][group], it->weight);
        }
        QVERIFY(lowest.size() >= 9);
        for (auto it = lowest.cbegin(); it != lowest.cend(); ++it) {
            QVERIFY2(highest[it.key()][0] < it.value()[1], qPrintable(it.key()));
            QVERIFY2(highest[it.key()][1] < it.value()[2], qPrintable(it.key()));
            QVERIFY2(highest[it.key()][0] < it.value()[2], qPrintable(it.key()));
        }
        // every twin is somewhere: put in order, not taken away
        for (const QString &id : {u"kcm_access"_s, u"kcm_clock"_s, u"kcm_keyboard"_s, u"kcm_notifications"_s, u"kcm_mouse"_s, u"kcm_touchpad"_s, u"kcm_bluetooth"_s, u"kcm_kded"_s,
                                  u"kcm_kwinoptions"_s, u"kcm_kwin_virtualdesktops"_s, u"kcm_kwinscreenedges"_s, u"kcm_kwintabbox"_s, u"kcm_kwin_effects"_s, u"kcm_pulseaudio"_s}) {
            QVERIFY2(pages.contains(id) && NgCategories::isAdvanced(id), qPrintable(id));
        }
    }

    // --- the screens

    void brands()
    {
        QCOMPARE(NgScreenNames::brandOf(u"Philips Consumer Electronics Company"_s), u"Philips"_s);
        QCOMPARE(NgScreenNames::brandOf(u"Goldstar Company Ltd"_s), u"LG"_s);
        QCOMPARE(NgScreenNames::brandOf(u"Dell Inc."_s), u"Dell"_s);
        QCOMPARE(NgScreenNames::brandOf(u"Somebody Electronics Co., Ltd."_s), u"Somebody"_s);
        for (const QString &code : {u"Invalid Vendor Codename - RTK"_s, u"PNP(RTK)"_s, u"RTK"_s, u"Unknown"_s, QString()}) {
            QCOMPARE(NgScreenNames::brandOf(code), QString());
        }
    }

    void inches()
    {
        QCOMPARE(NgScreenNames::inchesOf({344, 215}), 16);
        QCOMPARE(NgScreenNames::inchesOf({527, 296}), 24);
        QCOMPARE(NgScreenNames::inchesOf({}), 0);
        QCOMPARE(NgScreenNames::inchesOf({160, 90}), 0); // (a shape, not a size)
        QCOMPARE(NgScreenNames::inchesOf({16, 9}), 0);
    }

    void screens_data()
    {
        QTest::addColumn<QList<Screen>>("screens");
        QTest::addColumn<QStringList>("italian");
        QTest::addColumn<QStringList>("english");
        const Screen unknown{.plug = u"DP-4"_s, .vendor = u"Invalid Vendor Codename - RTK"_s, .model = u"DR1602"_s, .millimetres = {344, 215}};
        const Screen philips{.plug = u"DP-2"_s, .vendor = u"Philips Consumer Electronics Company"_s, .model = u"PHL 245E1"_s, .millimetres = {527, 296}};
        const Screen panel{.plug = u"eDP-1"_s, .vendor = u"Chimei Innolux Corporation"_s, .model = u"0x1540"_s, .millimetres = {344, 194}, .internal = true};
        const Screen nobody{.plug = u"HDMI-A-1"_s};
        const Screen nobodyElse{.plug = u"DP-1"_s};
        QTest::newRow("a maker, and a number for machines") << QList{unknown, philips} << QStringList{u"Schermo da 16 pollici"_s, u"Philips 24 pollici"_s} << QStringList{u"16-inch screen"_s, u"Philips 24-inch"_s};
        QTest::newRow("a laptop") << QList{panel, philips} << QStringList{u"Schermo integrato"_s, u"Philips 24 pollici"_s} << QStringList{u"Built-in screen"_s, u"Philips 24-inch"_s};
        QTest::newRow("says nothing of itself") << QList{nobody} << QStringList{u"Schermo esterno"_s} << QStringList{u"External screen"_s};
        QTest::newRow("two that say nothing") << QList{nobody, nobodyElse} << QStringList{u"Schermo esterno (HDMI 1)"_s, u"Schermo esterno (DisplayPort 1)"_s}
                                              << QStringList{u"External screen (HDMI 1)"_s, u"External screen (DisplayPort 1)"_s};
        QTest::newRow("not even a plug") << QList{Screen{.plug = u"Virtual-1"_s}, Screen{.plug = u"Virtual-2"_s}} << QStringList{u"Schermo 1"_s, u"Schermo 2"_s} << QStringList{u"Screen 1"_s, u"Screen 2"_s};
        auto twin = philips;
        twin.plug = u"DP-3"_s;
        QTest::newRow("two of the same") << QList{philips, twin} << QStringList{u"Philips 24 pollici (DisplayPort 2)"_s, u"Philips 24 pollici (DisplayPort 3)"_s}
                                         << QStringList{u"Philips 24-inch (DisplayPort 2)"_s, u"Philips 24-inch (DisplayPort 3)"_s};
    }
    void screens()
    {
        QFETCH(QList<Screen>, screens);
        QTEST(NgScreenNames::namesOf(screens, true), "italian");
        QTEST(NgScreenNames::namesOf(screens, false), "english");
        for (const QString &name : NgScreenNames::namesOf(screens, true)) {
            QVERIFY(!name.contains(u"Invalid"_s) && !name.contains(u"Codename"_s));
        }
    }

    // whoever asks, and in whatever order, a screen has the same name
    void sameNames()
    {
        const Screen one{.plug = u"DP-2"_s, .vendor = u"Dell Inc."_s, .model = u"DELL U2723QE"_s, .millimetres = {597, 336}};
        Screen other = one;
        other.plug = u"HDMI-A-1"_s;
        QCOMPARE(NgScreenNames::namesOf({one, other}, false), (QStringList{u"Dell 27-inch (DisplayPort 2)"_s, u"Dell 27-inch (HDMI 1)"_s}));
        QCOMPARE(NgScreenNames::namesOf({other, one}, false), (QStringList{u"Dell 27-inch (HDMI 1)"_s, u"Dell 27-inch (DisplayPort 2)"_s}));
        other.model = u"DELL U2724D"_s;
        const auto parts = NgScreenNames::partsOf({one, other}, false);
        QCOMPARE(parts[1].plain, u"Dell 27-inch"_s);
        QCOMPARE(parts[1].apart, u"U2724D"_s);
        QCOMPARE(parts[1].whole(), u"Dell 27-inch (U2724D)"_s);
        const Screen first{.plug = u"Virtual-1"_s};
        const Screen second{.plug = u"Virtual-2"_s};
        QCOMPARE(NgScreenNames::namesOf({second, first}, false), (QStringList{u"Screen 2"_s, u"Screen 1"_s}));
        // (nothing at all to tell them apart: still no two alike)
        const Screen bare{.plug = {}, .vendor = u"Dell Inc. DELL U2723QE"_s};
        QCOMPARE(NgScreenNames::namesOf({bare, bare}, false), (QStringList{u"Screen 1"_s, u"Screen 2"_s}));
    }

    // PowerDevil has only a label for each: whose it is
    void labels()
    {
        const QList<Screen> screens{{.plug = u"DP-4"_s, .vendor = u"Invalid Vendor Codename - RTK"_s, .model = u"DR1602"_s}, {.plug = u"DP-2"_s, .vendor = u"Philips Consumer Electronics Company"_s, .model = u"PHL 245E1"_s}};
        QCOMPARE(NgScreenNames::labelled(u"Invalid Vendor Codename - RTK DR1602"_s, screens), 0);
        QCOMPARE(NgScreenNames::labelled(u"Philips Consumer Electronics Company PHL 245E1 0x01"_s, screens), 1);
        QCOMPARE(NgScreenNames::labelled(u"Dell U2720Q"_s, screens), -1);
        QCOMPARE(NgScreenNames::labelled(QString(), screens), -1);
        QCOMPARE(NgScreenNames::labelled(u"Dell U2720Q"_s, {{.plug = u"DP-1"_s, .vendor = u"Dell"_s, .model = u"U2720Q"_s}, {.plug = u"DP-2"_s, .vendor = u"Dell"_s, .model = u"U2720Q"_s}}), -1);
        // (two without a maker: each fits twice)
        const Screen plain{.plug = u"DP-1"_s, .vendor = {}, .model = u"Generic"_s};
        QCOMPARE(NgScreenNames::labelled(u"Generic"_s, {plain, plain}), -1);
        QCOMPARE(NgScreenNames::labelled(u"Generic"_s, {plain, plain, plain}), -1);
        QCOMPARE(NgScreenNames::labelled(u"Generic"_s, {plain}), 0);
        // (a longer one says more than the two)
        QCOMPARE(NgScreenNames::labelled(u"Generic X"_s, {plain, plain, {.plug = u"DP-3"_s, .vendor = {}, .model = u"Generic X"_s}}), 2);
    }
};

QTEST_GUILESS_MAIN(PartsTest)

#include "partstest.moc"
