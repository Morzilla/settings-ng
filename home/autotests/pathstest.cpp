/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The logic of the guided paths: the second screen on configurations made here (no screen is touched), the battery on
// a scratch folder and a private bus with a stand-in for PowerDevil and UPower, the headphones' small module.
#include "batterysaver.h"
#include "secondscreen.h"

#include <KConfig>
#include <KConfigGroup>
#include <KScreen/Mode>
#include <KScreen/Output>
#include <KScreen/Screen>

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusVariant>
#include <QDBusVirtualObject>
#include <QDir>
#include <QFile>
#include <QJSEngine>
#include <QProcess>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

namespace
{
KScreen::OutputPtr output(int id, const QString &name, const QSize &size, const QPoint &pos, bool enabled, int priority, KScreen::Output::Type type = KScreen::Output::HDMI)
{
    const KScreen::ModePtr mode(new KScreen::Mode);
    mode->setId(u"m%1"_s.arg(id));
    mode->setSize(size);
    mode->setRefreshRate(60);
    const KScreen::OutputPtr out(new KScreen::Output);
    out->setId(id);
    out->setName(name);
    out->setType(type);
    out->setConnected(true);
    out->setCapabilities(KScreen::Output::Capability::Disable);
    out->setModes({{mode->id(), mode}});
    out->setPreferredModes({mode->id()});
    if (enabled) {
        out->setCurrentModeId(mode->id());
    }
    out->setPos(pos);
    out->setPriority(priority);
    out->setEnabled(enabled);
    return out;
}

KScreen::ConfigPtr desk(const QList<KScreen::OutputPtr> &outputs)
{
    const KScreen::ConfigPtr config(new KScreen::Config);
    const KScreen::ScreenPtr screen(new KScreen::Screen);
    screen->setMaxSize({16000, 16000});
    screen->setMaxActiveOutputsCount(8);
    config->setScreen(screen);
    for (const auto &out : outputs) {
        config->addOutput(out);
    }
    return config;
}

// a laptop at 125 % with a television plugged in and off
KScreen::ConfigPtr laptop()
{
    const auto panel = output(1, u"eDP-1"_s, {1920, 1200}, {0, 0}, true, 1, KScreen::Output::Panel);
    panel->setScale(1.25);
    return desk({panel, output(2, u"HDMI-A-1"_s, {3840, 2160}, {0, 0}, false, 0)});
}

KScreen::OutputPtr named(const KScreen::ConfigPtr &config, const QString &name)
{
    for (const auto &out : config->outputs()) {
        if (out->name() == name) {
            return out;
        }
    }
    return {};
}

// all that must come back, in words
QString stateOf(const KScreen::ConfigPtr &config)
{
    QStringList all;
    for (const auto &out : config->outputs()) {
        if (!out->isConnected()) {
            continue;
        }
        const auto source = out->replicationSource() ? config->output(out->replicationSource())->name() : u"-"_s;
        all << (out->isEnabled() ? u"%1 %2 %3,%4 x%5 p%6 =%7"_s.arg(out->name(), out->currentModeId()).arg(out->pos().x()).arg(out->pos().y()).arg(out->scale()).arg(out->priority()).arg(source)
                                 : QString(out->name() + u" off"_s));
    }
    all.sort();
    return all.join(u"; "_s);
}

// the path with a desk of its own in place of the screens
class Desk : public SecondScreen
{
public:
    KScreen::ConfigPtr real = laptop();
    QString refuse;
    QStringList detached;
    QString guarded;
    QStringList guardArguments;
    bool answers = true;

    Desk()
    {
        m_timer.setInterval(10);
        readScreens();
    }
    void readScreens() override
    {
        screensRead(real->clone(), {});
    }
    void applyScreens(const KScreen::ConfigPtr &config) override
    {
        if (refuse.isEmpty()) {
            real = config->clone();
        }
        if (answers) {
            screensApplied(std::exchange(refuse, {}));
        }
    }
    void restoreDetached(const QStringList &arguments) override
    {
        detached = arguments;
    }
    void startGuard(qint64, const QString &mark, const QStringList &arguments) override
    {
        QFile file(mark);
        QVERIFY(file.open(QIODevice::WriteOnly));
        guarded = mark;
        guardArguments = arguments;
    }
    void pull(const QString &name)
    {
        // (as KWin does: the screen that is left is turned on)
        named(real, name)->setConnected(false);
        named(real, name)->setEnabled(false);
        readScreens();
    }
    void plug(const KScreen::ConfigPtr &remembered)
    {
        // (as KWin does: what was set last for these screens together)
        real = remembered->clone();
        readScreens();
    }
};

// the ones that are on, in words: "name x,y priority"
QString placesOf(const KScreen::ConfigPtr &config)
{
    QStringList all;
    for (const auto &out : config->outputs()) {
        if (out->isEnabled()) {
            all << u"%1 %2,%3 p%4"_s.arg(out->name()).arg(out->pos().x()).arg(out->pos().y()).arg(out->priority());
        }
    }
    all.sort();
    return all.join(u"; "_s);
}

// the guard as it is, without touching the screens
class Guard : public SecondScreen
{
public:
    using SecondScreen::startGuard;
};

// PowerDevil, its screen brightness and UPower, as far as the path needs them
class FakePower : public QDBusVirtualObject
{
public:
    QString config;
    bool deaf = false;
    bool battery = true;
    uint state = 2;
    QString profile = u"balanced"_s;
    int brightness = 8000;
    QStringList calls;

