/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// What UPower says of the batteries, as the page tells it; and PowerDevil's settings in a scratch folder: its defaults,
// what is written and what is left alone.
#include "batteries.h"
#include "powersettings.h"

#include <KConfig>

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

namespace
{
QVariantMap line(bool online)
{
    return {{u"Type"_s, 1u}, {u"Online"_s, online}, {u"PowerSupply"_s, true}};
}

QVariantMap battery(double percent, uint state, const QVariantMap &more = {})
{
    QVariantMap map{{u"path"_s, u"/b0"_s}, {u"Type"_s, 2u}, {u"PowerSupply"_s, true}, {u"IsPresent"_s, true}, {u"Percentage"_s, percent}, {u"State"_s, state}, {u"Capacity"_s, 87.9}, {u"ChargeCycles"_s, 206}};
    map.insert(more);
    return map;
}

QVariantMap limited(bool on)
{
    return {{u"ChargeThresholdSupported"_s, true}, {u"ChargeThresholdEnabled"_s, on}, {u"ChargeStartThreshold"_s, 75u}, {u"ChargeEndThreshold"_s, 80u}};
}

QVariantMap sum(double percent, uint state, qlonglong empty = 0, qlonglong full = 0)
{
    return {{u"Type"_s, 2u}, {u"IsPresent"_s, true}, {u"Percentage"_s, percent}, {u"State"_s, state}, {u"TimeToEmpty"_s, empty}, {u"TimeToFull"_s, full}};
}
}

class PowerTest : public QObject
{
    Q_OBJECT

    QTemporaryDir m_dir;

    QString rc() const
    {
        return m_dir.path() + u"/config/powerdevilrc"_s;
    }
    void save(const QByteArray &text)
    {
        QFile file(rc());
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(text);
    }
    QMap<QString, QString> saved(const QString &profile, const QString &group)
    {
        return KConfig(rc(), KConfig::SimpleConfig).group(profile).group(group).entryMap();
    }

private Q_SLOTS:
    void initTestCase()
    {
        QDir(m_dir.path()).mkpath(u"config"_s);
        QDir(m_dir.path()).mkpath(u"system"_s);
        qputenv("XDG_CONFIG_HOME", QFile::encodeName(m_dir.path() + u"/config"_s));
        qputenv("XDG_CONFIG_DIRS", QFile::encodeName(m_dir.path() + u"/system"_s));
    }

    void states_data()
    {
        QTest::addColumn<QVariantMap>("device");
        QTest::addColumn<bool>("online");
        QTest::addColumn<int>("stop");
        QTest::addColumn<QString>("state");
        QTest::newRow("in use") << battery(63, 2) << false << 100 << u"discharging"_s;
        QTest::newRow("charging") << battery(63, 1) << true << 100 << u"charging"_s;
        QTest::newRow("full") << battery(100, 4) << true << 100 << u"full"_s;
        QTest::newRow("plugged in, going down") << battery(63, 2) << true << 100 << u"draining"_s;
        QTest::newRow("plugged in, waiting") << battery(63, 5) << true << 100 << u"idle"_s;
        QTest::newRow("at the limit") << battery(80, 5, limited(true)) << true << 80 << u"held"_s;
        QTest::newRow("at the limit, said full") << battery(80, 4, limited(true)) << true << 80 << u"held"_s;
        QTest::newRow("between start and end") << battery(77, 5, limited(true)) << true << 80 << u"held"_s;
        QTest::newRow("over the limit, going down to it") << battery(95, 2, limited(true)) << true << 80 << u"held"_s;
        QTest::newRow("over the limit, unplugged") << battery(95, 2, limited(true)) << false << 80 << u"discharging"_s;
        QTest::newRow("the limit is off") << battery(100, 4, limited(false)) << true << 100 << u"full"_s;
        QTest::newRow("a limit of PowerDevil's") << battery(60, 5) << true << 60 << u"held"_s;
        QTest::newRow("not known") << battery(63, 0) << true << 100 << u"unknown"_s;
    }
    void states()
    {
        QFETCH(QVariantMap, device);
        QFETCH(bool, online);
        QFETCH(int, stop);
        const auto found = Batteries::read({line(online), device}, sum(device[u"Percentage"_s].toDouble(), device[u"State"_s].toUInt()), {}, stop);
        QTEST(found.main.value(u"state"_s).toString(), "state");
        QCOMPARE(found.main.value(u"health"_s).toInt(), 88);
        QCOMPARE(found.main.contains(u"plugged"_s), device[u"State"_s].toUInt() != 0);
        QVERIFY(!found.main.contains(u"seconds"_s));
    }

    void times()
    {
        QCOMPARE(Batteries::read({line(false), battery(63, 2)}, sum(63, 2, 9000, 500), {}, 100).main.value(u"seconds"_s).toInt(), 9000);
        QCOMPARE(Batteries::read({line(true), battery(63, 1)}, sum(63, 1, 0, 4180), {}, 100).main.value(u"seconds"_s).toInt(), 4180);
        // (with a limit the time to the full is not when it stops; and five days are not a time)
        QVERIFY(!Batteries::read({line(true), battery(63, 1, limited(true))}, sum(63, 1, 0, 4180), {}, 80).main.contains(u"seconds"_s));
        QVERIFY(!Batteries::read({line(false), battery(63, 2)}, sum(63, 2, 432000), {}, 100).main.contains(u"seconds"_s));
    }

