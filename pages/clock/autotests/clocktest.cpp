/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "byhand.h"
#include "timeservice.h"
#include "written.h"
#include "zones.h"

#include <KLocalizedString>

#include <QDBusConnection>
#include <QDBusVirtualObject>
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

namespace
{
// timedate1, as far as the page asks it; never the real one
class Fake : public QDBusVirtualObject
{
public:
    QVariantMap values{{u"Timezone"_s, u"Europe/Rome"_s}, {u"LocalRTC"_s, false}, {u"CanNTP"_s, true}, {u"NTP"_s, true}, {u"NTPSynchronized"_s, false}};
    QString error;
    QList<QDBusMessage> calls;

    QString introspect(const QString &) const override
    {
        return {};
    }
    bool handleMessage(const QDBusMessage &message, const QDBusConnection &connection) override
    {
        if (message.member() == "GetAll"_L1) {
            return connection.send(message.createReply(values));
        }
        calls.append(message);
        if (!error.isEmpty()) {
            return connection.send(message.createErrorReply(error, u"no"_s));
        }
        if (message.member() == "SetTimezone"_L1) {
            values[u"Timezone"_s] = message.arguments().first();
        } else if (message.member() == "SetNTP"_L1) {
            values[u"NTP"_s] = message.arguments().first();
        }
        return connection.send(message.createReply());
    }
};

QDateTime utc(const char *text)
{
    return QDateTime::fromString(QString::fromLatin1(text) + u'Z', Qt::ISODate);
}

QStringList idsOf(const QList<NgZones::Place> &places)
{
    QStringList ids;
    for (const auto &place : places) {
        ids.append(QString::fromLatin1(place.id));
    }
    return ids;
}
}

class ClockTest : public QObject
{
    Q_OBJECT

    QTemporaryDir m_dir;
    QProcess m_bus;
    Fake m_fake;
    const QLocale m_it{u"it_IT"_s};
    const QLocale m_us{u"en_US"_s};