    QString introspect(const QString &) const override
    {
        return {};
    }
    QString set(const QString &group, const QString &key) const
    {
        return KConfig(config, KConfig::SimpleConfig).group(state == 2 ? u"Battery"_s : u"AC"_s).group(group).readEntry(key, QString());
    }
    // as PowerDevil, now and when the plug goes in or out: what has a value is applied, the rest stays where it is
    void load()
    {
        const QString wanted = set(u"Performance"_s, u"PowerProfile"_s);
        profile = wanted.isEmpty() ? profile : wanted;
        if (set(u"Display"_s, u"UseProfileSpecificDisplayBrightness"_s) == "true"_L1) {
            brightness = set(u"Display"_s, u"DisplayBrightness"_s).toInt() * 100;
        }
    }
    bool handleMessage(const QDBusMessage &message, const QDBusConnection &bus) override
    {
        const QString member = message.member();
        const QString path = message.path();
        const auto answer = [&](const QVariant &value) {
            return bus.send(message.createReply(value));
        };
        if (path.startsWith("/org/kde/Solid"_L1) && deaf) {
            return bus.send(message.createErrorReply(QDBusError::ServiceUnknown, u"no"_s));
        }
        if (path == "/org/freedesktop/UPower/devices/DisplayDevice"_L1) {
            return answer(QVariantMap{{u"Type"_s, battery ? 2u : 0u}, {u"IsPresent"_s, battery}, {u"Percentage"_s, 63.0}, {u"State"_s, state}, {u"EnergyRate"_s, 8.4}, {u"TimeToEmpty"_s, qlonglong(state == 2 ? 9000 : 0)}});
        }
        if (member == "refreshStatus"_L1) {
            calls << member;
            load();
            return bus.send(message.createReply());
        }
        if (member == "profileChoices"_L1) {
            return answer(QStringList{u"power-saver"_s, u"balanced"_s, u"performance"_s});
        }
        if (member == "currentProfile"_L1) {
            return answer(path.endsWith("PowerProfile"_L1) ? profile : u"Battery"_s);
        }
        if (member == "setProfile"_L1) {
            calls << member;
            profile = message.arguments().at(0).toString();
            return bus.send(message.createReply());
        }
        if (member == "SetBrightness"_L1) {
            calls << member;
            brightness = message.arguments().at(0).toInt();
            return bus.send(message.createReply());
        }
        if (member == "GetAll"_L1 && path == "/org/kde/ScreenBrightness"_L1) {
            return answer(QVariantMap{{u"DisplaysDBusNames"_s, QStringList{u"display0"_s, u"display1"_s}}});
        }
        if (member == "GetAll"_L1 && path.startsWith("/org/kde/ScreenBrightness/"_L1)) {
            const bool own = path.endsWith(u'1');
            return answer(QVariantMap{{u"IsInternal"_s, own}, {u"Brightness"_s, own ? brightness : 1}, {u"MaxBrightness"_s, own ? 10000 : 100}});
        }
        return bus.send(message.createErrorReply(QDBusError::UnknownMethod, member));
    }
};
}

class PathsTest : public QObject
{
    Q_OBJECT

    QTemporaryDir m_dir;
    QProcess m_bus;
    FakePower m_power;

    QString rc() const
    {
        return m_dir.path() + u"/config/powerdevilrc"_s;
    }
    QByteArray saved() const
    {
        QFile file(rc());
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    }
    void save(const QByteArray &text)
    {
        QVERIFY(QDir().mkpath(m_dir.path() + u"/config"_s));
        QFile file(rc());
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(text);
    }

private Q_SLOTS:
    void initTestCase()
    {
        QFile conf(m_dir.path() + u"/bus.conf"_s);
        QVERIFY(conf.open(QIODevice::WriteOnly));
        conf.write("<!DOCTYPE busconfig PUBLIC \"-//freedesktop//DTD D-Bus Bus Configuration 1.0//EN\" \"http://www.freedesktop.org/standards/dbus/1.0/busconfig.dtd\">\n"
                   "<busconfig><type>session</type><listen>unix:dir=" + m_dir.path().toUtf8() + "</listen><auth>EXTERNAL</auth><policy context=\"default\">"
                   "<allow send_destination=\"*\" eavesdrop=\"true\"/><allow eavesdrop=\"true\"/><allow own=\"*\"/></policy></busconfig>\n");
        conf.close();
        m_bus.start(u"dbus-daemon"_s, {u"--config-file="_s + conf.fileName(), u"--print-address"_s, u"--nofork"_s});
        QVERIFY(m_bus.waitForReadyRead(5000));
        const QByteArray address = m_bus.readLine().trimmed();
        qputenv("DBUS_SESSION_BUS_ADDRESS", address);
        qputenv("DBUS_SYSTEM_BUS_ADDRESS", address);
        qputenv("XDG_CONFIG_HOME", QFile::encodeName(m_dir.path() + u"/config"_s));
        qputenv("XDG_CONFIG_DIRS", QFile::encodeName(m_dir.path() + u"/system"_s));
        qputenv("XDG_RUNTIME_DIR", QFile::encodeName(m_dir.path()));
        qputenv("XDG_CACHE_HOME", QFile::encodeName(m_dir.path() + u"/cache"_s));
        m_power.config = rc();
        QDBusConnection fake = QDBusConnection::connectToBus(QString::fromLatin1(address), u"fake"_s);
        QVERIFY(fake.registerVirtualObject(u"/"_s, &m_power, QDBusConnection::SubPath));
        for (const QString &name : {u"org.freedesktop.UPower"_s, u"org.kde.Solid.PowerManagement"_s, u"org.kde.Solid.PowerManagement.PolicyAgent"_s, u"org.kde.ScreenBrightness"_s}) {
            QVERIFY(fake.registerService(name));
        }
    }
    void init()
    {
        m_power.deaf = false;
        m_power.battery = true;
        m_power.state = 2;
        m_power.profile = u"balanced"_s;
        m_power.brightness = 8000;
        m_power.calls.clear();
    }
    void cleanupTestCase()
    {
        QDBusConnection::disconnectFromBus(u"fake"_s);
        m_bus.terminate();
        QVERIFY(m_bus.waitForFinished(5000));
    }

