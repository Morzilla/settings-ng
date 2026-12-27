/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// What the page tells and can take back when KWin does not answer, refuses, or has others asking of it too: with a pretend
// KWin on a bus of its own
#include "ngwindows.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusVariant>
#include <QDBusVirtualObject>
#include <QDir>
#include <QFile>
#include <QMutex>
#include <QProcess>
#include <QTemporaryDir>
#include <QTest>
#include <QThread>

using namespace Qt::StringLiterals;

struct Placed {
    int position = 0;
    QString id;
    QString name;
};
Q_DECLARE_METATYPE(Placed)

QDBusArgument &operator<<(QDBusArgument &argument, const Placed &one)
{
    argument.beginStructure();
    argument << one.position << one.id << one.name;
    argument.endStructure();
    return argument;
}
const QDBusArgument &operator>>(const QDBusArgument &argument, Placed &one)
{
    argument.beginStructure();
    argument >> one.position >> one.id >> one.name;
    argument.endStructure();
    return argument;
}

namespace
{
struct State {
    QList<NgWindows::Desktop> desktops{{u"a"_s, u"Home"_s}, {u"b"_s, u"Work"_s}, {u"c"_s, u"Music"_s}};
    uint rows = 1;
    int made = 0;
    QStringList known{u"wobblywindows"_s, u"diminactive"_s, u"better_blur_dx"_s, u"blur"_s};
    QStringList loaded{u"blur"_s};

    bool silent = false; // (it does what it is asked, and does not answer)
    bool gone = false; // (nor does it do it)
    QString silentAfter; // (it falls silent once it has done this)
    QString goneAt; // (or as soon as it is asked this)
    bool refuses = false; // (the desktops)
    bool refusesRows = false;
    bool crowd = false; // (somebody else makes a desktop, before each of ours)
    QStringList cannotLoad;
    QStringList cannotUnload;
};

// (in a thread of its own: the page waits for the answers)
class Fake : public QDBusVirtualObject
{
public:
    QMutex mutex;
    State state;

    QString introspect(const QString &) const override
    {
        return {};
    }
    bool handleMessage(const QDBusMessage &message, const QDBusConnection &connection) override
    {
        const QMutexLocker lock(&mutex);
        const QString what = message.member();
        if (what == state.goneAt) {
            state.gone = true;
        }
        if (state.gone) {
            return true;
        }
        const QVariantList with = message.arguments();
        QVariant answer;
        if (what == "GetAll"_L1 && message.path() == "/Effects"_L1) {
            answer = QVariantMap{{u"listOfEffects"_s, state.known}, {u"loadedEffects"_s, state.loaded}};
        } else if (what == "GetAll"_L1) {
            QList<Placed> all;
            for (const NgWindows::Desktop &one : std::as_const(state.desktops)) {
                all.append({int(all.size()), one.id, one.name});
            }
            answer = QVariantMap{{u"rows"_s, state.rows}, {u"current"_s, state.desktops.constFirst().id}, {u"desktops"_s, QVariant::fromValue(all)}};
        } else if (what == "areEffectsSupported"_L1) {
            answer = QVariant::fromValue(QList<bool>(with.constFirst().toStringList().size(), true));
        } else if (what == "loadEffect"_L1) {
            const QString effect = with.constFirst().toString();
            if (!state.cannotLoad.contains(effect) && !state.loaded.contains(effect)) {
                state.loaded.append(effect);
            }
            answer = state.loaded.contains(effect);
        } else if (what == "unloadEffect"_L1) {
            if (!state.cannotUnload.contains(with.constFirst().toString())) {
                state.loaded.removeAll(with.constFirst().toString());
            }
        } else if (!state.refuses) {
            change(what, with);
        }
        if (what == state.silentAfter) {
            state.silentAfter.clear();
            state.silent = true;
            return connection.send(answer.isValid() ? message.createReply(answer) : message.createReply());
        }
        return state.silent || connection.send(answer.isValid() ? message.createReply(answer) : message.createReply());
    }

private:
    void add(int position, const QString &name)
    {
        const int at = std::min(position, int(state.desktops.size()));
        ++state.made;
        state.desktops.insert(at, {u"new"_s + QString::number(state.made), name.isEmpty() ? u"Desktop "_s + QString::number(at + 1) : name});
    }
    void change(const QString &what, const QVariantList &with)
    {
        if (what == "createDesktop"_L1) {
            if (state.crowd) {
                add(0, with.at(1).toString());
            }
            add(with.constFirst().toInt(), with.at(1).toString());
        } else if (what == "removeDesktop"_L1) {
            state.desktops.removeIf([&](const NgWindows::Desktop &one) {
                return one.id == with.constFirst().toString();
            });
            state.rows = std::min(state.rows, uint(state.desktops.size()));
        } else if (what == "setDesktopName"_L1) {
            for (NgWindows::Desktop &one : state.desktops) {
                if (one.id == with.constFirst().toString()) {
                    one.name = with.at(1).toString();
                }
            }
        } else if (what == "Set"_L1 && !state.refusesRows) {
            state.rows = with.at(2).value<QDBusVariant>().variant().toUInt();
        }
    }
};
}

