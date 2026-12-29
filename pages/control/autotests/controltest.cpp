/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The checks and the plain words of the page "Check-up", on scratch folders and a private bus that stands for both the
// session's and the system's: the computer's own are never asked.
#include "checks.h"
#include "names.h"

#include <QColor>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusVariant>
#include <QDBusVirtualObject>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QLocale>
#include <QProcess>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace NgHistory;

// answers for UPower and systemd, or does not
class Fake : public QDBusVirtualObject
{
public:
    QHash<QString, QString> units; // "firewalld ActiveState" → "active"
    double capacity = 0; // (0: UPower does not answer about its devices)
    bool deaf = false;
    QVariantMap clock;

    QString introspect(const QString &) const override
    {
        return {};
    }
    bool handleMessage(const QDBusMessage &message, const QDBusConnection &connection) override
    {
        if (message.member() == "EnumerateDevices"_L1) {
            return connection.send(message.createReply(QVariant::fromValue(QList<QDBusObjectPath>{QDBusObjectPath(u"/d0"_s), QDBusObjectPath(u"/d1"_s)})));
        }
        if (message.member() == "GetAll"_L1 && message.path() == "/org/freedesktop/timedate1"_L1) {
            return connection.send(clock.isEmpty() ? message.createErrorReply(QDBusError::Failed, u"no"_s) : message.createReply(clock));
        }
        if (message.member() == "GetAll"_L1 && message.path().startsWith("/d"_L1)) {
            if (capacity <= 0) {
                return true; // (taken, and never answered)
            }
            // (the second one is a mouse's)
            const bool own = message.path() == "/d0"_L1;
            return connection.send(message.createReply(QVariantMap{{u"Type"_s, own ? 2u : 5u}, {u"PowerSupply"_s, own}, {u"IsPresent"_s, true}, {u"Capacity"_s, own ? capacity : 10.0}}));
        }
        if (message.member() == "Get"_L1 && !deaf) {
            const QString unit = message.path().section(u'/', -1).remove(u"_2eservice"_s);
            const QString property = message.arguments().at(1).toString();
            const QString state = units.value(unit + u' ' + property, property == "LoadState"_L1 ? u"not-found"_s : u"inactive"_s);
            return connection.send(message.createReply(QVariant::fromValue(QDBusVariant(state))));
        }
        return connection.send(message.createErrorReply(QDBusError::Failed, u"no"_s));
    }
};

class ControlTest : public QObject
{
    Q_OBJECT

    QTemporaryDir m_dir;
    QProcess m_bus;
    Fake m_fake;

    static Value value(const QString &raw)
    {
        return {true, {}, raw};
    }
    static QVariantMap words(const QString &file, const QString &group, const QString &key, const Value &before, const Value &after)
    {
        return NgNames::describe({file, group, key, before, after});
    }
    static QString to(const QString &file, const QString &group, const QString &key, const QString &raw)
    {
        return words(file, group, key, Value(), value(raw))[u"to"_s].toString();
    }
    void put(const QString &path, const QByteArray &data)
    {
        const QString whole = m_dir.path() + u'/' + path;
        QVERIFY(QDir().mkpath(QFileInfo(whole).path()));
        QFile file(whole);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(data);
    }
    // the facts, how long the asking kept us, and how long the answer took
    QVariantMap read(qint64 *asking = nullptr, qint64 *all = nullptr)
    {
        QVariantMap facts;
        bool done = false;
        QElapsedTimer timer;
        timer.start();
        NgChecks::read(this, [&](const QVariantMap &found) {
            facts = found;
            done = true;
        });
        if (asking) {
            *asking = timer.elapsed();
        }
        [&] {
            QTRY_VERIFY_WITH_TIMEOUT(done, 6000);
        }();
        if (all) {
            *all = timer.elapsed();
        }
        return facts;
    }

private Q_SLOTS:
    void initTestCase()
    {
        put(u"bus.conf"_s,
            "<!DOCTYPE busconfig PUBLIC \"-//freedesktop//DTD D-Bus Bus Configuration 1.0//EN\" \"http://www.freedesktop.org/standards/dbus/1.0/busconfig.dtd\">\n"
            "<busconfig><type>session</type><listen>unix:dir=" + m_dir.path().toUtf8() + "</listen><auth>EXTERNAL</auth><policy context=\"default\">"
            "<allow send_destination=\"*\" eavesdrop=\"true\"/><allow eavesdrop=\"true\"/><allow own=\"*\"/></policy></busconfig>\n");
        m_bus.start(u"dbus-daemon"_s, {u"--config-file="_s + m_dir.path() + u"/bus.conf"_s, u"--print-address"_s, u"--nofork"_s});
        QVERIFY(m_bus.waitForReadyRead(5000));
        const QByteArray address = m_bus.readLine().trimmed();
        qputenv("DBUS_SESSION_BUS_ADDRESS", address);
        qputenv("DBUS_SYSTEM_BUS_ADDRESS", address);
        qputenv("XDG_CONFIG_HOME", QFile::encodeName(m_dir.path() + u"/config"_s));
        qputenv("XDG_DATA_HOME", QFile::encodeName(m_dir.path() + u"/data"_s));
        QDBusConnection fake = QDBusConnection::connectToBus(QString::fromLatin1(address), u"fake"_s);
        QVERIFY(fake.registerVirtualObject(u"/"_s, &m_fake, QDBusConnection::SubPath));
        QVERIFY(fake.registerService(u"org.freedesktop.UPower"_s));
        QVERIFY(fake.registerService(u"org.freedesktop.systemd1"_s));
        QVERIFY(fake.registerService(u"org.freedesktop.timedate1"_s));
        QLocale::setDefault(QLocale(u"it_IT"_s));
    }
    void cleanupTestCase()
    {
        QDBusConnection::disconnectFromBus(u"fake"_s);
        m_bus.terminate();
        QVERIFY(m_bus.waitForFinished(5000));
    }