    void limits()
    {
        QCOMPARE(Batteries::read({battery(63, 1)}, {}, {}, 100).limit, QVariantMap());
        QCOMPARE(Batteries::read({battery(63, 1, limited(false))}, {}, {}, 100).limit,
                 (QVariantMap{{u"supported"_s, true}, {u"on"_s, false}, {u"partly"_s, false}, {u"start"_s, 75}, {u"end"_s, 80}, {u"elsewhere"_s, 0}, {u"stop"_s, 0}}));
        QCOMPARE(Batteries::read({battery(63, 1, limited(false))}, {}, {}, 60).limit.value(u"elsewhere"_s).toInt(), 60);
        QCOMPARE(Batteries::read({battery(63, 1, limited(true))}, {}, {}, 80).limit.value(u"elsewhere"_s).toInt(), 0);
        // two batteries, one of them limited: it can be switched off, and all together they do not stop there
        QVariantMap second = battery(90, 5, limited(true));
        second[u"path"_s] = u"/b1"_s;
        const auto half = Batteries::read({line(true), battery(63, 1, limited(false)), second}, sum(76, 1), {}, 100);
        QCOMPARE(half.limit.value(u"on"_s).toBool(), true);
        QCOMPARE(half.limit.value(u"partly"_s).toBool(), true);
        QCOMPARE(half.limit.value(u"stop"_s).toInt(), 0);
        QCOMPARE(half.each[0].toMap().value(u"state"_s).toString(), u"charging"_s);
        QCOMPARE(half.each[1].toMap().value(u"state"_s).toString(), u"held"_s);
        // (both, each at its own: no one number to tell)
        second[u"ChargeEndThreshold"_s] = 90u;
        const auto both = Batteries::read({line(true), battery(80, 5, limited(true)), second}, sum(85, 5), {}, 100);
        QCOMPARE(both.limit.value(u"partly"_s).toBool(), false);
        QCOMPARE(both.limit.value(u"end"_s).toInt(), 0);
        // (no numbers: 0 or the largest one)
        QVariantMap bare = limited(true);
        bare[u"ChargeStartThreshold"_s] = 0u;
        bare[u"ChargeEndThreshold"_s] = 4294967295u;
        QCOMPARE(Batteries::read({battery(63, 1, bare)}, {}, {}, -1).limit.value(u"end"_s).toInt(), 0);
    }

    void several()
    {
        QVariantMap second = battery(80, 5);
        second[u"path"_s] = u"/b1"_s;
        const auto found = Batteries::read({line(false), battery(40, 2), second}, sum(61, 2, 5000), {}, 100);
        QCOMPARE(found.main.value(u"percent"_s).toInt(), 61);
        QVERIFY(!found.main.contains(u"health"_s));
        QCOMPARE(found.each.size(), 2);
        QCOMPARE(found.each[1].toMap().value(u"percent"_s).toInt(), 80);
    }

    void accessories()
    {
        const QVariantMap mouse{{u"Type"_s, 5u}, {u"Model"_s, u"MX Master 3"_s}, {u"Percentage"_s, 55.0}, {u"State"_s, 2u}, {u"BatteryLevel"_s, 6u}, {u"IsPresent"_s, true}};
        const QVariantMap headset{{u"Type"_s, 17u}, {u"Model"_s, u"WH-1000XM5"_s}, {u"Percentage"_s, 40.0}, {u"State"_s, 0u}, {u"BatteryLevel"_s, 1u}, {u"IsPresent"_s, true}};
        const QVariantMap away{{u"Type"_s, 6u}, {u"Model"_s, u"K380"_s}, {u"Percentage"_s, 0.0}, {u"State"_s, 0u}, {u"BatteryLevel"_s, 0u}, {u"IsPresent"_s, true}};
        const auto found = Batteries::read({mouse, headset, away}, {}, {}, -1);
        QVERIFY(found.main.isEmpty());
        QCOMPARE(found.others.size(), 2);
        QCOMPARE(found.others[0].toMap().value(u"level"_s).toString(), u"normal"_s);
        QVERIFY(!found.others[0].toMap().contains(u"percent"_s));
        QCOMPARE(found.others[1].toMap().value(u"percent"_s).toInt(), 40);
        QCOMPARE(found.others[1].toMap().value(u"kind"_s).toString(), u"headphones"_s);
    }

