/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// What the notifications' settings say, what is written and what is not, the hours of the silence, who can send some. All in
// a folder of its own.

#include "notifysettings.h"
#include "senders.h"

#include <KConfigGroup>
#include <KSycoca>

#include <QDir>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QTimeZone>

#include <atomic>
#include <ctime>
#include <thread>

using namespace Qt::StringLiterals;
using namespace NotifySettings;

class NotifyTest : public QObject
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
    QByteArray get()
    {
        QFile file(m_dir.filePath(u"config/plasmanotifyrc"_s));
        return file.open(QFile::ReadOnly) ? file.readAll().trimmed() : QByteArray();
    }
    void rc(const QByteArray &text)
    {
        put(u"config/plasmanotifyrc"_s, text);
    }
    QVariant now(const QString &what)
    {
        return general(KConfig(File)).value(what);
    }
    bool set(const Entry &entry, const QVariant &value)
    {
        return write(KSharedConfig::openConfig(File), entry, value);
    }

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(m_dir.isValid());
        qputenv("XDG_CONFIG_HOME", m_dir.filePath(u"config"_s).toUtf8());
        qputenv("XDG_CONFIG_DIRS", m_dir.filePath(u"system"_s).toUtf8());
        qputenv("XDG_DATA_HOME", m_dir.filePath(u"home"_s).toUtf8());
        qputenv("XDG_DATA_DIRS", m_dir.filePath(u"data"_s).toUtf8());
        qputenv("XDG_CACHE_HOME", m_dir.filePath(u"cache"_s).toUtf8());
        QVERIFY(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation).startsWith(m_dir.path()));
        put(u"system/plasmanotifyrc"_s, "[Applications][shot]\nShowPopupsInDndMode=true\n");
        rc("");
    }
    void init()
    {
        rc("");
    }

    void nothingSet()
    {
        for (const auto &what : {u"fullscreen"_s, u"sharing"_s, u"mirrored"_s, u"urgent"_s, u"badges"_s}) {
            QCOMPARE(now(what), true);
        }
        QCOMPARE(now(u"position"_s), 0);
        QCOMPARE(now(u"timeout"_s), 5000);
        QVERIFY(!now(u"until"_s).toDateTime().isValid());
        QCOMPARE(now(u"locked"_s).toStringList(), QStringList());
        const QVariantMap app = behaviour(KConfig(File), u"app/x"_s);
        QCOMPARE(app.value(u"popups"_s), true);
        QCOMPARE(app.value(u"dnd"_s), false);
        QCOMPARE(app.value(u"history"_s), true);
        QCOMPARE(app.value(u"badges"_s), true);
        QCOMPARE(behaviour(KConfig(File), u"app/shot"_s).value(u"dnd"_s), true);
        QCOMPARE(get(), QByteArray());
    }

    void places()
    {
        for (const auto &[text, place] : {std::pair<QByteArray, int>("TopLeft", 1), {"topcenter", 2}, {"TopRight", 3}, {"BottomLeft", 4}, {"BottomCenter", 5}, {"BottomRight", 6}, {"CloseToWidget", 0}, {"5", 5}, {"9", 0}, {"boh", 0}}) {
            rc("[Notifications]\nPopupPosition=" + text + '\n');
            QCOMPARE(now(u"position"_s), place);
        }
    }

    void onlyWhatIsAsked()
    {
        rc("[Applications][x]\nSeen=true\n");
        QVERIFY(set(entryOf(u"app/x"_s, u"popups"_s), false));
        QCOMPARE(get(), "[Applications][x]\nSeen=true\nShowPopups=false");
        // (back to what it is anyway: nothing is left of it)
        QVERIFY(set(entryOf(u"app/x"_s, u"popups"_s), true));
        QCOMPARE(get(), "[Applications][x]\nSeen=true");
        QVERIFY(set(entryOf(u"service/y"_s, u"history"_s), false));
        QVERIFY(get().contains("[Services][y]\nShowInHistory=false"));
        // what the system has set
        QVERIFY(set(entryOf(u"app/shot"_s, u"dnd"_s), false));
        QVERIFY(get().contains("[Applications][shot]\nShowPopupsInDndMode=false"));
        QCOMPARE(behaviour(KConfig(File), u"app/shot"_s).value(u"dnd"_s), false);
        QVERIFY(set(entryOf(u"app/shot"_s, u"dnd"_s), true));
        QVERIFY(!get().contains("shot"));
        for (const QString &bad : {u""_s, u"app/"_s, u"x"_s}) {
            QVERIFY(!set(entryOf(bad, u"popups"_s), false));
        }
        QVERIFY(!set(entry(u"boh"_s), true));
    }

    void untilThen()
    {
        const QDateTime until(QDate(2026, 12, 22), QTime(18, 30));
        QVERIFY(set(entry(u"until"_s), until));
        // (as Plasma's own code reads it)
        QCOMPARE(KConfig(File).group(u"DoNotDisturb"_s).readEntry("Until", QDateTime()), until);
        QCOMPARE(now(u"until"_s).toDateTime(), until);
        QVERIFY(set(entry(u"until"_s), QVariant()));
        QCOMPARE(get(), QByteArray());
        QVERIFY(set(entry(u"until"_s), QVariant()));
    }

    void lockedByTheAdministrator()
    {
        put(u"system/plasmanotifyrc"_s, "[Applications][shot]\nShowPopupsInDndMode=true\n[Notifications]\nPopupTimeout[$i]=9000\n[Applications][x]\nShowPopups[$i]=false\n");
        QCOMPARE(now(u"timeout"_s), 9000);
        QCOMPARE(now(u"locked"_s).toStringList(), QStringList{u"timeout"_s});
        QCOMPARE(behaviour(KConfig(File), u"app/x"_s).value(u"locked"_s).toStringList(), QStringList{u"popups"_s});
        QVERIFY(!set(entry(u"timeout"_s), 3000));
        QVERIFY(!set(entryOf(u"app/x"_s, u"popups"_s), true));
        QCOMPARE(get(), QByteArray());
        put(u"system/plasmanotifyrc"_s, "[Applications][shot]\nShowPopupsInDndMode=true\n");
    }

    void cannotBeWritten()
    {
        rc("[Notifications]\nPopupTimeout=7000\n");
        const QString folder = m_dir.filePath(u"config"_s);
        QFile::setPermissions(folder + u"/plasmanotifyrc"_s, QFile::ReadOwner);
        QFile::setPermissions(folder, QFile::ReadOwner | QFile::ExeOwner);
        const bool done = set(entry(u"timeout"_s), 3000);
        QFile::setPermissions(folder, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        QFile::setPermissions(folder + u"/plasmanotifyrc"_s, QFile::ReadOwner | QFile::WriteOwner);
        QVERIFY(!done);
        QCOMPARE(get(), "[Notifications]\nPopupTimeout=7000");
        // (nor with the next thing that is written)
        QVERIFY(set(entry(u"urgent"_s), false));
        QCOMPARE(now(u"timeout"_s), 7000);
    }

    void theHours()
    {
        const auto at = [](int hour, int minute, int day = 22) {
            return QDateTime(QDate(2026, 12, day), QTime(hour, minute));
        };
        const QDateTime day = at(15, 10).addSecs(42);
        Hours found = hours(day);
        QCOMPARE(found.hour, at(16, 10));
        QCOMPARE(found.evening, at(20, 0));
        QCOMPARE(found.morning, at(6, 0, 23));
        QVERIFY(isForGood(day, found.ever));
        QVERIFY(!isForGood(day, found.morning));
        QCOMPARE(hours(day, at(18, 30)).hour, at(19, 30)); // one more
        QCOMPARE(hours(day, at(9, 0)).hour, at(16, 10)); // (that one is over)
        QCOMPARE(hours(day, found.ever).hour, at(16, 10));
        QVERIFY(!hours(at(19, 45)).evening.isValid());
        QVERIFY(!hours(at(22, 0)).evening.isValid());
        QCOMPARE(hours(at(2, 0)).morning, at(6, 0));
        QCOMPARE(hours(at(23, 30)).hour, at(0, 30, 23));
    }

    void theHourThatComesTwice()
    {
        const QByteArray before = qgetenv("TZ");
        qputenv("TZ", "Europe/Rome");
        tzset();
        const auto back = qScopeGuard([before] {
            before.isNull() ? qunsetenv("TZ") : qputenv("TZ", before);
            tzset();
        });
        // (summer time ends at 3:00 on 25 October, that is at 01:00 UTC)
        const auto at = [](int hour, int minute) {
            return QDateTime(QDate(2026, 10, 25), QTime(hour, minute, 20), QTimeZone::UTC).toLocalTime();
        };
        QCOMPARE(at(0, 10).time(), QTime(2, 10, 20));
        QCOMPARE(at(1, 10).time(), QTime(2, 10, 20));
        for (const QDateTime &moment : {at(0, 0), at(0, 10), at(0, 59), at(1, 0), at(1, 10), at(1, 59)}) {
            const QDateTime until = hours(moment).hour;
            QVERIFY2(until > moment, qPrintable(moment.toString(Qt::ISODate)));
            QVERIFY(moment.secsTo(until) <= 7200);
            QVERIFY(set(entry(u"until"_s), until));
            QCOMPARE(now(u"until"_s).toDateTime(), until);
            QVERIFY(hours(moment, until).hour > until); // one more
        }
        QCOMPARE(hours(at(0, 10)).hour.time(), QTime(3, 10));
    }

    void startedByTheKeys()
    {
        const QDateTime told(QDate(2026, 12, 22), QTime(15, 10, 42, 300));
        const QDateTime later = told.addMSecs(800);
        // (as the panel does it, and as it is read again)
        QVERIFY(set(entry(u"until"_s), told.addMSecs(20).addYears(1)));
        QVERIFY(isFromKeys(now(u"until"_s).toDateTime(), told, later));
        // what is chosen on a page, or a time that was there already
        QVERIFY(!isFromKeys(hours(told).ever, told, later));
        QVERIFY(!isFromKeys(hours(told).morning, told, later));
        QVERIFY(!isFromKeys(told.addYears(1).addSecs(-60), told, later));
        QVERIFY(!isFromKeys(told.addYears(1).addSecs(5), told, later));
        QVERIFY(!isFromKeys(QDateTime(), told, later));
    }

    // Somebody else writes the same thing just after: theirs stays, or ours if it was first read again; never the old one
    void notOverSomebodyElse()
    {
        const auto rename = [this](const QByteArray &time) {
            const QByteArray path = m_dir.filePath(u"config/plasmanotifyrc"_s).toUtf8();
            put(u"config/theirs"_s, "[Notifications]\nPopupTimeout=" + time + "\n");
            ::rename(m_dir.filePath(u"config/theirs"_s).toUtf8().constData(), path.constData());
        };
        int met = 0;
        for (int i = 0; i < 300; ++i) {
            rc("[Notifications]\nPopupTimeout=7000\n");
            std::atomic<bool> watching = false;
            std::thread other([&] {
                watching = true;
                while (!get().contains("3000")) { }
                rename("9000");
            });
            while (!watching) { }
            const bool done = set(entry(u"timeout"_s), 3000);
            other.join();
            met += done ? 0 : 1;
            QCOMPARE(get(), "[Notifications]\nPopupTimeout=9000");
        }
        qInfo("%d of 300 between the writing and the reading", met);
    }

    void thePanel()
    {
        const auto of = [this](const QByteArray &text) {
            put(u"config/desktop"_s, text);
            return panel(KConfig(u"desktop"_s, KConfig::SimpleConfig));
        };
        const QByteArray base = "[Containments][1]\nlocation=0\n[Containments][2]\nlocation=3\n[Containments][2][Applets][5]\nplugin=org.kde.plasma.systemtray\n";
        QCOMPARE(of(base), QVariantMap({{u"edge"_s, u"top"_s}, {u"end"_s, true}}));
        QCOMPARE(of(base + "[Containments][2][General]\nAppletOrder=5;6;7;8\n"), QVariantMap({{u"edge"_s, u"top"_s}, {u"end"_s, false}}));
        QCOMPARE(of("[Containments][2]\nlocation=4\n[Containments][2][Applets][5]\nplugin=org.kde.plasma.kickoff\n"), QVariantMap());
        QCOMPARE(of(""), QVariantMap());
    }

    void whoSends()
    {
        put(u"data/applications/chat.desktop"_s, "[Desktop Entry]\nType=Application\nName=Chat\nIcon=chat\nExec=true\nX-GNOME-UsesNotifications=true\n");
        put(u"data/applications/org.x.Mail.desktop"_s, "[Desktop Entry]\nType=Application\nName=mail\nIcon=mail\nExec=true\n");
        put(u"data/applications/hidden.desktop"_s, "[Desktop Entry]\nType=Application\nName=Hidden\nNoDisplay=true\nExec=true\n");
        put(u"data/applications/silent.desktop"_s, "[Desktop Entry]\nType=Application\nName=Silent\nExec=true\n");
        put(u"data/knotifications6/mail.notifyrc"_s, "[Global]\nName=Mail daemon\nDesktopEntry=org.x.Mail\nIconName=other\n");
        put(u"data/knotifications6/hid.notifyrc"_s, "[Global]\nName=Hidden thing\nDesktopEntry=hidden\nIconName=h\n");
        put(u"data/knotifications6/disk.notifyrc"_s, "[Global]\nName=Disks\nName[it]=Dischi\nIconName=disk\n");
        // (one that names no app, one that names an app by its old name)
        put(u"data/applications/org.kde.phone.app.desktop"_s, "[Desktop Entry]\nType=Application\nName=Phone\nIcon=phone\nExec=true\n");
        put(u"data/applications/org.kde.post2.desktop"_s, "[Desktop Entry]\nType=Application\nName=Post\nIcon=post\nExec=true\n");
        put(u"data/knotifications6/phone.notifyrc"_s, "[Global]\nName=Phone daemon\n");
        put(u"data/knotifications6/post2.notifyrc"_s, "[Global]\nName=Server\nDesktopEntry=org.kde.post\n");
        // (the user's copy has one of its events only)
        put(u"home/knotifications6/mail.notifyrc"_s, "[Event/new]\nAction=Popup\n");
        KSycoca::self()->ensureCacheValid();
        rc("[Applications][silent]\nSeen=true\n[Applications][gone]\nSeen=true\n[Applications][hidden]\nSeen=true\n");
        QStringList found;
        const QList<Sender> all = Senders::all(KConfig(File));
        for (const Sender &sender : all) {
            found.append(sender.id + (sender.system ? u"*"_s : QString()) + (sender.events.isEmpty() ? QString() : u"!"_s));
        }
        QCOMPARE(found, QStringList({u"app/chat"_s, u"service/disk*!"_s, u"app/hidden*!"_s, u"app/org.x.Mail!"_s, u"service/phone!"_s, u"app/org.kde.post2!"_s, u"app/silent"_s, u"app/@other"_s}));
        QCOMPARE(all.at(3).name, u"mail"_s);
        QCOMPARE(all.at(3).icon, u"mail"_s);
        QCOMPARE(all.at(4).name, u"Phone"_s);
        QCOMPARE(all.at(5).name, u"Post"_s);
    }
};

QTEST_GUILESS_MAIN(NotifyTest)
#include "notifytest.moc"