    // "off" is said only when firewalld is there and stopped, and nothing else is at work
    void firewall()
    {
        m_fake.capacity = 90;
        m_fake.units = {};
        QVERIFY(!read().contains(u"firewall"_s)); // (not installed)
        m_fake.units = {{u"firewalld LoadState"_s, u"loaded"_s}};
        QCOMPARE(read()[u"firewall"_s].toMap()[u"ok"_s], QVariant(false));
        m_fake.units.insert(u"ufw ActiveState"_s, u"active"_s);
        QVERIFY(!read().contains(u"firewall"_s));
        m_fake.units = {{u"firewalld LoadState"_s, u"loaded"_s}, {u"nftables ActiveState"_s, u"active"_s}};
        QVERIFY(!read().contains(u"firewall"_s));
        m_fake.units = {{u"firewalld LoadState"_s, u"loaded"_s}, {u"firewalld ActiveState"_s, u"active"_s}};
        QCOMPARE(read()[u"firewall"_s].toMap()[u"ok"_s], QVariant(true));
        m_fake.deaf = true;
        QVERIFY(!read().contains(u"firewall"_s)); // (cannot be read: not "off")
        m_fake.deaf = false;
    }

    void battery()
    {
        m_fake.capacity = 79;
        QCOMPARE(read()[u"battery"_s].toMap(), (QVariantMap{{u"capacity"_s, 79}, {u"ok"_s, false}}));
        m_fake.capacity = 80;
        QCOMPARE(read()[u"battery"_s].toMap()[u"ok"_s], QVariant(true));
    }

    // whether the time is set by itself; nothing is said if it cannot be, or cannot be read
    void clock()
    {
        QVERIFY(!read().contains(u"clock"_s));
        m_fake.clock = {{u"CanNTP"_s, false}, {u"NTP"_s, false}};
        QVERIFY(!read().contains(u"clock"_s));
        m_fake.clock = {{u"CanNTP"_s, true}, {u"NTP"_s, false}};
        QCOMPARE(read()[u"clock"_s].toMap()[u"ok"_s], QVariant(false));
        m_fake.clock[u"NTP"_s] = true;
        QCOMPARE(read()[u"clock"_s].toMap()[u"ok"_s], QVariant(true));
        m_fake.clock.clear();
    }

    // a service that hangs keeps nobody waiting, and the rest is told all the same
    void hangingService()
    {
        m_fake.capacity = 0;
        qint64 asking = 0;
        qint64 all = 0;
        const QVariantMap facts = read(&asking, &all);
        QVERIFY2(asking < 300, qPrintable(QString::number(asking)));
        QVERIFY2(all >= 1400 && all < 3500, qPrintable(QString::number(all)));
        QVERIFY(!facts.contains(u"battery"_s));
        QVERIFY(facts.contains(u"disk"_s));
    }