class UndoTest : public QObject
{
    Q_OBJECT

    QTemporaryDir m_dir;
    QProcess m_bus;
    QThread m_thread;
    Fake m_fake;
    std::unique_ptr<NgWindowsPage> m_page;

    void with(const std::function<void(State &)> &deed)
    {
        const QMutexLocker lock(&m_fake.mutex);
        deed(m_fake.state);
    }
    State now()
    {
        const QMutexLocker lock(&m_fake.mutex);
        return m_fake.state;
    }
    QStringList names()
    {
        QStringList all;
        const State state = now();
        for (const NgWindows::Desktop &one : state.desktops) {
            all.append(one.name);
        }
        return all;
    }
    void answerAgain()
    {
        with([](State &state) {
            state.silent = state.gone = false;
            state.goneAt.clear();
        });
    }
    QString last() const
    {
        return m_page->undoable().value(u"what"_s).toString();
    }
    QString wrong() const
    {
        return m_page->error().value(u"what"_s).toString();
    }
    void undo()
    {
        m_page->undo(m_page->undoable().value(u"number"_s).toInt());
    }
    bool on(const QString &what) const
    {
        return m_page->values().value(what).toBool();
    }
    QByteArray file() const
    {
        QFile kwinrc(m_dir.path() + "/config/kwinrc"_L1);
        return kwinrc.open(QFile::ReadOnly) ? kwinrc.readAll() : QByteArray();
    }

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(QDir().mkpath(m_dir.path() + "/config"_L1));
        for (const auto &[name, folder] : {std::pair("XDG_CONFIG_HOME", "/config"_L1), std::pair("XDG_CONFIG_DIRS", "/etc"_L1), std::pair("XDG_DATA_HOME", "/data"_L1), std::pair("XDG_DATA_DIRS", "/share"_L1),
                                           std::pair("XDG_STATE_HOME", "/state"_L1)}) {
            qputenv(name, QFile::encodeName(m_dir.path() + folder));
        }
        qputenv("KDE_HOME_READONLY", "1");
        QCoreApplication::setLibraryPaths({});
        QFile conf(m_dir.path() + "/bus.conf"_L1);
        QVERIFY(conf.open(QFile::WriteOnly));
        conf.write("<!DOCTYPE busconfig PUBLIC \"-//freedesktop//DTD D-Bus Bus Configuration 1.0//EN\" \"http://www.freedesktop.org/standards/dbus/1.0/busconfig.dtd\">\n"
                   "<busconfig><type>session</type><listen>unix:dir="
                   + m_dir.path().toUtf8()
                   + "</listen><auth>EXTERNAL</auth><policy context=\"default\"><allow send_destination=\"*\" eavesdrop=\"true\"/><allow eavesdrop=\"true\"/><allow own=\"*\"/></policy></busconfig>\n");
        conf.close();
        m_bus.start(u"dbus-daemon"_s, {"--config-file="_L1 + conf.fileName(), u"--print-address"_s, u"--nofork"_s});
        QVERIFY(m_bus.waitForReadyRead(5000));
        const QByteArray address = m_bus.readLine().trimmed();
        qputenv("DBUS_SESSION_BUS_ADDRESS", address);
        qDBusRegisterMetaType<Placed>();
        qDBusRegisterMetaType<QList<Placed>>();
        qDBusRegisterMetaType<QList<bool>>();
        m_thread.start();
        m_fake.moveToThread(&m_thread);
        QDBusConnection fake = QDBusConnection::connectToBus(QString::fromLatin1(address), u"fake"_s);
        QVERIFY(fake.registerVirtualObject(u"/"_s, &m_fake, QDBusConnection::SubPath));
        QVERIFY(fake.registerService(u"org.kde.KWin"_s));
    }
    void init()
    {
        with([](State &state) {
            state = {};
        });
        QFile::remove(m_dir.path() + "/config/kwinrc"_L1);
        QFile::remove(m_dir.path() + "/state/ng-settings/windowsrc"_L1);
        m_page = std::make_unique<NgWindowsPage>(nullptr, KPluginMetaData());
        QTRY_VERIFY(!on(u"wobbly"_s) && on(u"blur"_s));
        QCOMPARE(m_page->desktops().size(), 3);
        QCOMPARE(last(), QString());
    }
    void cleanup()
    {
        with([](State &state) {
            const State fresh;
            state.desktops = {{u"z"_s, u"Other"_s}};
            state.loaded = fresh.loaded;
            state.silent = state.gone = state.refuses = state.refusesRows = false;
        });
        // (what is left can be taken back, and the next test starts with nothing)
        for (int i = 0; i < 20 && !last().isEmpty(); ++i) {
            undo();
        }
        m_page.reset();
    }
    void cleanupTestCase()
    {
        m_page.reset();
        QDBusConnection::disconnectFromBus(u"fake"_s);
        m_thread.quit();
        QVERIFY(m_thread.wait(5000));
        m_bus.terminate();
        QVERIFY(m_bus.waitForFinished(5000));
    }

    void desktops()
    {
        const QString id = m_page->addDesktop();
        QCOMPARE(id, u"new1"_s);
        QCOMPARE(last(), u"added"_s);
        QVERIFY(m_page->renameDesktop(id, u"Mail"_s));
        m_page->setRows(2);
        m_page->removeDesktop(u"a"_s);
        QCOMPARE(m_page->undoable().value(u"value"_s).toString(), u"Work"_s);
        QCOMPARE(m_page->undoable().value(u"count"_s).toInt(), 4);
        for (int i = 0; i < 4; ++i) {
            undo();
            QCOMPARE(wrong(), QString());
        }
        QCOMPARE(names(), (QStringList{u"Home"_s, u"Work"_s, u"Music"_s}));
        QCOMPARE(now().rows, 1u);
        QCOMPARE(last(), QString());
    }

    // the desktop somebody else made at the same moment is not ours to take away
    void somebodyElseAdds()
    {
        with([](State &state) {
            state.crowd = true;
        });
        QCOMPARE(m_page->addDesktop(), QString());
        QCOMPARE(wrong(), u"mixed"_s);
        QCOMPARE(last(), QString());
        QCOMPARE(now().desktops.size(), 5);
    }
    void somebodyElseAddsWithTheUndo()
    {
        m_page->renameDesktop(u"b"_s, u"Office"_s);
        m_page->removeDesktop(u"b"_s);
        with([](State &state) {
            state.crowd = true;
        });
        undo();
        QCOMPARE(wrong(), u"mixed"_s);
        QCOMPARE(last(), QString()); // (nor is its name)
        QCOMPARE(names().count(u"Office"_s), 2);
    }

    // it does it, and then does not answer: not "nothing has changed", and there is its undo as soon as it is known
    void silentOnce_data()
    {
        QTest::addColumn<QString>("asked");
        QTest::addColumn<QString>("what");
        QTest::newRow("add") << u"createDesktop"_s << u"added"_s;
        QTest::newRow("rename") << u"setDesktopName"_s << u"renamed"_s;
        QTest::newRow("remove") << u"removeDesktop"_s << u"removed"_s;
        QTest::newRow("rows") << u"Set"_s << u"rows"_s;
    }
    void ask(const QString &what)
    {
        if (what == "added"_L1) {
            m_page->addDesktop();
        } else if (what == "renamed"_L1) {
            m_page->renameDesktop(u"b"_s, u"Office"_s);
        } else if (what == "removed"_L1) {
            m_page->removeDesktop(u"b"_s);
        } else {
            m_page->setRows(2);
        }
    }
    void silentOnce()
    {
        QFETCH(QString, asked);
        QFETCH(QString, what);
        with([&](State &state) {
            state.silentAfter = asked;
        });
        ask(what);
        QCOMPARE(wrong(), u"unsure"_s);
        QCOMPARE(last(), QString());
        answerAgain();
        QTRY_COMPARE_WITH_TIMEOUT(last(), what, 6000);
        QCOMPARE(wrong(), QString());
        undo();
        QCOMPARE(wrong(), QString());
        QCOMPARE(names(), (QStringList{u"Home"_s, u"Work"_s, u"Music"_s}));
        QCOMPARE(now().rows, 1u);
        QCOMPARE(last(), QString());
    }
    // it has not done it: only then that is said
    void goneAtOnce_data()
    {
        QTest::addColumn<QString>("asked");
        QTest::addColumn<QString>("what");
        QTest::newRow("add") << u"createDesktop"_s << u"added"_s;
        QTest::newRow("rename") << u"setDesktopName"_s << u"renamed"_s;
    }
    void goneAtOnce()
    {
        QFETCH(QString, asked);
        QFETCH(QString, what);
        with([&](State &state) {
            state.goneAt = asked;
        });
        ask(what);
        QCOMPARE(wrong(), u"unsure"_s);
        answerAgain();
        QTRY_COMPARE_WITH_TIMEOUT(wrong(), u"kwin"_s, 6000);
        QCOMPARE(last(), QString());
        QCOMPARE(names(), (QStringList{u"Home"_s, u"Work"_s, u"Music"_s}));
    }
    void refused()
    {
        with([](State &state) {
            state.refuses = true;
        });
        for (const QString &what : {u"added"_s, u"renamed"_s, u"removed"_s, u"rows"_s}) {
            ask(what);
            QCOMPARE(wrong(), u"kwin"_s);
            QCOMPARE(last(), QString());
        }
    }
    // the page may go while KWin does not answer: the next one knows
    void anotherPage()
    {
        with([](State &state) {
            state.silentAfter = u"removeDesktop"_s;
        });
        m_page->removeDesktop(u"b"_s);
        QCOMPARE(wrong(), u"unsure"_s);
        m_page.reset();
        answerAgain();
        m_page = std::make_unique<NgWindowsPage>(nullptr, KPluginMetaData());
        QTRY_COMPARE(last(), u"removed"_s);
        undo();
        QCOMPARE(names(), (QStringList{u"Home"_s, u"Work"_s, u"Music"_s}));
    }
    // a desktop that came back unseen is not made twice, and what was done to it before can still be taken back
    void silentUndo()
    {
        m_page->renameDesktop(u"b"_s, u"Office"_s);
        m_page->removeDesktop(u"b"_s);
        with([](State &state) {
            state.silentAfter = u"createDesktop"_s;
        });
        undo();
        QCOMPARE(wrong(), u"unsure"_s);
        answerAgain();
        QTRY_COMPARE_WITH_TIMEOUT(wrong(), QString(), 6000);
        QCOMPARE(last(), u"renamed"_s);
        undo();
        QCOMPARE(names(), (QStringList{u"Home"_s, u"Work"_s, u"Music"_s}));
        QCOMPARE(now().made, 1);
    }
    void goneUndo()
    {
        m_page->removeDesktop(u"b"_s);
        with([](State &state) {
            state.goneAt = u"createDesktop"_s;
        });
        undo();
        QCOMPARE(wrong(), u"unsure"_s);
        answerAgain();
        QTRY_COMPARE_WITH_TIMEOUT(wrong(), u"kwin"_s, 6000);
        QCOMPARE(last(), u"removed"_s);
        undo();
        QCOMPARE(names(), (QStringList{u"Home"_s, u"Work"_s, u"Music"_s}));
    }

    // what somebody else has changed a moment ago, and the page has not heard of yet
    void changedElsewhere()
    {
        m_page->renameDesktop(u"b"_s, u"Office"_s);
        with([](State &state) {
            state.desktops[1].name = u"Theirs"_s;
        });
        undo();
        QCOMPARE(names(), (QStringList{u"Home"_s, u"Theirs"_s, u"Music"_s}));
        QCOMPARE(last(), QString());

        m_page->setRows(2);
        with([](State &state) {
            state.rows = 3;
        });
        undo();
        QCOMPARE(now().rows, 3u);
        QCOMPARE(last(), QString());
    }

    void fewerDesktops()
    {
        with([](State &state) {
            state.rows = 3;
        });
        m_page->setRows(1);
        with([](State &state) {
            state.desktops.removeLast();
        });
        undo();
        QCOMPARE(wrong(), u"few"_s);
        QCOMPARE(last(), QString());
        QCOMPARE(now().rows, 1u);
    }
    // the desktop is back and its rows are not: only they are left to be tried again
    void rowsRefused()
    {
        with([](State &state) {
            state.rows = 3;
        });
        m_page->removeDesktop(u"b"_s);
        QCOMPARE(now().rows, 2u);
        with([](State &state) {
            state.refusesRows = true;
        });
        undo();
        QCOMPARE(wrong(), u"rows"_s);
        QCOMPARE(last(), u"rows"_s);
        QCOMPARE(names(), (QStringList{u"Home"_s, u"Work"_s, u"Music"_s}));
        with([](State &state) {
            state.refusesRows = false;
        });
        undo();
        QCOMPARE(wrong(), QString());
        QCOMPARE(now().rows, 3u);
        QCOMPARE(now().made, 1);
        QCOMPARE(last(), QString());
    }

    // --- the effects

    void cannot()
    {
        with([](State &state) {
            state.cannotLoad = {u"wobblywindows"_s};
        });
        m_page->set(u"wobbly"_s, true);
        QCOMPARE(wrong(), u"effect"_s);
        QVERIFY2(!file().contains("wobbly"), file());
        // (one of the two goes and does not come back: all is not as before)
        with([](State &state) {
            state.loaded = {u"better_blur_dx"_s, u"blur"_s};
            state.cannotLoad = {u"better_blur_dx"_s};
            state.cannotUnload = {u"blur"_s};
        });
        m_page->set(u"blur"_s, false);
        QCOMPARE(wrong(), u"half"_s);
        QCOMPARE(last(), QString());
        QVERIFY2(!file().contains("blurEnabled=false"), file());
    }
    // KWin falls silent in the middle: the file is as before, and so is the effect as soon as it answers
    void silentEffect()
    {
        with([](State &state) {
            state.loaded = {u"wobblywindows"_s, u"blur"_s};
        });
        QVERIFY(QMetaObject::invokeMethod(m_page.get(), "refresh"));
        m_page->set(u"dim"_s, true);
        QCOMPARE(last(), u"dim"_s);
        const QByteArray before = file();
        with([](State &state) {
            state.silentAfter = u"unloadEffect"_s;
        });
        m_page->set(u"dim"_s, false);
        QCOMPARE(wrong(), u"late"_s);
        QCOMPARE(file(), before);
        QVERIFY(!now().loaded.contains(u"diminactive"_s));
        answerAgain();
        QTRY_VERIFY_WITH_TIMEOUT(now().loaded.contains(u"diminactive"_s), 8000);
        QTRY_COMPARE(wrong(), QString());
        QVERIFY(on(u"dim"_s));
        QCOMPARE(last(), u"dim"_s);
    }
    void silentEffectUndo_data()
    {
        QTest::addColumn<bool>("refuses");
        QTest::newRow("done") << false;
        QTest::newRow("refused") << true;
    }
    void silentEffectUndo()
    {
        QFETCH(bool, refuses);
        m_page->set(u"wobbly"_s, true);
        QVERIFY(now().loaded.contains(u"wobblywindows"_s));
        with([](State &state) {
            state.goneAt = u"unloadEffect"_s;
        });
        undo();
        QCOMPARE(wrong(), u"late"_s);
        QCOMPARE(last(), QString());
        QVERIFY2(!file().contains("wobbly"), file());
        QVERIFY(now().loaded.contains(u"wobblywindows"_s));
        with([&](State &state) {
            state.cannotUnload = refuses ? QStringList{u"wobblywindows"_s} : QStringList();
        });
        answerAgain();
        QTRY_COMPARE_WITH_TIMEOUT(wrong(), refuses ? u"half"_s : QString(), 8000);
        QCOMPARE(now().loaded.contains(u"wobblywindows"_s), refuses);
        QCOMPARE(on(u"wobbly"_s), refuses);
    }
};

QTEST_MAIN(UndoTest)

#include "undotest.moc"