    // --- the second screen ---

    void arrangement_data()
    {
        QTest::addColumn<QString>("use");
        QTest::addColumn<QString>("state");
        // (1920x1200 at 125 % takes 1536x960 of the desktop)
        QTest::newRow("right") << u"right"_s << u"HDMI-A-1 m2 1536,0 x1 p3 =-; eDP-1 m1 0,0 x1.25 p1 =-"_s;
        QTest::newRow("left") << u"left"_s << u"HDMI-A-1 m2 0,0 x1 p3 =-; eDP-1 m1 3840,0 x1.25 p1 =-"_s;
        // (one over the other, in the middle of it)
        QTest::newRow("above") << u"above"_s << u"HDMI-A-1 m2 0,0 x1 p3 =-; eDP-1 m1 1152,2160 x1.25 p1 =-"_s;
        QTest::newRow("below") << u"below"_s << u"HDMI-A-1 m2 0,960 x1 p3 =-; eDP-1 m1 1152,0 x1.25 p1 =-"_s;
        QTest::newRow("same") << u"same"_s << u"HDMI-A-1 m2 0,0 x1 p3 =eDP-1; eDP-1 m1 0,0 x1.25 p1 =-"_s;
        QTest::newRow("only") << u"only"_s << u"HDMI-A-1 m2 0,0 x1 p1 =-; eDP-1 off"_s;
    }
    void arrangement()
    {
        QFETCH(QString, use);
        QFETCH(QString, state);
        const auto config = laptop();
        QCOMPARE(SecondScreen::useOf(config, u"eDP-1"_s, u"HDMI-A-1"_s), u"off"_s);
        QVERIFY(SecondScreen::arrange(config, u"eDP-1"_s, u"HDMI-A-1"_s, use));
        QCOMPARE(stateOf(config), state);
        QCOMPARE(SecondScreen::useOf(config, u"eDP-1"_s, u"HDMI-A-1"_s), use);
        // from each one to every other
        for (const QString &other : {u"right"_s, u"left"_s, u"above"_s, u"below"_s, u"same"_s, u"only"_s}) {
            const auto next = config->clone();
            QVERIFY(SecondScreen::arrange(next, u"eDP-1"_s, u"HDMI-A-1"_s, other));
            QCOMPARE(SecondScreen::useOf(next, u"eDP-1"_s, u"HDMI-A-1"_s), other);
        }
    }

    void arrangementRefused()
    {
        const auto config = laptop();
        const QString before = stateOf(config);
        QVERIFY(!SecondScreen::arrange(config, u"eDP-1"_s, u"DP-9"_s, u"right"_s));
        QVERIFY(!SecondScreen::arrange(config, u"eDP-1"_s, u"eDP-1"_s, u"right"_s));
        QCOMPARE(stateOf(config), before);
        const auto fixed = config->clone();
        named(fixed, u"eDP-1"_s)->setCapabilities({}); // (it cannot be turned off)
        QVERIFY(!SecondScreen::arrange(fixed, u"eDP-1"_s, u"HDMI-A-1"_s, u"only"_s));
        named(config, u"HDMI-A-1"_s)->setModes({});
        QVERIFY(!SecondScreen::arrange(config, u"eDP-1"_s, u"HDMI-A-1"_s, u"right"_s));
    }

    // how two screens are, whatever their exact place
    void useNow_data()
    {
        QTest::addColumn<QPoint>("place"); // (of the second, 1920x1080, by a first of 1920x1200 at 125 %: 1536x960)
        QTest::addColumn<QString>("use");
        QTest::newRow("under it, to one side") << QPoint(-300, 960) << u"below"_s;
        QTest::newRow("under it, a dot lost in rounding") << QPoint(0, 959) << u"below"_s;
        QTest::newRow("over it") << QPoint(200, -1080) << u"above"_s;
        QTest::newRow("on the right, lower") << QPoint(1536, 500) << u"right"_s;
        QTest::newRow("across the corner") << QPoint(1536, 960) << u"right"_s;
        QTest::newRow("on the left") << QPoint(-1920, 0) << u"left"_s;
        QTest::newRow("one over a part of the other") << QPoint(500, 500) << u"other"_s;
    }
    void useNow()
    {
        QFETCH(QPoint, place);
        const auto config = laptop();
        const auto second = output(2, u"HDMI-A-1"_s, {1920, 1080}, place, true, 2);
        const auto both = desk({named(config, u"eDP-1"_s), second});
        QTEST(SecondScreen::useOf(both, u"eDP-1"_s, u"HDMI-A-1"_s), "use");
    }

    // a computer with two screens of its own, one over the other: the page says so, and looking at it changes nothing
    void twoInUse()
    {
        Desk desk;
        const auto lower = output(1, u"DP-2"_s, {1920, 1080}, {0, 1080}, true, 1);
        lower->setVendor(u"Philips Consumer Electronics Company"_s);
        lower->setModel(u"PHL 245E1"_s);
        lower->setSizeMm({527, 296});
        const auto upper = output(2, u"DP-4"_s, {1920, 1080}, {0, 0}, true, 2);
        upper->setVendor(u"Invalid Vendor Codename - RTK"_s);
        upper->setModel(u"DR1602"_s);
        upper->setSizeMm({344, 215});
        desk.real = ::desk({lower, upper});
        desk.readScreens();
        desk.readScreens(); // (the first of before is gone)
        QCOMPARE(desk.first(), u"DP-2"_s);
        QCOMPARE(desk.second(), u"DP-4"_s);
        QVERIFY(!desk.firstIsPanel());
        QCOMPARE(desk.now(), u"above"_s);
        const bool italian = QLocale().language() == QLocale::Italian;
        QCOMPARE(desk.firstTitle(), italian ? u"Philips 24 pollici"_s : u"Philips 24-inch"_s);
        QCOMPARE(desk.others().value(0).toMap().value(u"title"_s).toString(), italian ? u"Schermo da 16 pollici"_s : u"16-inch screen"_s);
        const QString before = stateOf(desk.real);
        desk.load();
        desk.leave();
        QCOMPARE(stateOf(desk.real), before);
        QVERIFY(desk.detached.isEmpty());
        QCOMPARE(desk.now(), u"above"_s);
    }

