/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The times people type, the hours of a night, and what is written in kwinrc and knighttimerc, in a scratch folder
#include "nightrules.h"

#include <QFile>
#include <QLocale>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace NgNightRules;

class NightTest : public QObject
{
    Q_OBJECT

    QTemporaryDir m_dir;

    QString path(const QString &name) const
    {
        return m_dir.path() + u'/' + name;
    }
    void put(const QString &name, const QByteArray &text)
    {
        QFile::remove(path(name));
        QFile file(path(name));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(text);
    }
    QByteArray get(const QString &name) const
    {
        QFile file(path(name));
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    }

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(m_dir.isValid());
        qputenv("XDG_CONFIG_HOME", m_dir.path().toLocal8Bit());
        qputenv("XDG_CONFIG_DIRS", (m_dir.path() + u"/system"_s).toLocal8Bit());
        qputenv("XDG_STATE_HOME", m_dir.path().toLocal8Bit());
    }
    void init()
    {
        put(u"kwinrc"_s, {});
        put(u"knighttimerc"_s, {});
        QFile::remove(path(u"knighttimestaterc"_s));
    }

    void times_data()
    {
        QTest::addColumn<QString>("typed");
        QTest::addColumn<bool>("twelve");
        QTest::addColumn<bool>("evening");
        QTest::addColumn<QTime>("time");
        const auto row = [](const char *typed, bool twelve, bool evening, const QTime &time) {
            QTest::addRow("%s %s %s", typed, twelve ? "12" : "24", evening ? "evening" : "morning") << QString::fromUtf8(typed) << twelve << evening << time;
        };
        row("7", false, false, QTime(7, 0));
        row("21", false, true, QTime(21, 0));
        row("7:30", false, false, QTime(7, 30));
        row(" 7.30 ", false, false, QTime(7, 30));
        row("7,30", false, false, QTime(7, 30));
        row("7 30", false, false, QTime(7, 30));
        row("7h30", false, false, QTime(7, 30));
        row("730", false, false, QTime(7, 30));
        row("2215", false, true, QTime(22, 15));
        row("22:15:00", false, true, QTime(22, 15));
        row("0:05", false, true, QTime(0, 5));
        row("24", false, true, QTime(0, 0));
        row("7", false, true, QTime(7, 0));
        row("7", true, true, QTime(19, 0));
        row("7", true, false, QTime(7, 0));
        row("12", true, true, QTime(0, 0));
        row("21:30", true, true, QTime(21, 30));
        row("7 pm", true, true, QTime(19, 0));
        row("7:30\u202fPM", true, true, QTime(19, 30));
        row("730p", true, true, QTime(19, 30));
        row("12 am", true, true, QTime(0, 0));
        row("12:10 PM", true, false, QTime(12, 10));
        for (const char *wrong : {"", "sera", "25", "7:75", "7:3:4:5", "13 pm", "0 am", "-3", "99999", "7:"}) {
            row(wrong, false, true, QTime());
        }
    }
    void times()
    {
        QLocale::setDefault(QLocale(u"it_IT"_s));
        QFETCH(QString, typed);
        QFETCH(bool, twelve);
        QFETCH(bool, evening);
        QTEST(timeFrom(typed, twelve, evening), "time");
    }

    void closeness()
    {
        QVERIFY(!tooClose(QTime(22, 0), QTime(7, 0), 1800));
        QVERIFY(tooClose(QTime(7, 0), QTime(7, 0), 1800));
        QVERIFY(tooClose(QTime(23, 50), QTime(0, 10), 1800));
        QVERIFY(tooClose(QTime(0, 10), QTime(23, 50), 1800));
        QVERIFY(tooClose(QTime(6, 30), QTime(7, 0), 1800));
        QVERIFY(!tooClose(QTime(6, 29), QTime(7, 0), 1800));
        QVERIFY(tooClose(QTime(7, 0), QTime(7, 0), 0));
    }

    void pairs()
    {
        using Hours = std::pair<QTime, QTime>;
        const QTime six(6, 0), seven(7, 0), three(15, 0), late(18, 0);
        const Settings usual; // (18:00 to 06:00)
        // turned around, one at a time: the first waits for the second
        QVERIFY(!hoursWith(usual, true, six, QTime()));
        QCOMPARE(hoursWith(usual, false, late, six), Hours(six, late));
        QVERIFY(!hoursWith(usual, false, late, QTime()));
        QCOMPARE(hoursWith(usual, true, six, late), Hours(six, late));
        // what waits goes in when it can, and does not keep the other one out
        Settings night;
        night.evening = QTime(22, 30, 15);
        night.morning = seven;
        QCOMPARE(hoursWith(night, false, three, QTime(7, 15)), Hours(QTime(7, 15), three));
        QCOMPARE(hoursWith(night, false, QTime(7, 20), QTime(7, 15)), Hours(QTime(22, 30, 15), QTime(7, 20)));
        // the same hour is not a new one
        QCOMPARE(hoursWith(night, true, QTime(22, 30), QTime()), Hours(night.evening, seven));
        night.morning = night.evening;
        QCOMPARE(hoursWith(night, true, QTime(22, 30), QTime()), Hours(night.evening, night.evening));

        QVERIFY(writeHours(read(), six, late));
        QCOMPARE(get(u"knighttimerc"_s), "[Times]\nSunriseStart=18:00:00\nSunsetStart=06:00:00\n");
        QVERIFY(writeHours(read(), late, late));
        QCOMPARE(get(u"knighttimerc"_s), "[Times]\nSunriseStart=18:00:00\n");
    }

    void nights()
    {
        const QDate day(2026, 12, 22);
        Settings own;
        own.ownHours = true;
        own.evening = QTime(22, 30);
        own.morning = QTime(7, 0);
        const auto at = [&](const QTime &time) {
            const QDateTime now(day, time);
            return nightAt(*scheduleFor(own, std::nullopt, now), now);
        };
        // by day it is the one to come, at night and while it goes the one there is
        QCOMPARE(at(QTime(12, 0))->evening, QDateTime(day, QTime(22, 30)));
        QCOMPARE(at(QTime(12, 0))->morning, QDateTime(day.addDays(1), QTime(7, 0)));
        QCOMPARE(at(QTime(23, 30))->evening, QDateTime(day, QTime(22, 30)));
        QCOMPARE(at(QTime(3, 0))->evening, QDateTime(day.addDays(-1), QTime(22, 30)));
        QCOMPARE(at(QTime(3, 0))->morning, QDateTime(day, QTime(7, 0)));
        // while it goes away it is still that one, then the next
        QCOMPARE(at(QTime(7, 0, 30))->morning, QDateTime(day, QTime(7, 0)));
        QCOMPARE(at(QTime(7, 0).addSecs(own.change - 1))->evening, QDateTime(day.addDays(-1), QTime(22, 30)));
        QCOMPARE(at(QTime(7, 0).addSecs(own.change + 1))->evening, QDateTime(day, QTime(22, 30)));
        // who works at night
        own.evening = QTime(9, 0);
        own.morning = QTime(17, 0);
        QCOMPARE(at(QTime(12, 0))->morning, QDateTime(day, QTime(17, 0)));
        QCOMPARE(at(QTime(18, 0))->evening, QDateTime(day.addDays(1), QTime(9, 0)));
        // it never comes
        own.evening = own.morning = QTime(7, 0);
        QVERIFY(!at(QTime(12, 0)));
        QVERIFY(!at(QTime(3, 0)));
        QVERIFY(!nightAt(KDarkLightSchedule(), QDateTime(day, QTime(12, 0))));
    }

    void places()
    {
        const QDateTime winter(QDate(2026, 12, 22), QTime(12, 0));
        Settings settings;
        QVERIFY(!scheduleFor(settings, std::nullopt, winter)); // (not known: nothing is made up)
        const auto rome = scheduleFor(settings, Place{41.9, 12.5}, winter);
        QVERIFY(rome && !isFixed(*rome, settings, winter));
        const auto tromso = scheduleFor(settings, Place{69.6, 18.9}, QDateTime(QDate(2026, 6, 21), QTime(12, 0)));
        QVERIFY(tromso && isFixed(*tromso, settings, QDateTime(QDate(2026, 6, 21), QTime(12, 0))));
        settings.findPlace = false;
        settings.latitude = 45;
        settings.longitude = 9;
        QVERIFY(scheduleFor(settings, std::nullopt, winter));

        QVERIFY(!placeFound());
        put(u"knighttimestaterc"_s, "[AutomaticLocation]\nAvailable=true\nLatitude=41.9\nLongitude=12.5\n");
        QCOMPARE(placeFound()->latitude, 41.9);
    }

    void readsNothing()
    {
        QCOMPARE(read(), Settings());
    }

    void reads()
    {
        put(u"kwinrc"_s, "[NightColor]\nActive=true\nMode=constant\nNightTemperature=300\nDayTemperature=5800\n");
        put(u"knighttimerc"_s, "[General]\nSource=Times\n[Location]\nAutomatic=false\nLatitude=10.5\n[Times]\nSunsetStart=22:30:15\nSunriseStart=nonsense\nTransitionDuration=600\n");
        const Settings found = read();
        QVERIFY(found.active && found.always && found.ownHours && !found.findPlace);
        QCOMPARE(found.night, 1000);
        QCOMPARE(found.day, 5800);
        QCOMPARE(found.latitude, 10.5);
        QCOMPARE(found.evening, QTime(22, 30, 15));
        QCOMPARE(found.morning, QTime(6, 0));
        QCOMPARE(found.change, 600);
    }

    // what KDE's page would not write is not written, and what is not ours stays
    void writes()
    {
        put(u"kwinrc"_s, "[NightColor]\nDayTemperature=5800\n\n[Plugins]\nx=1\n");
        QVERIFY(write(u"kwinrc"_s, {{u"NightColor"_s, u"Active"_s, u"true"_s, false}}));
        QVERIFY(writeWarmth(3000));
        QCOMPARE(get(u"kwinrc"_s), "[NightColor]\nActive=true\nDayTemperature=5800\nNightTemperature=3000\n\n[Plugins]\nx=1\n");
        QVERIFY(writeWarmth(4500));
        QVERIFY(write(u"kwinrc"_s, {{u"NightColor"_s, u"Active"_s, u"false"_s, true}}));
        QCOMPARE(get(u"kwinrc"_s), "[NightColor]\nDayTemperature=5800\n\n[Plugins]\nx=1\n");
    }

    void when()
    {
        QVERIFY(writeWhen(read(), u"own"_s));
        QCOMPARE(get(u"knighttimerc"_s), "[General]\nSource=Times\n");
        QVERIFY(writeWhen(read(), u"always"_s));
        QVERIFY(read().always && read().ownHours);
        QVERIFY(writeWhen(read(), u"sunset"_s));
        QCOMPARE(read(), Settings());
        QVERIFY(!get(u"kwinrc"_s).contains("Mode"));
    }

    void notAllowed()
    {
        // not half of it: with the second file closed the first one goes back
        QVERIFY(writeWhen(read(), u"always"_s));
        put(u"knighttimerc"_s, "[Times]\nSunsetStart=20:00:00\n");
        QVERIFY(QFile::setPermissions(path(u"knighttimerc"_s), QFileDevice::ReadOwner));
        QVERIFY(!writeWhen(read(), u"own"_s));
        QVERIFY(read().always && !read().ownHours);
        QVERIFY(QFile::setPermissions(path(u"knighttimerc"_s), QFileDevice::ReadOwner | QFileDevice::WriteOwner));

        put(u"kwinrc"_s, "[NightColor]\nMode[$i]=Constant\n");
        QVERIFY(!writeWhen(read(), u"own"_s));
        QVERIFY(read().always && !read().ownHours);

        put(u"kwinrc"_s, "[NightColor]\nNightTemperature[$i]=3000\n");
        QVERIFY(!writeWarmth(4000));
        QCOMPARE(read().locked, QStringList{u"NightTemperature"_s});
        QCOMPARE(read().night, 3000);
    }
};

QTEST_GUILESS_MAIN(NightTest)
#include "nighttest.moc"