    // the one who asked goes away meanwhile: it is not called
    void askerGone()
    {
        m_fake.capacity = 0;
        bool called = false;
        auto *asker = new QObject;
        NgChecks::read(asker, [&called](const QVariantMap &) {
            called = true;
        });
        delete asker;
        QTest::qWait(1800);
        QVERIFY(!called);
        m_fake.capacity = 90;
    }

    void screenLock()
    {
        put(u"config/kscreenlockerrc"_s, "[Daemon]\nAutolock=false\nTimeout=0\n");
        const QVariantMap before = read()[u"lock"_s].toMap();
        if (before.isEmpty()) {
            QSKIP("no Plasma here");
        }
        QCOMPARE(before[u"ok"_s], QVariant(false));
        QVERIFY(NgChecks::turnOnScreenLock());
        const QVariantMap after = read()[u"lock"_s].toMap();
        QCOMPARE(after[u"ok"_s], QVariant(true));
        QCOMPARE(after[u"minutes"_s].toDouble(), 5.0);
        put(u"config/kscreenlockerrc"_s, "[Daemon]\nAutolock=true\nRequirePassword=false\n");
        const QVariantMap open = read()[u"lock"_s].toMap();
        QCOMPARE(open[u"ok"_s], QVariant(false));
        QCOMPARE(open[u"on"_s], QVariant(true));
        put(u"config/kscreenlockerrc"_s, "[Daemon]\nLockGrace=-1\n");
        QCOMPARE(read()[u"lock"_s].toMap()[u"ok"_s], QVariant(false));
    }

    void plainWords_data()
    {
        QTest::addColumn<QString>("file");
        QTest::addColumn<QString>("group");
        QTest::addColumn<QString>("key");
        QTest::addColumn<QString>("raw");
        QTest::addColumn<QString>("shown");
        const auto row = [](const char *file, const char *group, const char *key, const char *raw, const char *shown) {
            QTest::addRow("%s=%s", key, raw) << QString::fromUtf8(file) << QString::fromUtf8(group) << QString::fromUtf8(key) << QString::fromUtf8(raw) << QString::fromUtf8(shown);
        };
        row("plasmanotifyrc", "Notifications", "PopupPosition", "TopRight", "in alto a destra");
        row("kwinrc", "org.kde.kdecoration2", "ButtonsOnRight", "IAX", "riduci, ingrandisci, chiudi");
        row("kwinrc", "org.kde.kdecoration2", "ButtonsOnRight", "I?X", ""); // (a letter we do not know: not said by halves)
        row("kwinrc", "Effect-colorblindnesscorrection", "Mode", "1", "il verde");
        row("kaccessrc", "Keyboard", "SlowKeysDelay", "1500", "1,5 secondi");
        row("kdeglobals", "General", "XftHintStyle", "hintslight", "leggera");
        row("plasma-localerc", "Formats", "LANG", "en_US.UTF-8", "United States (American English)");
        row("plasma-localerc", "Formats", "LC_TIME", "en_US.UTF-8", "United States (American English)");
        row("kdeglobals", "KDE", "AnimationDurationFactor", "0.5", "0,5 volte quella normale");
        row("kdeglobals", "KDE", "contrast", "7", "7 su 10");
        row("kdeglobals", "General", "AccentColor", "61,174,233", "azzurro");
        row("kdeglobals", "Icons", "Theme", "prova-scura", "Prova scura");
        row("kdeglobals", "Icons", "Theme", "tolta", "tolta"); // (not installed: its id)
        row("powerdevilrc", "AC\x1d" "Display", "TurnOffDisplayIdleTimeoutSec", "-1", "mai");
        row("powerdevilrc", "AC\x1d" "Display", "TurnOffDisplayIdleTimeoutSec", "90", "1,5 minuti");
        row("kcminputrc", "Libinput\x1d" "1\x1d" "2\x1d" "Mouse", "PointerAcceleration", "0.4", "0,4");
        row("kscreenlockerrc", "Daemon", "RequirePassword", "false", "no");
        row("krunnerrc", "General", "historyBehavior", "Disabled", "non ricordate");
        row("ksplashrc", "KSplash", "Theme", "../../x", "../../x");
    }
    void plainWords()
    {
        QFETCH(QString, file);
        QFETCH(QString, group);
        QFETCH(QString, key);
        QFETCH(QString, raw);
        QFETCH(QString, shown);
        put(u"data/icons/prova-scura/index.theme"_s, "[Icon Theme]\nName=Dark test\nName[it]=Prova scura\n");
        QCOMPARE(to(file, group, key, raw), shown);
        QCOMPARE(words(file, group, key, Value(), value(raw)).contains(u"many"_s), shown.isEmpty());
    }