    void defaults()
    {
        save("");
        const PowerSettings::Computer laptop{.canSuspend = true};
        auto values = PowerSettings::values(PowerSettings::config(), u"Battery"_s, laptop);
        QCOMPARE(values[u"off"_s].toInt(), 300);
        QCOMPARE(values[u"sleep"_s].toInt(), 600);
        QCOMPARE(values[u"action"_s].toInt(), 1);
        QCOMPARE(values[u"lid"_s].toInt(), 1);
        values = PowerSettings::values(PowerSettings::config(), u"AC"_s, laptop);
        QCOMPARE(values[u"off"_s].toInt(), 600);
        QCOMPARE(values[u"sleep"_s].toInt(), 900);
        // (a virtual machine never sleeps by itself; one that cannot sleep turns the screen off with the lid)
        values = PowerSettings::values(PowerSettings::config(), u"AC"_s, {.virtualMachine = true, .canSuspend = true});
        QCOMPARE(values[u"sleep"_s].toInt(), 0);
        QCOMPARE(values[u"lid"_s].toInt(), 0);
        values = PowerSettings::values(PowerSettings::config(), u"AC"_s, {});
        QCOMPARE(values[u"sleep"_s].toInt(), 0);
        QCOMPARE(values[u"lid"_s].toInt(), 64);
        QCOMPARE(PowerSettings::values(PowerSettings::config(), u"Battery"_s, {.tablet = true, .canSuspend = true})[u"off"_s].toInt(), 120);
    }

    void never()
    {
        save("[AC][Display]\nTurnOffDisplayWhenIdle=false\nTurnOffDisplayIdleTimeoutSec=420\n\n[AC][SuspendAndShutdown]\nAutoSuspendAction=0\nLidAction=0\n\n"
             "[Battery][Display]\nTurnOffDisplayIdleTimeoutSec=-1\n");
        const auto values = PowerSettings::values(PowerSettings::config(), u"AC"_s, {.canSuspend = true});
        QCOMPARE(values[u"off"_s].toInt(), 0);
        QCOMPARE(values[u"sleep"_s].toInt(), 0);
        QCOMPARE(values[u"lid"_s].toInt(), 0);
        QCOMPARE(PowerSettings::values(PowerSettings::config(), u"Battery"_s, {})[u"off"_s].toInt(), 0);
    }

    void writes()
    {
        const QByteArray mine = "[AC][Display]\nDimDisplayWhenIdle=false\nTurnOffDisplayWhenIdle=false\n\n[AC][SuspendAndShutdown]\nAutoSuspendAction=2\nPowerButtonAction=8\nSleepMode=3\n\n[Unknown]\nkey=1\n";
        save(mine);
        PowerSettings::Writer writer;
        QVERIFY(writer.write(PowerSettings::entriesFor(u"AC"_s, u"off"_s, 420, 0)));
        QCOMPARE(saved(u"AC"_s, u"Display"_s), (QMap<QString, QString>{{u"DimDisplayWhenIdle"_s, u"false"_s}, {u"TurnOffDisplayWhenIdle"_s, u"true"_s}, {u"TurnOffDisplayIdleTimeoutSec"_s, u"420"_s}}));
        // (it hibernated: only the time changes)
        PowerSettings::Writer other;
        QVERIFY(other.write(PowerSettings::entriesFor(u"AC"_s, u"sleep"_s, 600, 2)));
        QCOMPARE(saved(u"AC"_s, u"SuspendAndShutdown"_s),
                 (QMap<QString, QString>{{u"AutoSuspendAction"_s, u"2"_s}, {u"AutoSuspendIdleTimeoutSec"_s, u"600"_s}, {u"PowerButtonAction"_s, u"8"_s}, {u"SleepMode"_s, u"3"_s}}));
        QCOMPARE(KConfig(rc(), KConfig::SimpleConfig).group(u"Unknown"_s).readEntry("key"), u"1"_s);
        QVERIFY(saved(u"Battery"_s, u"Display"_s).isEmpty());
        QVERIFY(other.putBack());
        QVERIFY(writer.putBack());
        QCOMPARE(saved(u"AC"_s, u"Display"_s), (QMap<QString, QString>{{u"DimDisplayWhenIdle"_s, u"false"_s}, {u"TurnOffDisplayWhenIdle"_s, u"false"_s}}));
        // from never to a time it sleeps; never keeps the time for the next one
        QCOMPARE(PowerSettings::entriesFor(u"AC"_s, u"sleep"_s, 600, 0).first().value, u"1"_s);
        QCOMPARE(PowerSettings::entriesFor(u"AC"_s, u"sleep"_s, 0, 1).size(), 1);
        QCOMPARE(PowerSettings::entriesFor(u"AC"_s, u"sleep"_s, 0, 1).first().value, u"0"_s);
    }

    void locked()
    {
        save("[AC][Display]\nTurnOffDisplayIdleTimeoutSec[$i]=420\n");
        QCOMPARE(PowerSettings::values(PowerSettings::config(), u"AC"_s, {})[u"locked"_s].toStringList(), QStringList{u"off"_s});
        PowerSettings::Writer writer;
        QVERIFY(!writer.write(PowerSettings::entriesFor(u"AC"_s, u"off"_s, 60, 0)));
        QVERIFY(!saved(u"AC"_s, u"Display"_s).contains(u"TurnOffDisplayWhenIdle"_s));
    }
};

QTEST_GUILESS_MAIN(PowerTest)
#include "powertest.moc"