    // a third screen is neither covered nor moved from its place beside the first
    void threeScreens()
    {
        const auto config = desk({output(1, u"DP-1"_s, {1920, 1080}, {0, 0}, true, 1), output(2, u"DP-2"_s, {1920, 1080}, {1920, 0}, true, 2), output(3, u"DP-3"_s, {1280, 1024}, {}, false, 0)});
        auto right = config->clone();
        QVERIFY(SecondScreen::arrange(right, u"DP-1"_s, u"DP-3"_s, u"right"_s));
        QCOMPARE(named(right, u"DP-3"_s)->pos(), QPoint(3840, 0));
        auto left = config->clone();
        QVERIFY(SecondScreen::arrange(left, u"DP-1"_s, u"DP-3"_s, u"left"_s));
        QCOMPARE(named(left, u"DP-3"_s)->pos(), QPoint(0, 0));
        QCOMPARE(named(left, u"DP-1"_s)->pos(), QPoint(1280, 0));
        QCOMPARE(named(left, u"DP-2"_s)->pos(), QPoint(3200, 0));
    }

    void threeScreensWithoutHoles_data()
    {
        QTest::addColumn<QList<QRect>>("places"); // (first, second, third; no size: off)
        QTest::addColumn<QString>("use");
        QTest::addColumn<QString>("state");
        const QList<QRect> middle{{0, 0, 1920, 1080}, {1920, 0, 1920, 1080}, {3840, 0, 1920, 1080}};
        QTest::newRow("from the middle, left") << middle << u"left"_s << u"A 1920,0 p1; B 0,0 p2; C 3840,0 p3"_s;
        QTest::newRow("from the middle, right") << middle << u"right"_s << u"A 0,0 p1; B 3840,0 p2; C 1920,0 p3"_s;
        QTest::newRow("from the middle, same") << middle << u"same"_s << u"A 0,0 p1; B 0,0 p2; C 1920,0 p3"_s;
        // (beside the first, not beside the widest one, that it would meet only at a corner)
        const QList<QRect> below{{0, 0, 1920, 1080}, {1920, 0, 1280, 1024}, {0, 1080, 2560, 1440}};
        QTest::newRow("a wide one below, right") << below << u"right"_s << u"A 0,0 p1; B 1920,0 p2; C 0,1080 p3"_s;
        QTest::newRow("a wide one below, left") << below << u"left"_s << u"A 1280,0 p1; B 0,0 p2; C 1280,1080 p3"_s;
        QTest::newRow("a wide one below, under it") << below << u"below"_s << u"A 0,0 p1; B 320,2520 p2; C 0,1080 p3"_s;
        QTest::newRow("from the middle, above") << middle << u"above"_s << u"A 0,1080 p1; B 0,0 p2; C 1920,1080 p3"_s;
        QTest::newRow("from the middle, below") << middle << u"below"_s << u"A 0,0 p1; B 0,1080 p2; C 1920,0 p3"_s;
        // a laptop on the desk, closed: its panel does not cover the third, nor takes the main role from it
        const QList<QRect> closed{{0, 0, 0, 0}, {1920, 0, 1920, 1080}, {0, 0, 1920, 1080}};
        QTest::newRow("the first was off, right") << closed << u"right"_s << u"A 1920,0 p4; B 3840,0 p2; C 0,0 p3"_s;
        QTest::newRow("the first was off, same") << closed << u"same"_s << u"A 1920,0 p2; B 1920,0 p4; C 0,0 p3"_s;
    }
    void threeScreensWithoutHoles()
    {
        QFETCH(QList<QRect>, places);
        QFETCH(QString, use);
        QFETCH(QString, state);
        QList<KScreen::OutputPtr> outputs;
        for (int i = 0; i < 3; ++i) {
            const bool on = places[i].width() > 0;
            outputs << output(i + 1, QString(QChar(u'A' + i)), on ? places[i].size() : QSize(1920, 1080), places[i].topLeft(), on, on ? i + 1 : 0);
        }
        const auto config = desk(outputs);
        QVERIFY(SecondScreen::arrange(config, u"A"_s, u"B"_s, use));
        QCOMPARE(placesOf(config), state);
        QCOMPARE(SecondScreen::useOf(config, u"A"_s, u"B"_s), use);
    }

    // from a side to the other nobody asked to move the panel
    void mainScreenStays()
    {
        const auto config = desk({output(1, u"A"_s, {1920, 1080}, {0, 0}, true, 2), output(2, u"B"_s, {1920, 1080}, {1920, 0}, true, 1)});
        QVERIFY(SecondScreen::arrange(config, u"A"_s, u"B"_s, u"left"_s));
        QCOMPARE(placesOf(config), u"A 1920,0 p2; B 0,0 p1"_s);
        QVERIFY(SecondScreen::arrange(config, u"A"_s, u"B"_s, u"same"_s));
        QCOMPARE(placesOf(config), u"A 0,0 p2; B 0,0 p3"_s);
    }

    void tryGoesBack()
    {
        Desk path;
        QCOMPARE(path.first(), u"eDP-1"_s);
        QCOMPARE(path.second(), u"HDMI-A-1"_s);
        const QString before = stateOf(path.real);
        for (const QString &use : {u"right"_s, u"same"_s, u"only"_s}) {
            path.tryUse(use);
            QCOMPARE(path.trying(), 15);
            QCOMPARE(path.now(), use);
            QTRY_COMPARE_WITH_TIMEOUT(path.trying(), 0, 3000);
            QCOMPARE(stateOf(path.real), before);
            QCOMPARE(path.now(), u"off"_s);
            QVERIFY(!path.canUndo());
        }
        path.tryUse(u"only"_s);
        path.stopTrying();
        QCOMPARE(stateOf(path.real), before);
    }