    // "plugged in" says something only where there is a battery too
    void pluggedIn()
    {
        const NgHistory::Change change{u"powerdevilrc"_s, u"AC\x1d" "Display"_s, u"TurnOffDisplayIdleTimeoutSec"_s, value(u"600"_s), value(u"1800"_s)};
        const QString laptop = NgNames::describe(change, true)[u"title"_s].toString();
        const QString desktop = NgNames::describe(change, false)[u"title"_s].toString();
        QCOMPARE(laptop, QString(desktop + u" (collegato)"_s));
        QVERIFY(!desktop.isEmpty() && !desktop.contains(u'('));
        // (one of a computer that had a battery, or of a profile copied from it)
        const NgHistory::Change other{u"powerdevilrc"_s, u"Battery\x1d" "Display"_s, u"TurnOffDisplayIdleTimeoutSec"_s, value(u"600"_s), value(u"1800"_s)};
        QCOMPARE(NgNames::describe(other, false)[u"title"_s].toString(), QString(desktop + u" (a batteria)"_s));
    }

    void whoseNotifications()
    {
        const auto title = [this](const QString &app) {
            return words(u"plasmanotifyrc"_s, u"Applications\x1d"_s + app, u"ShowPopups"_s, Value(), value(u"false"_s))[u"title"_s].toString();
        };
        QCOMPARE(title(u"@other"_s), u"Notifiche di tutte le altre app, mostrate sullo schermo"_s);
        QCOMPARE(title(u"gone"_s), u"Notifiche di gone, mostrate sullo schermo"_s);
    }

    void deviceAndColour()
    {
        const QVariantMap mouse = words(u"kcminputrc"_s, u"Libinput\x1d" "1133\x1d" "16500\x1d" "Logitech G305"_s, u"PointerAcceleration"_s, Value(), value(u"0.4"_s));
        QCOMPARE(mouse[u"title"_s].toString(), u"Velocità del puntatore (Logitech G305)"_s);
        QCOMPARE(mouse[u"page"_s].toString(), u"kcm_ngpointer"_s);
        // (ours turns a mouse on, KDE's turns it off too; a TrackPoint has its switch on ours)
        const QVariantMap mouseOff = words(u"kcminputrc"_s, u"Libinput\x1d" "1133\x1d" "16500\x1d" "Logitech G305"_s, u"Enabled"_s, Value(), value(u"false"_s));
        QCOMPARE(mouseOff[u"page"_s].toString(), u"kcm_mouse"_s);
        const QVariantMap mouseOn = words(u"kcminputrc"_s, u"Libinput\x1d" "1133\x1d" "16500\x1d" "Logitech G305"_s, u"Enabled"_s, value(u"false"_s), value(u"true"_s));
        QCOMPARE(mouseOn[u"page"_s].toString(), u"kcm_ngpointer"_s);
        const QVariantMap stickOff = words(u"kcminputrc"_s, u"Libinput\x1d" "2\x1d" "10\x1d" "TPPS/2 Elan TrackPoint"_s, u"Enabled"_s, Value(), value(u"false"_s));
        QCOMPARE(stickOff[u"page"_s].toString(), u"kcm_ngpointer"_s);
        const QVariantMap areas = words(u"kcminputrc"_s, u"Libinput\x1d" "2\x1d" "7\x1d" "Synaptics TouchPad"_s, u"ClickMethod"_s, Value(), value(u"2"_s));
        QCOMPARE(areas[u"page"_s].toString(), u"kcm_touchpad"_s);
        // (the left hand: on our page for a mouse or a TrackPoint, on KDE's for a touchpad)
        const QVariantMap stick = words(u"kcminputrc"_s, u"Libinput\x1d" "2\x1d" "10\x1d" "TPPS/2 Elan TrackPoint"_s, u"LeftHanded"_s, Value(), value(u"true"_s));
        QCOMPARE(stick[u"page"_s].toString(), u"kcm_ngpointer"_s);
        const QVariantMap pad = words(u"kcminputrc"_s, u"Libinput\x1d" "2\x1d" "7\x1d" "Synaptics TouchPad"_s, u"LeftHanded"_s, Value(), value(u"true"_s));
        QCOMPARE(pad[u"page"_s].toString(), u"kcm_touchpad"_s);
        const QVariantMap accent = words(u"kdeglobals"_s, u"General"_s, u"AccentColor"_s, Value(), value(u"61,174,233"_s));
        QCOMPARE(accent[u"toColour"_s].value<QColor>(), QColor(61, 174, 233));
        QVERIFY(!accent.contains(u"fromColour"_s));
        QCOMPARE(accent[u"page"_s].toString(), u"kcm_nglook"_s);
        // (KDE writes this key with a small letter)
        const QVariantMap wallpaper = words(u"kdeglobals"_s, u"General"_s, u"accentColorFromWallpaper"_s, Value(), value(u"true"_s));
        QCOMPARE(wallpaper[u"title"_s].toString(), u"Colore principale preso dallo sfondo"_s);
        QCOMPARE(wallpaper[u"to"_s].toString(), u"sì"_s);
    }

