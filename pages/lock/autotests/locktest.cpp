/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The rules of the screen lock, what is written and what is not, the picture, the keys. All in a folder of its own.

#include "lockfacts.h"
#include "locksettings.h"

#include <KConfigGroup>

#include <QColor>
#include <QDir>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

using namespace Qt::StringLiterals;
using LockSettings::Never;
using LockSettings::Power;
using LockSettings::Values;

class LockTest : public QObject
{
    Q_OBJECT

    QTemporaryDir m_dir;

    void put(const QString &name, const QByteArray &text)
    {
        const QString path = m_dir.filePath(name);
        QDir().mkpath(QFileInfo(path).path());
        QFile file(path);
        QVERIFY(file.open(QFile::WriteOnly));
        file.write(text);
    }
    QByteArray get(const QString &name)
    {
        QFile file(m_dir.filePath(name));
        return file.open(QFile::ReadOnly) ? file.readAll() : QByteArray();
    }
    void rc(const QByteArray &text)
    {
        put(u"config/kscreenlockerrc"_s, text);
    }
    Values read()
    {
        return LockSettings::read(KConfig(u"kscreenlockerrc"_s));
    }
    bool write(const QString &what, double value)
    {
        return LockSettings::write(KSharedConfig::openConfig(u"kscreenlockerrc"_s), what, value);
    }

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(m_dir.isValid());
        qputenv("XDG_CONFIG_HOME", m_dir.filePath(u"config"_s).toUtf8());
        qputenv("XDG_CONFIG_DIRS", m_dir.filePath(u"system"_s).toUtf8());
        qputenv("XDG_DATA_HOME", m_dir.filePath(u"data"_s).toUtf8());
        qputenv("XDG_DATA_DIRS", m_dir.filePath(u"share"_s).toUtf8());
        QDir().mkpath(m_dir.filePath(u"config"_s));
    }
    void init()
    {
        QFile::remove(m_dir.filePath(u"config/kscreenlockerrc"_s));
        QFile::remove(m_dir.filePath(u"system/kscreenlockerrc"_s));
    }

    void nothingSet()
    {
        QCOMPARE(read(), Values());
        QVERIFY(!QFile::exists(m_dir.filePath(u"config/kscreenlockerrc"_s)));
    }

    // what contradicts itself is read as KDE's lock acts on it
    void contradictions_data()
    {
        QTest::addColumn<QByteArray>("text");
        QTest::addColumn<double>("minutes");
        QTest::addColumn<bool>("password");
        QTest::addColumn<int>("grace");
        QTest::addRow("off with a time") << QByteArray("Autolock=false\nTimeout=5\n") << 0.0 << true << 5;
        QTest::addRow("on with no time") << QByteArray("Autolock=true\nTimeout=0\n") << 0.0 << true << 5;
        QTest::addRow("a time below zero") << QByteArray("Timeout=-3\n") << 0.0 << true << 5;
        QTest::addRow("half a minute") << QByteArray("Timeout=0.5\n") << 0.5 << true << 5;
        QTest::addRow("no password but a grace") << QByteArray("RequirePassword=false\nLockGrace=30\n") << 5.0 << false << 30;
        QTest::addRow("a grace that never ends") << QByteArray("LockGrace=-1\n") << 5.0 << true << Never;
        QTest::addRow("the hidden key") << QByteArray("Lock=false\nLockGrace=0\n") << 5.0 << true << Never;
    }
    void contradictions()
    {
        QFETCH(QByteArray, text);
        rc("[Daemon]\n" + text);
        const Values values = read();
        QTEST(values.minutes, "minutes");
        QTEST(values.password, "password");
        QTEST(values.grace, "grace");
    }

    void writes()
    {
        rc("[Daemon]\nLock=false\nOther=1\n\n[Greeter]\nWallpaperPlugin=org.kde.color\n");
        QVERIFY(write(u"after"_s, 10));
        QCOMPARE(read().minutes, 10.0);
        QVERIFY(write(u"password"_s, 30)); // (and the hidden key, or it would never ask)
        QCOMPARE(read().grace, 30);
        QVERIFY(write(u"ask"_s, 0));
        QCOMPARE(read().password, false);
        QCOMPARE(read().grace, 30); // (kept for when it is asked again)
        QVERIFY(write(u"ask"_s, 1));
        QCOMPARE(read().password, true);
        QVERIFY(write(u"password"_s, Never));
        QCOMPARE(read().password, false);
        QVERIFY(write(u"byHand"_s, 1));
        QCOMPARE(read().password, true);
        QCOMPARE(read().grace, Never);
        QVERIFY(write(u"after"_s, 0));
        QCOMPARE(read().minutes, 0.0);
        QVERIFY(write(u"resume"_s, 0));
        QVERIFY(write(u"start"_s, 1));
        QCOMPARE(read().resume, false);
        QCOMPARE(read().start, true);
        const QByteArray text = get(u"config/kscreenlockerrc"_s);
        QVERIFY(text.contains("Other=1"));
        QVERIFY(text.contains("WallpaperPlugin=org.kde.color"));
        QVERIFY(text.contains("Timeout=0")); // (what KDE's page looks at)
        QVERIFY(!write(u"nothing"_s, 1));
    }

    void fixedByWhoManages()
    {
        put(u"system/kscreenlockerrc"_s, "[Daemon]\nAutolock[$i]=true\nTimeout[$i]=3\nLockGrace[$i]=0\n");
        const Values values = read();
        QCOMPARE(values.locked, QStringList({u"after"_s, u"password"_s}));
        QCOMPARE(values.minutes, 3.0);
        QVERIFY(!write(u"after"_s, 0));
        QVERIFY(!write(u"password"_s, 5));
        QVERIFY(!QFile::exists(m_dir.filePath(u"config/kscreenlockerrc"_s)));
        QVERIFY(write(u"resume"_s, 0));
        QCOMPARE(read().minutes, 3.0);

        // (the hidden key: off, and nobody can turn it on)
        put(u"system/kscreenlockerrc"_s, "[Daemon]\nLock[$i]=false\n");
        QCOMPARE(read().locked, QStringList({u"password"_s}));
        QVERIFY(!write(u"password"_s, 0));
        put(u"system/kscreenlockerrc"_s, "[Daemon]\nLock[$i]=true\n");
        QCOMPARE(read().locked, QStringList());
        QVERIFY(write(u"password"_s, 0));
    }

    void systemsOwnValues()
    {
        put(u"system/kscreenlockerrc"_s, "[Daemon]\nTimeout=15\nLockOnResume=false\n");
        QCOMPARE(read().minutes, 15.0);
        QCOMPARE(read().resume, false);
        QVERIFY(write(u"after"_s, 15));
        QVERIFY(write(u"resume"_s, 1));
        QCOMPARE(read().resume, true);
    }

    void notWritable()
    {
        rc("[Daemon]\nTimeout=7\n");
        const QByteArray before = get(u"config/kscreenlockerrc"_s);
        QFile file(m_dir.filePath(u"config/kscreenlockerrc"_s));
        QFile folder(m_dir.filePath(u"config"_s));
        file.setPermissions(QFile::ReadOwner);
        folder.setPermissions(QFile::ReadOwner | QFile::ExeOwner);
        const bool done = write(u"after"_s, 1);
        folder.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        file.setPermissions(QFile::ReadOwner | QFile::WriteOwner);
        QVERIFY(!done);
        QCOMPARE(get(u"config/kscreenlockerrc"_s), before);
        // (nor later, with the next change)
        QVERIFY(write(u"resume"_s, 0));
        QCOMPARE(read().minutes, 7.0);
    }

    void outcome_data()
    {
        QTest::addColumn<Values>("values");
        QTest::addColumn<Power>("power");
        QTest::addColumn<QString>("said"); // how after password off late
        const auto row = [](const char *name, const Values &values, const Power &power, const QString &said) {
            QTest::addRow("%s", name) << values << power << said;
        };
        const Power none;
        row("as it comes", {}, none, u"lock 300 5 0 0"_s);
        row("the screen first", {}, {true, 120, 900, 1}, u"lock 300 5 120 0"_s);
        row("the screen no sooner than half a minute", {.minutes = 0.4}, {true, 1, 0, 0}, u"lock 24 5 0 0"_s);
        row("both together", {}, {true, 300, 300, 1}, u"lock 300 0 0 0"_s);
        row("sleep ends the time to come back", {.minutes = 1, .grace = 300}, {true, 0, 120, 1}, u"lock 60 60 0 0"_s);
        row("sleep that does not lock leaves it", {.minutes = 1, .grace = 300, .resume = false}, {true, 0, 120, 1}, u"lock 60 300 0 0"_s);
        row("asked only once it sleeps", {.grace = Never}, {true, 0, 900, 1}, u"lock 300 600 0 0"_s);
        row("locked again by the power service", {.minutes = 1, .grace = 300}, {true, 0, 120, 32}, u"lock 60 60 0 0"_s);
        row("never", {.minutes = 0}, {true, 0, 0, 0}, u"never 0 5 0 0"_s);
        row("never, but the screen goes off", {.minutes = 0}, {true, 600, 0, 0}, u"never 0 5 600 0"_s);
        row("by going to sleep", {.minutes = 0}, {true, 0, 900, 1}, u"sleep 900 0 0 0"_s);
        row("sleep comes first", {.minutes = 30}, {true, 600, 900, 1}, u"sleep 900 0 600 900"_s);
        row("sleep comes first and leaves it open", {.minutes = 30, .resume = false}, {true, 0, 900, 2}, u"open 900 0 0 900"_s);
        row("no password", {.password = false}, none, u"lock 300 -1 0 0"_s);
        row("no password after sleep either", {.minutes = 0, .password = false}, {true, 0, 900, 1}, u"sleep 900 -1 0 0"_s);
        row("never asked after it has locked by itself", {.grace = Never}, none, u"lock 300 -1 0 0"_s);
        row("which sleep does ask", {.minutes = 0, .grace = Never}, {true, 0, 900, 1}, u"sleep 900 0 0 0"_s);
        row("locked by the power service", {}, {true, 0, 60, 32}, u"lock 60 0 0 0"_s);
        row("shut down is no lock", {.minutes = 0}, {true, 0, 60, 8}, u"never 0 5 0 0"_s);
    }
    void outcome()
    {
        QFETCH(Values, values);
        QFETCH(Power, power);
        const QVariantMap map = LockSettings::outcome(values, power);
        QStringList said;
        for (const auto &name : {u"how"_s, u"after"_s, u"password"_s, u"off"_s, u"late"_s}) {
            said.append(map.value(name).toString());
        }
        QTEST(said.join(u' '), "said");
    }

    void picture()
    {
        const auto look = [](const char *) {
            return LockFacts::picture(KConfig(u"kscreenlockerrc"_s));
        };
        for (const auto &plugin : {"org.kde.image", "org.kde.color", "org.kde.slideshow", "org.kde.potd"}) {
            put(u"share/plasma/wallpapers/"_s + QLatin1String(plugin) + u"/metadata.json"_s, QByteArray("{\"KPlugin\":{\"Id\":\"") + plugin + "\",\"Name\":\"Kind\"}}");
        }
        put(u"share/wallpapers/Next/contents/images/1920x1080.png"_s, "x");
        put(u"share/wallpapers/Next/metadata.json"_s, "{\"KPlugin\":{\"Id\":\"Next\",\"Name\":\"The next\"}}");

        QVariantMap map = look("nothing set: the theme's");
        QCOMPARE(map[u"kind"_s].toString(), u"picture"_s);
        QCOMPARE(map[u"name"_s].toString(), u"The next"_s);
        QCOMPARE(map[u"clock"_s].toBool(), true);

        const auto image = [this](const QByteArray &path) {
            rc("[Greeter][LnF][General]\nalwaysShowClock=false\n\n[Greeter][Wallpaper][org.kde.image][General]\nImage=" + path + "\n");
        };
        image(QUrl::fromLocalFile(m_dir.filePath(u"share/wallpapers/Next/"_s)).toEncoded());
        map = look("a folder");
        QVERIFY(map[u"picture"_s].toUrl().toLocalFile().endsWith("1920x1080.png"_L1));
        QCOMPARE(map[u"clock"_s].toBool(), false);
        put(u"my picture.jpg"_s, "x");
        image(m_dir.filePath(u"my picture.jpg"_s).toUtf8());
        QCOMPARE(look("a file")[u"name"_s].toString(), u"my picture"_s);
        image("file:///nowhere/lake.png");
        map = look("gone");
        QCOMPARE(map[u"kind"_s].toString(), u"gone"_s);
        QCOMPARE(map[u"name"_s].toString(), u"lake"_s);

        rc("[Greeter]\nWallpaperPlugin=org.kde.color\n\n[Greeter][Wallpaper][org.kde.color][General]\nColor=10,20,30\n");
        QCOMPARE(look("a colour")[u"colour"_s].value<QColor>(), QColor(10, 20, 30));
        rc("[Greeter]\nWallpaperPlugin=org.kde.slideshow\n");
        QCOMPARE(look("slides")[u"kind"_s].toString(), u"slides"_s);
        rc("[Greeter]\nWallpaperPlugin=org.kde.potd\n");
        QCOMPARE(look("another")[u"kind"_s].toString(), u"other"_s);
        rc("[Greeter]\nWallpaperPlugin=org.gone.plugin\n");
        QCOMPARE(look("missing")[u"kind"_s].toString(), u"missing"_s);
    }

    void keys()
    {
        const auto ways = [](const QList<QKeySequence> &sequences) {
            QStringList all;
            const auto list = LockFacts::keys(sequences).value(u"ways"_s).toList();
            for (const QVariant &way : list) {
                all.append(way.toStringList().join(u' '));
            }
            return all.join(u'|');
        };
        QCOMPARE(ways({}), QString());
        QCOMPARE(ways({QKeySequence(Qt::Key_ScreenSaver), QKeySequence(Qt::META | Qt::Key_L)}), u"Meta L"_s);
        QCOMPARE(LockFacts::keys({QKeySequence(Qt::Key_ScreenSaver)}).value(u"special"_s).toBool(), true);
        QCOMPARE(ways({QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_L), QKeySequence(Qt::META | Qt::Key_Plus), QKeySequence(Qt::META | Qt::Key_Plus)}), u"Ctrl Alt L|Meta +"_s);
    }

    void entersAlone()
    {
        const QString root = m_dir.filePath(u"root"_s);
        QVERIFY(!LockFacts::entersAlone(u"ada"_s, root));
        QDir().mkpath(root + u"/etc/systemd/system"_s);
        const QString link = root + u"/etc/systemd/system/display-manager.service"_s;
        QVERIFY(QFile::link(u"/usr/lib/systemd/system/plasmalogin.service"_s, link));
        QVERIFY(!LockFacts::entersAlone(u"ada"_s, root));
        put(u"root/etc/sddm.conf"_s, "[Autologin]\nUser=ada\n"); // (not the one in use)
        QVERIFY(!LockFacts::entersAlone(u"ada"_s, root));
        put(u"root/etc/plasmalogin.conf.d/autologin.conf"_s, "[Autologin]\nUser=ada\nSession=plasma\n");
        QVERIFY(LockFacts::entersAlone(u"ada"_s, root));
        QVERIFY(!LockFacts::entersAlone(u"bob"_s, root));
        QVERIFY(!LockFacts::entersAlone(QString(), root));
        put(u"root/etc/plasmalogin.conf"_s, "[Autologin]\nUser=\n"); // (read last)
        QVERIFY(!LockFacts::entersAlone(u"ada"_s, root));
        QFile::remove(link);
        QVERIFY(QFile::link(u"/usr/lib/systemd/system/gdm.service"_s, link));
        QVERIFY(!LockFacts::entersAlone(u"ada"_s, root));
    }
};

QTEST_GUILESS_MAIN(LockTest)
#include "locktest.moc"