    void keptThenUndone()
    {
        Desk path;
        const QString before = stateOf(path.real);
        path.tryUse(u"left"_s);
        path.keep();
        QCOMPARE(path.trying(), 0);
        QTest::qWait(300); // (longer than a whole try)
        QCOMPARE(path.now(), u"left"_s);
        QVERIFY(path.canUndo());
        path.leave(); // (kept: nothing is taken back)
        QVERIFY(path.detached.isEmpty());

        path.undo();
        QCOMPARE(path.now(), u"left"_s); // (the undo ended with the page)
        path.tryUse(u"same"_s);
        path.keep();
        path.undo();
        QCOMPARE(path.now(), u"left"_s);
        QVERIFY(!path.canUndo());
        QVERIFY(stateOf(path.real) != before);
    }

    void leftDuringATry()
    {
        Desk path;
        path.tryUse(u"only"_s);
        const QStringList back = path.guardArguments;
        path.leave();
        QCOMPARE(path.trying(), 0);
        QCOMPARE(path.detached, back);
        // (no resolution: its number means nothing to another program)
        QCOMPARE(path.detached, (QStringList{u"output.eDP-1.enable"_s, u"output.eDP-1.position.0,0"_s, u"output.eDP-1.mirror.none"_s, u"output.eDP-1.priority.1"_s, u"output.HDMI-A-1.disable"_s}));
    }

    void unpluggedDuringATry()
    {
        Desk path;
        path.tryUse(u"only"_s);
        path.pull(u"HDMI-A-1"_s);
        QCOMPARE(path.trying(), 0);
        QVERIFY(path.unplugged());
        QVERIFY(named(path.real, u"eDP-1"_s)->isEnabled());
        QVERIFY(path.second().isEmpty());
        QVERIFY(!path.canUndo());
    }

    // KWin has saved the try for these screens together: it is taken back when they are, even with the page closed
    void pluggedAgainAfterATry()
    {
        Desk path;
        const QString before = stateOf(path.real);
        path.tryUse(u"only"_s);
        const auto remembered = path.real->clone();
        path.pull(u"HDMI-A-1"_s);
        path.leave();
        path.plug(remembered);
        QCOMPARE(stateOf(path.real), before);
        QVERIFY(!path.unplugged());
        QCOMPARE(path.second(), u"HDMI-A-1"_s);
        // only once: what is set from then on is the user's
        path.plug(remembered);
        QCOMPARE(path.now(), u"only"_s);
    }

    // the screen that was left is set otherwise while the other is away: that is what is wanted now
    void changedWhileUnplugged()
    {
        Desk path;
        path.tryUse(u"only"_s);
        const auto remembered = path.real->clone();
        path.pull(u"HDMI-A-1"_s);
        const auto changed = path.real->clone();
        named(changed, u"eDP-1"_s)->setScale(1.75);
        QVERIFY(path.unplugged());
        path.plug(changed);
        QVERIFY(!path.unplugged());
        path.plug(remembered);
        QCOMPARE(path.now(), u"only"_s);
    }

    void pluggedAgainAfterAKeptOne()
    {
        Desk path;
        path.tryUse(u"left"_s);
        path.keep();
        const auto remembered = path.real->clone();
        path.pull(u"HDMI-A-1"_s);
        path.plug(remembered);
        QCOMPARE(path.now(), u"left"_s);
    }

    void oldMessagesAreNotToldAgain()
    {
        Desk path;
        path.tryUse(u"only"_s);
        path.pull(u"HDMI-A-1"_s);
        QVERIFY(path.unplugged());
        path.load();
        QVERIFY(!path.unplugged());
        path.plug(laptop());
        path.refuse = u"no"_s;
        path.tryUse(u"right"_s);
        QCOMPARE(path.error(), u"no"_s);
        path.load();
        QCOMPARE(path.error(), QString());
    }

    void guardOfATry()
    {
        Desk path;
        path.tryUse(u"only"_s);
        const QString first = path.guarded;
        QVERIFY(QFile::exists(first));
        path.stopTrying();
        QVERIFY(!QFile::exists(first));
        path.tryUse(u"right"_s);
        QVERIFY(path.guarded != first);
        path.keep();
        QVERIFY(!QFile::exists(path.guarded));
        path.tryUse(u"only"_s);
        path.leave();
        QVERIFY(!QFile::exists(path.guarded));
        // while they have not answered, it still watches
        path.answers = false;
        path.tryUse(u"only"_s);
        path.stopTrying();
        QVERIFY(QFile::exists(path.guarded));
    }