    void put(const QString &file, const QByteArray &data)
    {
        QFile out(m_dir.path() + u"/config/"_s + file);
        QVERIFY(out.open(QFile::WriteOnly));
        out.write(data);
    }

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(QDir().mkpath(m_dir.path() + u"/config"_s));
        qputenv("XDG_CONFIG_HOME", QFile::encodeName(m_dir.path() + u"/config"_s));
        QFile conf(m_dir.path() + u"/bus.conf"_s);
        QVERIFY(conf.open(QFile::WriteOnly));
        conf.write("<!DOCTYPE busconfig PUBLIC \"-//freedesktop//DTD D-Bus Bus Configuration 1.0//EN\" \"http://www.freedesktop.org/standards/dbus/1.0/busconfig.dtd\">\n"
                   "<busconfig><type>session</type><listen>unix:dir="
                   + m_dir.path().toUtf8()
                   + "</listen><auth>EXTERNAL</auth><policy context=\"default\"><allow send_destination=\"*\" eavesdrop=\"true\"/><allow eavesdrop=\"true\"/><allow own=\"*\"/></policy></busconfig>\n");
        conf.close();
        m_bus.start(u"dbus-daemon"_s, {u"--config-file="_s + conf.fileName(), u"--print-address"_s, u"--nofork"_s});
        QVERIFY(m_bus.waitForReadyRead(5000));
        const QByteArray address = m_bus.readLine().trimmed();
        qputenv("DBUS_SYSTEM_BUS_ADDRESS", address);
        QDBusConnection fake = QDBusConnection::connectToBus(QString::fromLatin1(address), u"fake"_s);
        QVERIFY(fake.registerVirtualObject(u"/"_s, &m_fake, QDBusConnection::SubPath));
        QVERIFY(fake.registerService(u"org.freedesktop.timedate1"_s));
        QLocale::setDefault(m_it);
        KLocalizedString::setLanguages({u"it"_s});
    }
    void cleanupTestCase()
    {
        QDBusConnection::disconnectFromBus(u"fake"_s);
        m_bus.terminate();
        QVERIFY(m_bus.waitForFinished(5000));
    }

    void names()
    {
        QCOMPARE(NgZones::city("Europe/Rome"), u"Roma"_s);
        QCOMPARE(NgZones::city("Europe/London"), u"Londra"_s);
        QCOMPARE(NgZones::country("Europe/Rome"), u"Italia"_s);
        QCOMPARE(NgZones::country("Asia/Kolkata"), u"India"_s);
        // (an old name of the same zone)
        QCOMPARE(NgZones::country("Asia/Calcutta"), u"India"_s);
        QCOMPARE(NgZones::city("Asia/Calcutta"), NgZones::city("Asia/Kolkata"));
        QCOMPARE(NgZones::hourName("Europe/Rome").replace(u'’', u'\''), u"ora dell'Europa centrale"_s);
        QVERIFY(NgZones::city("UTC").isEmpty());
        QVERIFY(NgZones::city("Etc/GMT+3").isEmpty());
        QVERIFY(!NgZones::hourName("UTC").isEmpty());
        QCOMPARE(NgZones::hourName("Mars/Olympus"), QString());
        QCOMPARE(NgZones::offsetName(19800), u"UTC+5:30"_s);
        QCOMPARE(NgZones::offsetName(-3 * 3600), u"UTC\u22123"_s);
        QCOMPARE(NgZones::offsetName(0), u"UTC"_s);
    }

    void changes()
    {
        const QTimeZone rome("Europe/Rome");
        auto change = NgZones::changeNear(rome, utc("2026-12-23T19:00:00"));
        QCOMPARE(change.by, 3600);
        QVERIFY(!change.past);
        QCOMPARE(change.before, utc("2027-03-28T02:00:00"));
        QCOMPARE(change.after, utc("2027-03-28T03:00:00"));
        // the day itself, before, at that instant and after
        change = NgZones::changeNear(rome, utc("2026-10-24T23:30:00"));
        QCOMPARE(change.by, -3600);
        QVERIFY(!change.past);
        QCOMPARE(change.before, utc("2026-10-25T03:00:00"));
        QCOMPARE(change.after, utc("2026-10-25T02:00:00"));
        QVERIFY(NgZones::changeNear(rome, utc("2026-10-25T01:00:00")).past);
        QVERIFY(NgZones::changeNear(rome, utc("2026-10-25T22:59:59")).past);
        // (the day after: the next one)
        QCOMPARE(NgZones::changeNear(rome, utc("2026-10-25T23:00:00")).by, 3600);
        // half an hour, and none at all
        QCOMPARE(std::abs(NgZones::changeNear(QTimeZone("Australia/Lord_Howe"), utc("2026-12-23T19:00:00")).by), 1800);
        for (const char *id : {"Asia/Kolkata", "Asia/Kathmandu", "UTC", "Asia/Tokyo"}) {
            QCOMPARE(NgZones::changeNear(QTimeZone(id), utc("2026-12-23T19:00:00")).by, 0);
        }
        QCOMPARE(NgZones::changeNear(QTimeZone(), utc("2026-12-23T19:00:00")).by, 0);
    }

    void search_data()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<QString>("first");
        QTest::newRow("city") << u"londra"_s << u"Europe/London"_s;
        QTest::newRow("in English") << u"london"_s << u"Europe/London"_s;
        QTest::newRow("accents") << u"são paulo"_s << u"America/Sao_Paulo"_s;
        QTest::newRow("without accents") << u"SAO PAULO"_s << u"America/Sao_Paulo"_s;
        QTest::newRow("beginning") << u"new y"_s << u"America/New_York"_s;
        QTest::newRow("country") << u"Giappone"_s << u"Asia/Tokyo"_s;
        QTest::newRow("the most people first") << u"stati uniti"_s << u"America/New_York"_s;
        QTest::newRow("part of a country") << u"stati"_s << u"America/New_York"_s;
        QTest::newRow("country in English") << u"germany"_s << u"Europe/Berlin"_s;
        QTest::newRow("both") << u"sydney australia"_s << u"Australia/Sydney"_s;
        QTest::newRow("province") << u"Milano"_s << u"Europe/Rome"_s;
        QTest::newRow("state") << u"california"_s << u"America/Los_Angeles"_s;
        QTest::newRow("name of the hour") << u"ora del nepal"_s << u"Asia/Kathmandu"_s;
        QTest::newRow("half hours") << u"UTC+5:45"_s << u"Asia/Kathmandu"_s;
        QTest::newRow("utc") << u"utc"_s << u"UTC"_s;
        QTest::newRow("nothing") << u"xyzzy"_s << QString();
        QTest::newRow("empty") << u"  "_s << QString();
        QTest::newRow("a state of its own") << u"nevada"_s << u"America/Los_Angeles"_s;
        QTest::newRow("signs") << u"?!"_s << QString();
    }
    void search()
    {
        QFETCH(QString, text);
        QFETCH(QString, first);
        QCOMPARE(idsOf(NgZones::find(text)).value(0), first);
    }
    void searchOnce()
    {
        // (the city and the province of the same name are one)
        const auto places = NgZones::find(u"roma"_s);
        int italian = 0;
        for (const auto &place : places) {
            italian += place.name == "Roma"_L1 && place.country == "Italia"_L1;
        }
        QCOMPARE(italian, 1);
        QCOMPARE(NgZones::find(u"milano"_s).first().like, u"Roma"_s);
    }

    // of a country, one city for each hour before those that share it
    void searchHours()
    {
        const QStringList usa{u"America/New_York"_s, u"America/Chicago"_s, u"America/Denver"_s, u"America/Los_Angeles"_s, u"America/Anchorage"_s, u"America/Adak"_s, u"Pacific/Honolulu"_s};
        QCOMPARE(idsOf(NgZones::find(u"stati uniti"_s)).first(7), usa);
        QCOMPARE(idsOf(NgZones::find(u"stati"_s)).first(7), usa);
        // (the others are still there)
        const QStringList all = idsOf(NgZones::find(u"stati uniti"_s));
        QVERIFY(all.contains(u"America/Detroit"_s) && all.contains(u"America/Phoenix"_s));
    }

    void dates_data()
    {
        QTest::addColumn<QLocale>("locale");
        QTest::addColumn<QString>("text");
        QTest::addColumn<QString>("problem");
        QTest::addColumn<QDate>("date");
        const auto good = [this](const char *text, QDate date) {
            QTest::addRow("it %s", text) << m_it << QString::fromUtf8(text) << QString() << date;
        };
        const auto bad = [this](const char *text, const char *problem) {
            QTest::addRow("bad %s", text) << m_it << QString::fromUtf8(text) << QString::fromLatin1(problem) << QDate();
        };
        good("24/12/2026", {2026, 12, 24});
        good("24.12.26", {2026, 12, 24});
        good("24 12", {2026, 12, 24});
        good("24122026", {2026, 12, 24});
        good("241226", {2026, 12, 24});
        good("2026-12-24", {2026, 12, 24});
        good("24 dicembre", {2026, 12, 24});
        good("giovedì 24 dic 2026", {2026, 12, 24});
        good("29/2/2028", {2028, 2, 29});
        bad("31/2/2026", "day");
        bad("29/2/2026", "day");
        bad("12/24/2026", "unclear");
        bad("24/12/1970", "year");
        bad("24", "unclear");
        bad("domani", "unclear");
        bad("", "unclear");
        bad("1/2/3/4", "unclear");
        QTest::newRow("us") << m_us << u"12/24/2026"_s << QString() << QDate(2026, 12, 24);
        QTest::newRow("us word") << m_us << u"December 24, 2026"_s << QString() << QDate(2026, 12, 24);
        QTest::newRow("us wrong way") << m_us << u"24/12/2026"_s << u"unclear"_s << QDate();
    }
    void dates()
    {
        QFETCH(QLocale, locale);
        QFETCH(QString, text);
        const auto typed = NgByHand::date(text, QDate(2026, 12, 23), locale, locale);
        QTEST(typed.problem, "problem");
        QTEST(typed.date, "date");
    }

    // the page in one language, the dates in the way of another country
    void datesOfTwo()
    {
        const QDate today(2026, 12, 23);
        const QDate eve(2026, 12, 24);
        for (const QString &text : {u"24 dicembre"_s, u"giovedì 24 dicembre"_s, u"December 24"_s, u"12/24/2026"_s}) {
            QCOMPARE(NgByHand::date(text, today, m_us, m_it).date, eve);
        }
        QCOMPARE(NgByHand::date(u"24/12/2026"_s, today, m_us, m_it).problem, u"unclear"_s);
        QCOMPARE(NgByHand::date(u"24 dicembre"_s, today, m_us, m_us).problem, u"unclear"_s);
        // where the year comes first: a month by its name, and the year last all the same
        const QLocale swedish(u"sv_SE"_s);
        for (const QString &text : {u"24 dicembre 2026"_s, u"dicembre 24 2026"_s, u"24 december 2026"_s, u"2026 dicembre 24"_s, u"24/12/2026"_s, u"2026-12-24"_s}) {
            QCOMPARE(NgByHand::date(text, today, swedish, m_it).date, eve);
        }
    }

    void times_data()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<QTime>("time");
        QTest::newRow("colon") << u"21:07"_s << QTime(21, 7);
        QTest::newRow("point") << u"9.30"_s << QTime(9, 30);
        QTest::newRow("together") << u"2107"_s << QTime(21, 7);
        QTest::newRow("three") << u"907"_s << QTime(9, 7);
        QTest::newRow("hour") << u"9"_s << QTime(9, 0);
        QTest::newRow("pm") << u"9:07 PM"_s << QTime(21, 7);
        QTest::newRow("p.m.") << u"9 p.m."_s << QTime(21, 0);
        QTest::newRow("midnight") << u"12:00 am"_s << QTime(0, 0);
        QTest::newRow("noon") << u"12 pm"_s << QTime(12, 0);
        QTest::newRow("24") << u"24:00"_s << QTime();
        QTest::newRow("60") << u"21:60"_s << QTime();
        QTest::newRow("21 pm") << u"21 pm"_s << QTime();
        QTest::newRow("words") << u"tardi"_s << QTime();
        QTest::newRow("empty") << QString() << QTime();
    }
    void times()
    {
        QFETCH(QString, text);
        QFETCH(QTime, time);
        const auto typed = NgByHand::time(text, m_us);
        QCOMPARE(typed.time, time);
        QCOMPARE(typed.problem.isEmpty(), time.isValid());
    }

    void shownIsTyped()
    {
        for (const QLocale &locale : {m_it, m_us, QLocale(u"en_GB"_s), QLocale(u"sv_SE"_s), QLocale(u"de_DE"_s)}) {
            const QDate date(2026, 3, 2);
            QCOMPARE(NgByHand::date(NgByHand::shown(date, locale), date, locale, locale).date, date);
            for (const QTime time : {QTime(0, 5), QTime(12, 0), QTime(21, 7)}) {
                QCOMPARE(NgByHand::time(NgByHand::shown(time, locale), locale).time, time);
            }
        }
    }

    void moves()
    {
        const QTimeZone rome("Europe/Rome");
        const QDateTime now = utc("2026-12-23T20:07:23");
        auto move = NgByHand::move({}, QTime(21, 12), now, rome);
        QCOMPARE(move.milliseconds, (4 * 60 + 37) * 1000);
        QCOMPARE(move.wallSeconds, 4 * 60 + 37);
        // the date alone: the hour goes on as it is
        move = NgByHand::move(QDate(2026, 12, 22), {}, now, rome);
        QCOMPARE(move.milliseconds, -86400 * 1000);
        // across a change of the clocks the wall and the time that goes by are not the same
        move = NgByHand::move(QDate(2027, 4, 1), {}, now, rome);
        QCOMPARE(move.wallSeconds, qint64(99) * 86400);
        QCOMPARE(move.milliseconds, (qint64(99) * 86400 - 3600) * 1000);
        QCOMPARE(NgByHand::move(QDate(2027, 3, 28), QTime(2, 30), now, rome).problem, u"skipped"_s);
        // the hour that comes twice: the nearer one
        QCOMPARE(NgByHand::move({}, QTime(2, 30), utc("2026-10-25T01:20:00"), rome).milliseconds, 10 * 60 * 1000);
        QCOMPARE(NgByHand::move({}, QTime(2, 30), utc("2026-10-25T00:20:00"), rome).milliseconds, 10 * 60 * 1000);
    }

    // what is asked about is real time, and only that very step may be sent
    void farMoves()
    {
        const QTimeZone rome("Europe/Rome");
        // the same hour of the day after, the night the clocks go back: a day on the wall, and an hour more
        const QDateTime now = utc("2026-10-24T18:00:00");
        const auto back = NgByHand::move(QDate(2026, 10, 25), QTime(20, 0), now, rome);
        QCOMPARE(back.wallSeconds, 86400);
        QCOMPARE(back.milliseconds, 25 * 3600 * 1000);
        QVERIFY(NgByHand::isFar(back));
        // and when they go forward, an hour less
        const auto forward = NgByHand::move(QDate(2027, 3, 28), QTime(20, 30), utc("2027-03-27T19:00:00"), rome);
        QVERIFY(forward.wallSeconds > 86400);
        QVERIFY(!NgByHand::isFar(forward));
        QVERIFY(!NgByHand::isFar(NgByHand::move(QDate(2026, 12, 24), {}, utc("2026-12-23T19:00:00"), rome)));
        QVERIFY(NgByHand::isFar(NgByHand::move(QDate(2026, 12, 20), {}, utc("2026-12-23T19:00:00"), rome)));

        // a minute to answer: towards an hour that was typed there is a minute less, a date alone is as far as before
        const QDateTime then = now.addSecs(60);
        const auto typed = NgByHand::move(QDate(2026, 10, 25), QTime(20, 0), then, rome);
        QVERIFY(NgByHand::isSame(back, typed, 60000, true));
        QVERIFY(!NgByHand::isSame(back, typed, 0, true));
        const auto date = NgByHand::move(QDate(2026, 12, 20), {}, now, rome);
        QVERIFY(NgByHand::isSame(date, NgByHand::move(QDate(2026, 12, 20), {}, then, rome), 60000, false));
        // the city or the clock changed meanwhile: it is another step
        QVERIFY(!NgByHand::isSame(back, NgByHand::move(QDate(2026, 10, 25), QTime(20, 0), then, QTimeZone("Asia/Tokyo")), 60000, true));
        QVERIFY(!NgByHand::isSame(back, NgByHand::move(QDate(2026, 10, 25), QTime(20, 0), then.addSecs(-3600), rome), 60000, true));
    }

    // an hour alone is the nearest one; with its date it is that one
    void movesAroundMidnight()
    {
        const QTimeZone rome("Europe/Rome");
        auto move = NgByHand::move({}, QTime(0, 2), utc("2026-12-23T22:58:00"), rome);
        QCOMPARE(move.wallSeconds, 4 * 60);
        QCOMPARE(move.wall, utc("2026-12-24T00:02:00"));
        move = NgByHand::move({}, QTime(23, 58), utc("2026-12-23T23:02:00"), rome);
        QCOMPARE(move.wallSeconds, -4 * 60);
        QCOMPARE(move.wall, utc("2026-12-23T23:58:00"));
        move = NgByHand::move(QDate(2026, 12, 23), QTime(0, 2), utc("2026-12-23T22:58:00"), rome);
        QCOMPARE(move.wallSeconds, -(23 * 60 + 56) * 60);
        // half a day is today's, on both sides
        QCOMPARE(NgByHand::move({}, QTime(0, 0), utc("2026-12-23T11:00:00"), rome).wallSeconds, -12 * 3600);
        QCOMPARE(NgByHand::move({}, QTime(12, 0), utc("2026-12-22T23:00:00"), rome).wallSeconds, 12 * 3600);
        // the night the clocks go forward: over the hour that is not there
        move = NgByHand::move({}, QTime(3, 5), utc("2027-03-28T00:55:00"), rome);
        QCOMPARE(move.milliseconds, 10 * 60 * 1000);
    }

    void service()
    {
        TimeService service;
        QSignalSpy done(&service, &TimeService::done);
        QCOMPARE(service.reach(), u"asking"_s);
        service.refresh();
        QTRY_COMPARE(service.reach(), u"here"_s);
        QCOMPARE(service.state().zone, QByteArray("Europe/Rome"));
        QVERIFY(service.state().ntp && !service.state().synchronized);

        service.setZone("Asia/Tokyo");
        QTRY_COMPARE(done.size(), 1);
        QCOMPARE(done.takeFirst().first().toString(), QString());
        // (when it says "done", what it knows is new already)
        QCOMPARE(service.state().zone, QByteArray("Asia/Tokyo"));
        QCOMPARE(m_fake.calls.last().arguments(), (QVariantList{u"Asia/Tokyo"_s, true}));

        service.moveClock(-1500);
        QTRY_COMPARE(done.size(), 1);
        done.clear();
        QCOMPARE(m_fake.calls.last().arguments(), (QVariantList{qlonglong(-1500000), true, true}));

        for (const auto &[error, why] : {std::pair(u"org.freedesktop.DBus.Error.AccessDenied"_s, u"refused"_s),
                                         std::pair(u"org.freedesktop.DBus.Error.InteractiveAuthorizationRequired"_s, u"agent"_s),
                                         std::pair(u"org.freedesktop.timedate1.AutomaticTimeSyncEnabled"_s, u"auto"_s),
                                         std::pair(u"org.freedesktop.DBus.Error.NoReply"_s, u"gone"_s),
                                         std::pair(u"org.freedesktop.DBus.Error.InvalidArgs"_s, u"failed"_s)}) {
            m_fake.error = error;
            service.setNtp(false);
            QTRY_COMPARE(done.size(), 1);
            QCOMPARE(done.takeFirst().first().toString(), why);
            QVERIFY(service.state().ntp);
        }
        m_fake.error.clear();
    }

    void regions()
    {
        qunsetenv("LC_ALL");
        qputenv("LC_TIME", "it_IT.UTF-8");
        put(u"plasma-localerc"_s, "[Formats]\nLANG=it_IT.UTF-8\n");
        QCOMPARE(NgWritten::region().now, u"it_IT"_s);
        QCOMPARE(NgWritten::region().later, QString());
        put(u"plasma-localerc"_s, "[Formats]\nLANG=it_IT.UTF-8\nLC_TIME=en_US.UTF-8\n");
        QCOMPARE(NgWritten::region().later, u"en_US"_s);
        QCOMPARE(NgWritten::regionName(u"en_US"_s), u"Stati Uniti"_s);
        QCOMPARE(NgWritten::regionName(u"C"_s), QString());
    }

    void panel()
    {
        QVERIFY(!NgWritten::panelClock().there);
        put(u"plasma-org.kde.plasma.desktop-appletsrc"_s,
            "[Containments][2][Applets][23]\nplugin=org.kde.plasma.digitalclock\n\n"
            "[Containments][2][Applets][23][Configuration][Appearance]\nselectedTimeZones=Local,Asia/Tokyo,America/New_York\nuse24hFormat=0\n");
        const auto clock = NgWritten::panelClock();
        QVERIFY(clock.there);
        QCOMPARE(clock.cities, (QByteArrayList{"Asia/Tokyo", "America/New_York"}));
        QCOMPARE(clock.hours, 12);
        put(u"plasma-org.kde.plasma.desktop-appletsrc"_s, "[Containments][2][Applets][23]\nplugin=org.kde.plasma.digitalclock\n");
        QVERIFY(NgWritten::panelClock().there);
        QVERIFY(NgWritten::panelClock().cities.isEmpty());
        QCOMPARE(NgWritten::panelClock().hours, 0);
    }
};

QTEST_GUILESS_MAIN(ClockTest)
#include "clocktest.moc"