    // (what the page "Screens" writes in KDE's files)
    void ofTheScreens()
    {
        QCOMPARE(words(u"kwinrc"_s, u"Compositing"_s, u"AllowTearing"_s, Value(), value(u"false"_s))[u"page"_s].toString(), u"kcm_ngscreens"_s);
        QCOMPARE(words(u"kdeglobals"_s, u"KScreen"_s, u"XwaylandClientsScale"_s, Value(), value(u"false"_s))[u"page"_s].toString(), u"kcm_ngscreens"_s);
    }

    // (the same effect has corners, on our page, and things of its own, on KDE's)
    void cornersOfAnEffect()
    {
        const auto its = [this](const QString &key) {
            return words(u"kwinrc"_s, u"Effect-overview"_s, key, Value(), value(u"3"_s));
        };
        QCOMPARE(its(u"BorderActivate"_s)[u"page"_s].toString(), u"kcm_ngwindows"_s);
        QCOMPARE(its(u"GridBorderActivate"_s)[u"title"_s].toString(), u"Angoli e bordi dello schermo"_s);
        QCOMPARE(its(u"IgnoreMinimized"_s)[u"page"_s].toString(), u"kcm_kwin_effects"_s);
        QVERIFY(its(u"IgnoreMinimized"_s)[u"title"_s].toString().contains("IgnoreMinimized"_L1));
    }

    // nothing a file holds can make an entry pages long, or is turned into something else
    void longAndMarkedUp()
    {
        const QVariantMap longOne = words(u"krunnerrc"_s, u"Plugins"_s, u"favorite"_s, value(u"a\\nb"_s), value(QString(6000, u'x')));
        QCOMPARE(longOne[u"to"_s].toString().size(), 80);
        QVERIFY(longOne[u"to"_s].toString().endsWith(u'…'));
        QCOMPARE(longOne[u"from"_s].toString(), u"a b"_s);
        QString faces;
        for (int i = 0; i < 100; ++i) {
            faces += u"🎨"_s;
        }
        for (const QString &text : {faces, QString(u'x' + faces)}) {
            QVERIFY(to(u"krunnerrc"_s, u"Plugins"_s, u"favorite"_s, text).isValidUtf16()); // (not cut in the middle of a character)
        }
        const QString marked = u"<h1>Ciao</h1>"_s;
        QCOMPARE(to(u"krunnerrc"_s, u"General"_s, u"markup"_s, marked), marked);
        QVERIFY(words(u"krunnerrc"_s, QString(500, u'g'), QString(500, u'k'), Value(), value(marked))[u"title"_s].toString().size() <= 80);
    }
};

QTEST_GUILESS_MAIN(ControlTest)
#include "controltest.moc"