    // the real one, with a kscreen-doctor that only writes down what it is told
    void guardAfterACrash()
    {
        const QString folder = m_dir.path() + u"/bin"_s;
        QVERIFY(QDir().mkpath(folder));
        QFile doctor(folder + u"/kscreen-doctor"_s);
        QVERIFY(doctor.open(QIODevice::WriteOnly));
        doctor.write("#!/bin/sh\necho \"$@\" >> \"$0.told\"\n");
        doctor.close();
        QVERIFY(doctor.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        const QByteArray path = qgetenv("PATH");
        qputenv("PATH", QByteArray(QFile::encodeName(folder) + ':' + path));
        const QString told = doctor.fileName() + u".told"_s;
        Guard guard;
        for (const bool ended : {true, false}) {
            QProcess program;
            program.start(u"sleep"_s, {u"60"_s});
            QVERIFY(program.waitForStarted());
            const QString mark = m_dir.path() + u"/mark"_s;
            guard.startGuard(program.processId(), mark, {u"output.A.enable"_s, u"output.B.disable"_s});
            QVERIFY(QFile::exists(mark));
            QTest::qWait(1500);
            QVERIFY(!QFile::exists(told)); // (it is still there: nothing is done)
            if (ended) {
                QFile::remove(mark);
            }
            program.kill();
            program.waitForFinished();
            if (ended) {
                QTest::qWait(2500);
                QVERIFY(!QFile::exists(told));
            } else {
                QTRY_VERIFY(QFile::exists(told));
                QVERIFY(!QFile::exists(mark));
                const auto text = [&told] {
                    QFile file(told);
                    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
                };
                QTRY_COMPARE(text(), QByteArray("output.A.enable output.B.disable\n"));
            }
        }
        qputenv("PATH", path);
    }

    // what is there now is not what was there before: one screen at least stays on
    void restoreNeverDark()
    {
        const auto before = laptop();
        QVERIFY(SecondScreen::arrange(before, u"eDP-1"_s, u"HDMI-A-1"_s, u"only"_s));
        const auto now = laptop();
        named(now, u"HDMI-A-1"_s)->setConnected(false);
        SecondScreen::restore(now, before);
        QVERIFY(named(now, u"eDP-1"_s)->isEnabled());
    }

    void refusedByTheScreens()
    {
        Desk path;
        const QString before = stateOf(path.real);
        path.refuse = u"no"_s;
        path.tryUse(u"right"_s);
        QCOMPARE(path.trying(), 0);
        QCOMPARE(path.error(), u"no"_s);
        QCOMPARE(stateOf(path.real), before);
        QVERIFY(!path.canUndo());
        // while they have not answered nothing can be kept
        path.answers = false;
        path.tryUse(u"right"_s);
        path.keep();
        QVERIFY(path.trying() > 0);
    }

    // --- the battery ---

    void batteryFacts()
    {
        save({});
        BatterySaver saver;
        saver.start();
        QTRY_VERIFY(saver.ready() && saver.brightness() >= 0 && !saver.profiles().isEmpty());
        QVERIFY(saver.hasBattery());
        QCOMPARE(saver.facts(), (QVariantMap{{u"percent"_s, 63}, {u"onBattery"_s, true}, {u"watts"_s, 8.4}, {u"seconds"_s, 9000}}));
        QCOMPARE(saver.brightness(), 80); // (the computer's own screen, not the other one)
        QCOMPARE(saver.settings(), (QVariantMap{{u"profile"_s, QString()}, {u"brightness"_s, -1}, {u"dim"_s, 120}, {u"off"_s, 300}, {u"locked"_s, false}, {u"pluggedProfile"_s, QString()}, {u"pluggedBrightness"_s, -1}, {u"pluggedLocked"_s, false}}));
        // plugged in: what goes in is not what is used, and is not told as such
        m_power.state = 1;
        saver.start();
        QTRY_COMPARE(saver.facts(), (QVariantMap{{u"percent"_s, 63}, {u"onBattery"_s, false}}));
        m_power.battery = false;
        saver.start();
        QTRY_VERIFY(!saver.hasBattery());
        QVERIFY(saver.facts().isEmpty());
    }

    void batteryApplyAndUndo()
    {
        const QByteArray mine = "[AC][Display]\nDimDisplayIdleTimeoutSec=600\nDisplayBrightness=90\nUseProfileSpecificDisplayBrightness=true\n\n[AC][Performance]\nPowerProfile=performance\n\n[Battery][Display]\nDimDisplayIdleTimeoutSec=240\n";
        save(mine);
        BatterySaver saver;
        saver.start();
        QTRY_VERIFY(saver.ready() && saver.brightness() == 80 && saver.currentProfile() == "balanced"_L1);
        saver.apply({{u"profile"_s, u"power-saver"_s}, {u"brightness"_s, 40}, {u"dim"_s, 60}, {u"off"_s, 0}});
        QVERIFY(saver.busy());
        QTRY_VERIFY(!saver.busy());
        QCOMPARE(saver.error(), QString());
        QCOMPARE(saver.settings(), (QVariantMap{{u"profile"_s, u"power-saver"_s}, {u"brightness"_s, 40}, {u"dim"_s, 60}, {u"off"_s, 0}, {u"locked"_s, false}, {u"pluggedProfile"_s, u"performance"_s}, {u"pluggedBrightness"_s, 90}, {u"pluggedLocked"_s, false}}));
        QTRY_COMPARE(saver.currentProfile(), u"power-saver"_s);
        QTRY_COMPARE(saver.brightness(), 40);
        QVERIFY(saved().contains("DimDisplayIdleTimeoutSec=600")); // (the plugged in ones are not touched)

        saver.undo();
        QTRY_VERIFY(!saver.busy());
        QCOMPARE(KConfig(rc(), KConfig::SimpleConfig).group(u"Battery"_s).group(u"Display"_s).entryMap(), (QMap<QString, QString>{{u"DimDisplayIdleTimeoutSec"_s, u"240"_s}}));
        QVERIFY(KConfig(rc(), KConfig::SimpleConfig).group(u"Battery"_s).group(u"Performance"_s).entryMap().isEmpty());
        QTRY_COMPARE(m_power.profile, u"balanced"_s);
        QTRY_COMPARE(m_power.brightness, 8000);
        QVERIFY(!saver.canUndo());
    }

    // unplugged, plugged in again: it goes back to what is set for that, and the undo takes both away
    void batteryPluggedAgain()
    {
        save("[AC][Display]\nDimDisplayIdleTimeoutSec=600\n");
        m_power.state = 1;
        BatterySaver saver;
        saver.start();
        QTRY_VERIFY(saver.ready() && saver.brightness() == 80 && saver.currentProfile() == "balanced"_L1);
        saver.apply({{u"profile"_s, u"power-saver"_s}, {u"brightness"_s, 40}, {u"pluggedProfile"_s, u"performance"_s}, {u"pluggedBrightness"_s, 90}});
        QTRY_VERIFY(!saver.busy());
        QCOMPARE(saver.error(), QString());
        QCOMPARE(saver.settings()[u"pluggedProfile"_s], QVariant(u"performance"_s));
        QCOMPARE(saver.settings()[u"pluggedBrightness"_s], QVariant(90));
        QCOMPARE(m_power.profile, u"performance"_s);
        m_power.state = 2;
        m_power.load();
        QCOMPARE(m_power.profile, u"power-saver"_s);
        QCOMPARE(m_power.brightness, 4000);
        m_power.state = 1;
        m_power.load();
        QCOMPARE(m_power.profile, u"performance"_s);
        QCOMPARE(m_power.brightness, 9000);

        saver.undo();
        QTRY_VERIFY(!saver.busy());
        QTRY_COMPARE(m_power.profile, u"balanced"_s);
        QTRY_COMPARE(m_power.brightness, 8000);
        QCOMPARE(KConfig(rc(), KConfig::SimpleConfig).group(u"AC"_s).group(u"Display"_s).entryMap(), (QMap<QString, QString>{{u"DimDisplayIdleTimeoutSec"_s, u"600"_s}}));
        QVERIFY(!saved().contains("PowerProfile"));

        // and it can be taken away
        save("[AC][Display]\nDisplayBrightness=90\nUseProfileSpecificDisplayBrightness=true\n\n[AC][Performance]\nPowerProfile=balanced\n");
        saver.apply({{u"pluggedProfile"_s, QString()}, {u"pluggedBrightness"_s, -1}});
        QTRY_VERIFY(!saver.busy());
        QCOMPARE(saver.error(), QString());
        QCOMPARE(saver.settings()[u"pluggedProfile"_s], QVariant(QString()));
        QCOMPARE(saver.settings()[u"pluggedBrightness"_s], QVariant(-1));
    }

    // only what is asked is written, and what the user moved meanwhile is left alone
    void batteryUndoLeavesTheRest()
    {
        save({});
        BatterySaver saver;
        saver.start();
        QTRY_VERIFY(saver.brightness() == 80 && !saver.currentProfile().isEmpty());
        saver.apply({{u"brightness"_s, 40}});
        QVERIFY(!saved().contains("Dim"));
        QVERIFY(!saved().contains("PowerProfile"));
        QTRY_VERIFY(!saver.busy());
        QCOMPARE(m_power.brightness, 4000);
        m_power.brightness = 6000;
        saver.undo();
        QTRY_VERIFY(!saver.busy());
        QTest::qWait(200);
        QCOMPARE(m_power.brightness, 6000);
        QVERIFY(!m_power.calls.contains(u"SetBrightness"_s));
        QVERIFY(!m_power.calls.contains(u"setProfile"_s));
    }

    void batteryServiceSilent()
    {
        save({});
        m_power.deaf = true;
        BatterySaver saver;
        saver.start();
        QTRY_VERIFY(saver.ready());
        saver.apply({{u"dim"_s, 30}});
        QTRY_VERIFY(!saver.busy());
        QCOMPARE(saver.error(), u"service"_s);
        QCOMPARE(saver.settings()[u"dim"_s], QVariant(30));
        QVERIFY(saver.canUndo());
    }

    // a value that is already the system's own is not written in the user's file: it is saved all the same
    void batterySystemDefaults()
    {
        save({});
        QVERIFY(QDir().mkpath(m_dir.path() + u"/system"_s));
        QFile system(m_dir.path() + u"/system/powerdevilrc"_s);
        QVERIFY(system.open(QIODevice::WriteOnly));
        system.write("[Battery][Display]\nDimDisplayWhenIdle=true\n");
        system.close();
        BatterySaver saver;
        saver.apply({{u"dim"_s, 60}});
        QCOMPARE(saver.error(), QString());
        QVERIFY(saver.canUndo());
        QVERIFY(!saved().contains("DimDisplayWhenIdle"));
        QTRY_VERIFY(!saver.busy());
        saver.undo();
        QTRY_VERIFY(!saver.busy());
        QCOMPARE(saver.settings()[u"dim"_s], QVariant(120));
        QVERIFY(system.remove());
    }

    void batteryLocked()
    {
        save("[Battery][Performance]\nPowerProfile[$i]=balanced\n");
        const QByteArray before = saved();
        BatterySaver saver;
        QCOMPARE(saver.settings()[u"locked"_s], QVariant(true));
        saver.apply({{u"profile"_s, u"power-saver"_s}, {u"dim"_s, 30}});
        QCOMPARE(saver.error(), u"write"_s);
        QVERIFY(!saver.canUndo());
        QCOMPARE(saved(), before);
    }

    void batteryModule()
    {
        QJSEngine engine;
        const QJSValue module = engine.importModule(QStringLiteral(BATTERY));
        QVERIFY2(!module.isError(), qPrintable(module.toString()));
        const auto time = [&](int seconds) {
            return module.property(u"hoursAndMinutes"_s).call({seconds}).toVariant().toList();
        };
        QCOMPARE(time(7180), (QVariantList{2, 0}));
        QCOMPARE(time(3590), (QVariantList{1, 0}));
        QCOMPARE(time(9300), (QVariantList{2, 35}));
        QCOMPARE(time(600), (QVariantList{0, 10}));
        const auto light = [&](int now) {
            return module.property(u"lowerLight"_s).call({now}).toInt();
        };
        QCOMPARE(light(100), 50);
        QCOMPARE(light(80), 50);
        QCOMPARE(light(30), 20);
        QCOMPARE(light(5), 10);
        for (int now = 15; now <= 100; ++now) {
            QVERIFY(light(now) < now);
        }
        const auto profile = [&](const QString &now, const QString &onBattery, const QStringList &all) {
            return module.property(u"returnProfile"_s).call({now, onBattery, engine.toScriptValue(all)}).toString();
        };
        const QStringList all{u"power-saver"_s, u"balanced"_s, u"performance"_s};
        QCOMPARE(profile(u"performance"_s, u"power-saver"_s, all), u"performance"_s);
        QCOMPARE(profile(u"balanced"_s, u"balanced"_s, all), u"balanced"_s);
        QCOMPARE(profile(u"power-saver"_s, u"power-saver"_s, all), u"balanced"_s);
        QCOMPARE(profile(u"power-saver"_s, u"balanced"_s, all), u"power-saver"_s);
        QCOMPARE(profile(u"power-saver"_s, u"power-saver"_s, {u"power-saver"_s}), u"power-saver"_s);
        const auto lightBack = [&](int now, int onBattery) {
            return module.property(u"returnLight"_s).call({now, onBattery}).toInt();
        };
        QCOMPARE(lightBack(83, 50), 83);
        QCOMPARE(lightBack(40, 40), 80);
        QCOMPARE(lightBack(60, 95), 95);
    }

    void programs()
    {
        QCOMPARE(BatterySaver::programOf(u"app-org.kde.kate-1234.scope"_s), u"org.kde.kate"_s);
        QCOMPARE(BatterySaver::programOf(u"app-flatpak-org.telegram.desktop-99.scope"_s), u"org.telegram.desktop"_s);
        QCOMPARE(BatterySaver::programOf(u"app-visual\\x2dstudio-5.scope"_s), u"visual-studio"_s);
        QCOMPARE(BatterySaver::programOf(u"app-org.kde.dolphin@1a2b.service"_s), u"org.kde.dolphin"_s);
        QCOMPARE(BatterySaver::programOf(u"app-firefox@autostart.service"_s), u"firefox"_s);
        QCOMPARE(BatterySaver::programOf(u"obex.service"_s), QString());
        const QString folder = m_dir.path() + u"/app.slice"_s;
        const auto put = [&folder](const QString &unit, const QByteArray &text) {
            QVERIFY(QDir().mkpath(folder + u'/' + unit));
            QFile file(folder + u'/' + unit + u"/cpu.stat"_s);
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write(text);
        };
        put(u"app-org.kde.kate-1.scope"_s, "usage_usec 1000\nuser_usec 900\n");
        put(u"app-org.kde.kate-2.scope"_s, "usage_usec 500\n");
        put(u"obex.service"_s, "usage_usec 7\n");
        QCOMPARE(BatterySaver::processorTimes(folder), (QHash<QString, quint64>{{u"org.kde.kate"_s, 1500}}));
        QVERIFY(BatterySaver::processorTimes({}).isEmpty());
    }

    // --- the headphones ---

    void headphones()
    {
        QJSEngine engine;
        const QJSValue module = engine.importModule(QStringLiteral(HEADPHONES));
        QVERIFY2(!module.isError(), qPrintable(module.toString()));
        const auto call = [&](const QString &name, const QVariantList &arguments) {
            QJSValueList list;
            for (const QVariant &argument : arguments) {
                list << engine.toScriptValue(argument);
            }
            const QJSValue result = module.property(name).call(list);
            return result.isError() ? QVariant(result.toString()) : result.toVariant();
        };
        const QString a2dp = u"0000110b-0000-1000-8000-00805f9b34fb"_s;
        const QString le = u"0000184e-0000-1000-8000-00805f9b34fb"_s;
        const auto isAudio = [&](uint deviceClass, const QString &icon, const QStringList &uuids) {
            return call(u"isAudio"_s, {deviceClass, icon, uuids}).toBool();
        };
        QVERIFY(isAudio(0x240404, {}, {}));
        QVERIFY(!isAudio(0x5a020c, u"phone"_s, {a2dp})); // (a phone sends sound)
        QVERIFY(!isAudio(0x002580, u"input-mouse"_s, {}));
        QVERIFY(isAudio(0, u"audio-headphones"_s, {}));
        QVERIFY(isAudio(0, {}, {le}));
        QVERIFY(isAudio(0, {}, {a2dp.toUpper()}));
        QVERIFY(!isAudio(0, {}, {}));

        const QString address = u"AA:BB:CC:DD:EE:FF"_s;
        const auto isOutput = [&](const QString &name, const QVariantMap &properties) {
            return call(u"isOutputOf"_s, {address, name, properties}).toBool();
        };
        QVERIFY(isOutput(u"bluez_output.AA_BB_CC_DD_EE_FF.1"_s, {}));
        QVERIFY(isOutput(u"bluez_output.aa:bb:cc:dd:ee:ff"_s, {}));
        QVERIFY(isOutput(u"bluez_sink.AA_BB_CC_DD_EE_FF.a2dp_sink"_s, {}));
        QVERIFY(!isOutput(u"bluez_output.AA_BB_CC_DD_EE_F0.1"_s, {}));
        QVERIFY(!isOutput(u"alsa_output.pci-0000_00_1f.3.analog-stereo"_s, {}));
        QVERIFY(isOutput(u"x"_s, {{u"api.bluez5.address"_s, address}}));
        QVERIFY(!call(u"isOutputOf"_s, {QString(), QString(), QVariantMap()}).toBool());
        QVERIFY(call(u"isBluetooth"_s, {u"bluez_output.AA_BB_CC_DD_EE_FF.1"_s}).toBool());
        QVERIFY(!call(u"isBluetooth"_s, {u"alsa_output.pci-0000_00_1f.3.analog-stereo"_s}).toBool());
        QCOMPARE(call(u"reasonOf"_s, {16}).toString(), u"refused"_s);
        QCOMPARE(call(u"reasonOf"_s, {98}).toString(), u"silent"_s);
    }
};

QTEST_GUILESS_MAIN(PathsTest)
#include "pathstest.moc"
