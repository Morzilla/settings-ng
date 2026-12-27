/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "edges.h"
#include "effects.h"
#include "layouts.h"
#include "rules.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTest>

#include <unistd.h>

using namespace Qt::StringLiterals;
using namespace NgWindows;

// All of it in a folder of its own: the settings of who runs it are neither read nor written
class WindowsTest : public QObject
{
    Q_OBJECT

    QTemporaryDir m_folder;

    void put(const QString &name, const QByteArray &text)
    {
        const QString path = m_folder.path() + u'/' + name;
        QVERIFY(QDir().mkpath(QFileInfo(path).path()));
        QFile file(path);
        QVERIFY(file.open(QFile::WriteOnly));
        file.write(text);
    }
    QByteArray get(const QString &name)
    {
        QFile file(m_folder.path() + u'/' + name);
        return file.open(QFile::ReadOnly) ? file.readAll() : QByteArray();
    }
    QByteArray kwin()
    {
        return get(u"config/kwinrc"_s);
    }
    static Corner at(Place place)
    {
        return corners(actions())[place];
    }
    static bool choose(Place place, const QString &action, Steps &steps)
    {
        const auto entries = entriesFor(place, action, actions());
        return entries.isEmpty() || write(entries, steps);
    }

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(m_folder.isValid());
        qputenv("XDG_CONFIG_HOME", (m_folder.path() + "/config"_L1).toUtf8());
        qputenv("XDG_CONFIG_DIRS", (m_folder.path() + "/etc"_L1).toUtf8());
        qputenv("XDG_DATA_HOME", (m_folder.path() + "/data"_L1).toUtf8());
        qputenv("XDG_DATA_DIRS", (m_folder.path() + "/share"_L1).toUtf8());
        qputenv("XDG_STATE_HOME", (m_folder.path() + "/state"_L1).toUtf8());
        qputenv("KDE_HOME_READONLY", "1");
        // (nor are the effects of who runs it looked for)
        QCoreApplication::setLibraryPaths({});
        QVERIFY(QDir().mkpath(m_folder.path() + "/config"_L1));
    }
    void init()
    {
        for (const auto &folder : {"/config"_L1, "/etc"_L1, "/share"_L1, "/data"_L1, "/state"_L1}) {
            QDir(m_folder.path() + folder).removeRecursively();
            QVERIFY(QDir().mkpath(m_folder.path() + folder));
        }
    }

    // with no file at all, it is as KWin has it
    void usual()
    {
        const Settings now = read();
        QCOMPARE(now.oneClick, false);
        QCOMPARE(now.top, true);
        QCOMPARE(now.side, true);
        QCOMPARE(now.titleClick, u"Maximize"_s);
        QCOMPARE(now.focus, u"ClickToFocus"_s);
        QCOMPARE(now.placement, u"Centered"_s);
        QCOMPARE(now.minimized, 0);
        QCOMPARE(now.otherDesktops, 1);
        QCOMPARE(now.overFull, false);
        QCOMPARE(now.layout, u"thumbnail_grid"_s);
        QCOMPARE(now.animations, 1.0);
        QVERIFY(now.locked.isEmpty());
        QCOMPARE(at(TopLeft).actions, QStringList{u"overview"_s});
        QVERIFY(at(TopRight).actions.isEmpty());
    }

    void words_data()
    {
        QTest::addColumn<QByteArray>("written");
        QTest::addColumn<QString>("focus");
        QTest::addColumn<QString>("titleClick");
        QTest::addColumn<QString>("placement");
        QTest::newRow("another case") << QByteArray("FocusPolicy=focusfollowsmouse\nPlacement=smart\n") << u"FocusFollowsMouse"_s << u"Maximize"_s << u"Smart"_s;
        QTest::newRow("unknown") << QByteArray("FocusPolicy=Telepathy\nPlacement=Cascade\nTitlebarDoubleClickCommand=Explode\n") << u"ClickToFocus"_s << u"Nothing"_s << u"Centered"_s;
        QTest::newRow("empty") << QByteArray("FocusPolicy=\nPlacement=\n") << u"ClickToFocus"_s << u"Maximize"_s << u"Centered"_s;
        QTest::newRow("rare") << QByteArray("Placement=Random\nTitlebarDoubleClickCommand=Maximize (vertical only)\n") << u"ClickToFocus"_s << u"Maximize (vertical only)"_s << u"Random"_s;
    }
    void words()
    {
        QFETCH(QByteArray, written);
        put(u"config/kwinrc"_s, "[Windows]\n" + written);
        const Settings now = read();
        QTEST(now.focus, "focus");
        QTEST(now.titleClick, "titleClick");
        QTEST(now.placement, "placement");
    }

    void each_data()
    {
        QTest::addColumn<QString>("value");
        QTest::addColumn<QString>("usual");
        QTest::addColumn<QByteArray>("line");
        QTest::newRow("oneClick") << u"true"_s << u"false"_s << QByteArray("SingleClick=true");
        QTest::newRow("top") << u"false"_s << u"true"_s << QByteArray("ElectricBorderMaximize=false");
        QTest::newRow("side") << u"false"_s << u"true"_s << QByteArray("ElectricBorderTiling=false");
        QTest::newRow("titleClick") << u"Minimize"_s << u"Maximize"_s << QByteArray("TitlebarDoubleClickCommand=Minimize");
        QTest::newRow("focus") << u"FocusFollowsMouse"_s << u"ClickToFocus"_s << QByteArray("FocusPolicy=FocusFollowsMouse");
        QTest::newRow("raise") << u"true"_s << u"false"_s << QByteArray("AutoRaise=true");
        QTest::newRow("placement") << u"UnderMouse"_s << u"Centered"_s << QByteArray("Placement=UnderMouse");
        QTest::newRow("minimized") << u"1"_s << u"0"_s << QByteArray("MinimizedMode=1");
        QTest::newRow("otherDesktops") << u"0"_s << u"1"_s << QByteArray("DesktopMode=0");
        QTest::newRow("layout") << u"sidebar"_s << u"thumbnail_grid"_s << QByteArray("LayoutName=sidebar");
        QTest::newRow("layoutShown") << u"false"_s << u"true"_s << QByteArray("ShowTabBox=false");
        QTest::newRow("animations") << u"0.5"_s << u"1"_s << QByteArray("AnimationDurationFactor=0.5");
    }
    // one key at a time, KDE's own default never written, and what is not ours left alone
    void each()
    {
        QFETCH(QString, value);
        QFETCH(QString, usual);
        QFETCH(QByteArray, line);
        const QString what = QString::fromUtf8(QTest::currentDataTag());
        const QByteArray others = "[Mine]\nkeep=me\n\n[Windows]\nSomethingNew=7\n";
        put(u"config/kwinrc"_s, others);
        put(u"config/kdeglobals"_s, others);
        const QString file = what == "oneClick"_L1 || what == "animations"_L1 ? u"config/kdeglobals"_s : u"config/kwinrc"_s;
        Steps steps;
        QVERIFY(write(entriesFor(what, value), steps));
        QCOMPARE(steps.size(), 1);
        QVERIFY2(get(file).contains(line), get(file));
        QVERIFY(get(file).contains("keep=me") && get(file).contains("SomethingNew=7"));
        QVERIFY(stands(steps.constFirst()));
        // back to what is usual: not written
        Steps back;
        QVERIFY(write(entriesFor(what, usual), back));
        QVERIFY2(!get(file).contains(line.left(line.indexOf('='))), get(file));
        QVERIFY(NgWindows::undo(back));
        QVERIFY(get(file).contains(line));
        QVERIFY(NgWindows::undo(steps));
        QVERIFY(!get(file).contains(line.left(line.indexOf('='))));
        QVERIFY(get(file).contains("keep=me") && get(file).contains("SomethingNew=7"));
    }
    // where the system has a default of its own, KDE's is written to win over it
    void ofTheSystem()
    {
        put(u"etc/kwinrc"_s, "[Windows]\nTitlebarDoubleClickCommand=Minimize\n");
        QCOMPARE(read().titleClick, u"Minimize"_s);
        Steps steps;
        QVERIFY(write(entriesFor(u"titleClick"_s, u"Maximize"_s), steps));
        QCOMPARE(read().titleClick, u"Maximize"_s);
        QVERIFY(NgWindows::undo(steps));
        QCOMPARE(read().titleClick, u"Minimize"_s);
    }
    void locked()
    {
        put(u"etc/kwinrc"_s, "[Windows]\nFocusPolicy[$i]=FocusFollowsMouse\n\n[Desktops][$i]\nNumber=2\n\n[ElectricBorders]\nTopRight[$i]=LockScreen\n");
        const Settings now = read();
        QCOMPARE(now.locked, (QStringList{u"focus"_s, u"desktops"_s}));
        Steps steps;
        QVERIFY(isLocked(entriesFor(u"focus"_s, u"ClickToFocus"_s)));
        QVERIFY(!isLocked(entriesFor(u"titleClick"_s, u"Nothing"_s)));
        QVERIFY(!write(entriesFor(u"focus"_s, u"ClickToFocus"_s), steps));
        QVERIFY(steps.isEmpty());
        QCOMPARE(read().focus, u"FocusFollowsMouse"_s);
        QVERIFY(at(TopRight).locked);
        QVERIFY(!at(TopLeft).locked);
        QVERIFY(!write(entriesFor(TopRight, u"none"_s, actions()), steps));
        // (nothing done by half: the other key of the same choice was free)
        QVERIFY(!kwin().contains("Border"));
    }
    void notWritten()
    {
        if (geteuid() == 0) {
            QSKIP("root writes anywhere");
        }
        put(u"config/kwinrc"_s, "[Windows]\nTitlebarDoubleClickCommand=Minimize\n");
        const QString folder = m_folder.path() + "/config"_L1;
        QVERIFY(QFile::setPermissions(folder + "/kwinrc"_L1, QFile::ReadOwner));
        QVERIFY(QFile::setPermissions(folder, QFile::ReadOwner | QFile::ExeOwner));
        Steps steps;
        const bool done = write(entriesFor(u"titleClick"_s, u"Nothing"_s), steps);
        QVERIFY(QFile::setPermissions(folder, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        QVERIFY(!done);
        QVERIFY(steps.isEmpty());
        QCOMPARE(kwin(), QByteArray("[Windows]\nTitlebarDoubleClickCommand=Minimize\n"));
    }
    // what somebody else has written meanwhile is theirs
    void changedSince()
    {
        Steps steps;
        QVERIFY(write(entriesFor(u"titleClick"_s, u"Minimize"_s), steps));
        put(u"config/kwinrc"_s, "[Windows]\nTitlebarDoubleClickCommand=Lower\n");
        QVERIFY(!stands(steps.constFirst()));
        NgWindows::undo(steps);
        QCOMPARE(read().titleClick, u"Lower"_s);
    }

    // --- corners

    void corner()
    {
        Steps lock;
        QVERIFY(choose(TopRight, u"lock"_s, lock));
        QCOMPARE(at(TopRight).actions, QStringList{u"lock"_s});
        QVERIFY(kwin().contains("TopRight=LockScreen"));
        // from KWin's own to an effect's: two keys, one undo
        Steps grid;
        QVERIFY(choose(TopRight, u"grid"_s, grid));
        QCOMPARE(at(TopRight).actions, QStringList{u"grid"_s});
        QCOMPARE(grid.size(), 2);
        QCOMPARE(effectsIn(grid), QStringList{u"overview"_s});
        QVERIFY(!kwin().contains("LockScreen"));
        QVERIFY(kwin().contains("GridBorderActivate=1"));
        QVERIFY(NgWindows::undo(grid));
        QCOMPARE(at(TopRight).actions, QStringList{u"lock"_s});
        QVERIFY(NgWindows::undo(lock));
        QVERIFY(at(TopRight).actions.isEmpty());
        QVERIFY(!kwin().contains("Border"));
    }
    // the one that is taken from the start: taking it away writes "nowhere", as KDE's page does
    void firstOne()
    {
        Steps steps;
        QVERIFY(choose(TopLeft, u"none"_s, steps));
        QVERIFY2(kwin().contains("BorderActivate=9"), kwin());
        QVERIFY(at(TopLeft).actions.isEmpty());
        // and back is KDE's default: not written
        Steps back;
        QVERIFY(choose(TopLeft, u"overview"_s, back));
        QVERIFY2(!kwin().contains("BorderActivate"), kwin());
        QCOMPARE(at(TopLeft).actions, QStringList{u"overview"_s});
        QVERIFY(entriesFor(TopLeft, u"overview"_s, actions()).isEmpty());
    }
    // the same thing in another corner too: the first stays
    void twoCorners()
    {
        Steps steps;
        QVERIFY(choose(BottomRight, u"overview"_s, steps));
        QVERIFY2(kwin().contains("BorderActivate=7,3"), kwin());
        QCOMPARE(at(TopLeft).actions, QStringList{u"overview"_s});
        QCOMPARE(at(BottomRight).actions, QStringList{u"overview"_s});
        QVERIFY(choose(TopLeft, u"desktop"_s, steps));
        QVERIFY(kwin().contains("BorderActivate=3"));
        QCOMPARE(at(BottomRight).actions, QStringList{u"overview"_s});
    }
    // an effect that asks for a corner, a script, Alt+Tab: known, one of them chosen leaves only that
    void others()
    {
        put(u"share/kwin/effects/cube/metadata.json"_s, R"({"KPlugin":{"Id":"cube","Name":"Cube","EnabledByDefault":false},"X-KWin-Border-Activate":true})");
        put(u"share/kwin/effects/blur2/metadata.json"_s, R"({"KPlugin":{"Id":"blur2","Name":"Other"}})");
        put(u"share/kwin/scripts/minimizeall/metadata.json"_s, R"({"KPlugin":{"Id":"minimizeall","Name":"Minimise all","EnabledByDefault":false},"X-KWin-Border-Activate":true})");
        put(u"config/kwinrc"_s, "[Plugins]\ncubeEnabled=true\nminimizeallEnabled=true\n\n[Effect-cube]\nBorderActivate=1\n\n[Script-minimizeall]\nBorderActivate=1,5\n\n[TabBox]\nBorderActivate=2\nBorderAlternativeActivate=9\n");
        const auto all = actions();
        QCOMPARE(std::ranges::count_if(all, [](const Action &one) { return one.id.contains(u'/'); }), 2);
        QCOMPARE(at(TopRight).actions, (QStringList{u"effect/cube"_s, u"script/minimizeall"_s}));
        QCOMPARE(at(BottomLeft).actions, QStringList{u"script/minimizeall"_s});
        QCOMPARE(at(Right).actions, QStringList{u"switch"_s});
        Steps steps;
        QVERIFY(choose(TopRight, u"lock"_s, steps));
        QCOMPARE(at(TopRight).actions, QStringList{u"lock"_s});
        QCOMPARE(at(BottomLeft).actions, QStringList{u"script/minimizeall"_s});
        QCOMPARE(effectsIn(steps), QStringList{u"cube"_s});
        QVERIFY(NgWindows::undo(steps));
        QCOMPARE(at(TopRight).actions.size(), 2);
        // with the focus under the pointer, Alt+Tab has no list
        QVERIFY(write(entriesFor(u"focus"_s, u"FocusUnderMouse"_s), steps));
        QVERIFY(at(Right).actions.isEmpty());
        QCOMPARE(at(Right).asleep, QStringList{u"switch"_s});
    }
    // one that is turned off keeps its corner for when it comes back
    void asleep()
    {
        put(u"config/kwinrc"_s, "[Plugins]\noverviewEnabled=false\n");
        QVERIFY(at(TopLeft).actions.isEmpty());
        QCOMPARE(at(TopLeft).asleep, QStringList{u"overview"_s});
        Steps steps;
        QVERIFY(choose(TopLeft, u"lock"_s, steps));
        QVERIFY(!kwin().contains("BorderActivate"));
        QCOMPARE(at(TopLeft).actions, QStringList{u"lock"_s});
    }
    void oddLists()
    {
        put(u"config/kwinrc"_s, "[Effect-overview]\nBorderActivate=7,7,99,-1,x,0\n");
        QVERIFY(at(Top).actions.contains(u"overview"_s));
        QCOMPARE(at(TopLeft).actions, QStringList{u"overview"_s});
    }

    // --- the effects

    static Running with(const QStringList &known, const QStringList &loaded, const QStringList &unsupported = {})
    {
        return {.known = known + QStringList{u"overview"_s, u"wobblywindows"_s, u"diminactive"_s}, .loaded = loaded, .unsupported = unsupported};
    }
    // what a KWin with these effects becomes, one step after the other as the page does it: never two, not even for a moment
    Turn press(bool on, Running &kwin, Steps &steps)
    {
        const auto effects = effectsFor(u"blur"_s, kwin);
        const Turn turn = turnTo(u"blur"_s, on, effects);
        [&] {
            QVERIFY(turn.entries.isEmpty() || write(turn.entries, steps));
            for (const QString &one : turn.off) {
                QVERIFY(kwin.loaded.removeOne(one));
            }
            if (!turn.on.isEmpty()) {
                QVERIFY(!isOn(effectsFor(u"blur"_s, kwin)));
                kwin.loaded.append(turn.on);
            }
            // (and the same at the next start, when only the file speaks)
            int enabled = 0;
            for (const Effect &one : effectsFor(u"blur"_s, kwin)) {
                enabled += one.here && one.enabled ? 1 : 0;
                QCOMPARE(one.here && one.enabled, one.loaded);
            }
            QCOMPARE(enabled, on ? 1 : 0);
        }();
        return turn;
    }

    void blurOfKde()
    {
        Running now = with({u"blur"_s}, {u"blur"_s});
        QVERIFY(isOn(effectsFor(u"blur"_s, now)));
        Steps off;
        QCOMPARE(press(false, now, off).off, QStringList{u"blur"_s});
        QVERIFY2(kwin().contains("blurEnabled=false"), kwin());
        QVERIFY(!isOn(effectsFor(u"blur"_s, now)));
        Steps on;
        QCOMPARE(press(true, now, on).on, u"blur"_s);
        // (written: without its key, the graphics card would decide)
        QVERIFY2(kwin().contains("blurEnabled=true"), kwin());
        QVERIFY(NgWindows::undo(on));
        QVERIFY(NgWindows::undo(off));
        QVERIFY2(!kwin().contains("blurEnabled"), kwin());
        QVERIFY(lastOf(u"blur"_s).isEmpty());
    }
    // KDE's turned off on purpose, another doing the job
    void blurOfAnother()
    {
        const QByteArray before = "[Plugins]\nbetter_blur_dxEnabled=true\nblurEnabled=false\ncontrastEnabled=false\nforceblur_x11Enabled=true\n";
        put(u"config/kwinrc"_s, before);
        Running now = with({u"blur"_s, u"better_blur_dx"_s}, {u"better_blur_dx"_s});
        QVERIFY(isOn(effectsFor(u"blur"_s, now)));
        QVERIFY(turnTo(u"blur"_s, true, effectsFor(u"blur"_s, now)).on.isEmpty()); // (it is on: nothing to load)
        Steps steps;
        QCOMPARE(press(false, now, steps).off, QStringList{u"better_blur_dx"_s});
        QCOMPARE(lastOf(u"blur"_s), u"better_blur_dx"_s);
        QVERIFY(!read().locked.contains(u"blur"_s));
        QVERIFY2(!kwin().contains("better_blur_dxEnabled=true"), kwin());
        QVERIFY2(kwin().contains("forceblur_x11Enabled=true"), kwin()); // (one that is not here is left alone)
        Steps back;
        QCOMPARE(press(true, now, back).on, u"better_blur_dx"_s);
        QVERIFY2(kwin().contains("blurEnabled=false"), kwin());
        QVERIFY(NgWindows::undo(back));
        QVERIFY(NgWindows::undo(steps));
        for (const QByteArray &line : before.trimmed().split('\n')) {
            QVERIFY2(kwin().contains(line), line);
        }
    }
    void blurAlone()
    {
        put(u"config/kwinrc"_s, "[Plugins]\nglassEnabled=true\n");
        Running now = with({u"glass"_s}, {u"glass"_s});
        Steps steps;
        QCOMPARE(press(false, now, steps).off, QStringList{u"glass"_s});
        QCOMPARE(press(true, now, steps).on, u"glass"_s);
    }

    void blurToBringBack_data()
    {
        QTest::addColumn<QByteArray>("plugins");
        QTest::addColumn<QString>("last");
        QTest::addColumn<QStringList>("known");
        QTest::addColumn<QStringList>("unsupported");
        QTest::addColumn<QString>("wanted");
        const QStringList both{u"blur"_s, u"better_blur_dx"_s, u"forceblur"_s};
        const QByteArray allOff = "better_blur_dxEnabled=false\nblurEnabled=false\nforceblurEnabled=false\n";
        QTest::newRow("the last one") << allOff << u"forceblur"_s << both << QStringList() << u"forceblur"_s;
        QTest::newRow("the last one was KDE's") << allOff << u"blur"_s << both << QStringList() << u"blur"_s;
        QTest::newRow("the enabled one") << QByteArray("forceblurEnabled=true\nblurEnabled=false\n") << QString() << both << QStringList() << u"forceblur"_s;
        QTest::newRow("KDE's, enabled only by default") << QByteArray() << QString() << both << QStringList() << u"better_blur_dx"_s;
        QTest::newRow("never KDE's with another") << allOff << QString() << both << QStringList() << u"better_blur_dx"_s;
        QTest::newRow("KDE's alone") << allOff << QString() << QStringList{u"blur"_s} << QStringList() << u"blur"_s;
        QTest::newRow("the last one is gone") << allOff << u"forceblur"_s << QStringList{u"blur"_s} << QStringList() << u"blur"_s;
        QTest::newRow("the last one is of another KWin") << allOff << u"better_blur_dx"_s << both << QStringList{u"better_blur_dx"_s, u"forceblur"_s} << u"blur"_s;
    }
    void blurToBringBack()
    {
        QFETCH(QByteArray, plugins);
        QFETCH(QString, last);
        QFETCH(QStringList, known);
        QFETCH(QStringList, unsupported);
        put(u"config/kwinrc"_s, "[Plugins]\n" + plugins);
        put(u"state/ng-settings/windowsrc"_s, "[LastEffect]\nblur=" + last.toUtf8() + '\n');
        Running now = with(known, {}, unsupported);
        QCOMPARE(hindrance(effectsFor(u"blur"_s, now)), QString());
        Steps steps;
        QTEST(press(true, now, steps).on, "wanted");
    }
    // two at work, by somebody else's doing: both go, and only one comes back
    void twoBlurs()
    {
        put(u"config/kwinrc"_s, "[Plugins]\nbetter_blur_dxEnabled=true\n");
        Running now = with({u"blur"_s, u"better_blur_dx"_s}, {u"blur"_s, u"better_blur_dx"_s});
        Steps steps;
        const Turn turn = press(false, now, steps);
        QCOMPARE(turn.off, (QStringList{u"better_blur_dx"_s, u"blur"_s}));
        QCOMPARE(turn.kept, QStringList{u"blurEnabled"_s});
        steps.removeIf([&turn](const Step &step) { return turn.kept.contains(step.key); });
        QVERIFY(NgWindows::undo(steps));
        QVERIFY2(kwin().contains("better_blur_dxEnabled=true") && kwin().contains("blurEnabled=false"), kwin());
    }
    void noBlur()
    {
        const auto none = effectsFor(u"blur"_s, with({}, {}));
        QVERIFY(!isOn(none));
        QCOMPARE(hindrance(none), u"computer"_s);
        const auto weak = effectsFor(u"blur"_s, with({u"blur"_s}, {}, {u"blur"_s}));
        QCOMPARE(hindrance(weak), u"computer"_s);
        for (const auto &effects : {none, weak}) {
            const Turn turn = turnTo(u"blur"_s, true, effects);
            QVERIFY(turn.on.isEmpty() && turn.off.isEmpty() && turn.entries.isEmpty());
        }
    }
    void lockedBlur()
    {
        const QStringList both{u"blur"_s, u"better_blur_dx"_s};
        // on for good
        put(u"etc/kwinrc"_s, "[Plugins]\nbetter_blur_dxEnabled[$i]=true\n");
        const auto on = effectsFor(u"blur"_s, with(both, {u"better_blur_dx"_s}));
        QCOMPARE(hindrance(on), u"locked"_s);
        QVERIFY(turnTo(u"blur"_s, false, on).off.isEmpty());
        // not loaded yet: that one, or at the next start there would be two
        put(u"state/ng-settings/windowsrc"_s, "[LastEffect]\nblur=blur\n");
        QCOMPARE(turnTo(u"blur"_s, true, effectsFor(u"blur"_s, with(both, {}))).on, u"better_blur_dx"_s);
        // off for good: the other one may still be used
        put(u"etc/kwinrc"_s, "[Plugins]\nbetter_blur_dxEnabled[$i]=false\n");
        QCOMPARE(turnTo(u"blur"_s, true, effectsFor(u"blur"_s, with(both, {}))).on, u"blur"_s);
        QCOMPARE(hindrance(effectsFor(u"blur"_s, with({u"better_blur_dx"_s}, {}))), u"locked"_s);
        put(u"etc/kwinrc"_s, "[Plugins][$i]\nblurEnabled=false\n");
        QCOMPARE(hindrance(effectsFor(u"blur"_s, with(both, {}))), u"locked"_s);
    }
    // what is written, and what is installed, tell how it will be
    void blurWithoutKWin()
    {
        QVERIFY(isOn(effectsFor(u"blur"_s, {})));
        put(u"config/kwinrc"_s, "[Plugins]\nbetter_blur_dxEnabled=true\nblurEnabled=false\n");
        QVERIFY(!isOn(effectsFor(u"blur"_s, {}))); // (it is written, but it is not there)
        QCoreApplication::setLibraryPaths({QStringLiteral(NG_TEST_PLUGINS)});
        QVERIFY(isOn(effectsFor(u"blur"_s, {})));
        Steps steps;
        const Turn off = turnTo(u"blur"_s, false, effectsFor(u"blur"_s, {}));
        QCOMPARE(off.off, QStringList{u"better_blur_dx"_s});
        QVERIFY(write(off.entries, steps));
        QVERIFY(!isOn(effectsFor(u"blur"_s, {})));
        const Turn on = turnTo(u"blur"_s, true, effectsFor(u"blur"_s, {}));
        QCOMPARE(on.on, u"better_blur_dx"_s);
        QVERIFY(write(on.entries, steps));
        QVERIFY2(kwin().contains("better_blur_dxEnabled=true") && kwin().contains("blurEnabled=false"), kwin());
        QCoreApplication::setLibraryPaths({});
    }
    // one that came out after this page was written
    void newBlur()
    {
        QCoreApplication::setLibraryPaths({QStringLiteral(NG_TEST_NEWER)});
        const QString newer = u"somebodys_blur_ng"_s;
        QCOMPARE(effectsBehind(u"blur"_s).count(newer), 1);
        QCOMPARE(effectsBehind(u"blur"_s).constLast(), u"blur"_s);
        put(u"config/kwinrc"_s, "[Plugins]\nsomebodys_blur_ngEnabled=true\nblurEnabled=false\n");
        Running now = with({u"blur"_s, newer}, {newer});
        QVERIFY(isOn(effectsFor(u"blur"_s, now)));
        Steps steps;
        QCOMPARE(press(false, now, steps).off, QStringList{newer});
        QCOMPARE(press(true, now, steps).on, newer);
        QCOMPARE(now.loaded, QStringList{newer});
        QCoreApplication::setLibraryPaths({});
        QVERIFY(!effectsBehind(u"blur"_s).contains(newer));
    }
    void otherEffects()
    {
        for (const auto &[what, effect] : {std::pair(u"wobbly"_s, u"wobblywindows"_s), std::pair(u"dim"_s, u"diminactive"_s)}) {
            Running now = with({}, {});
            QVERIFY(!isOn(effectsFor(what, now)));
            const Turn on = turnTo(what, true, effectsFor(what, now));
            QCOMPARE(on.on, effect);
            Steps steps;
            QVERIFY(write(on.entries, steps));
            QCOMPARE(steps.size(), 1);
            QVERIFY2(kwin().contains(QString(effect + "Enabled=true"_L1).toUtf8()), kwin());
            QVERIFY(isOn(effectsFor(what, {})));
            now.loaded.append(effect);
            // back to its own default: not written
            QVERIFY(write(turnTo(what, false, effectsFor(what, now)).entries, steps));
            QVERIFY2(!kwin().contains(effect.toUtf8()), kwin());
        }
        QVERIFY(!QFile::exists(memoryFile()));
    }

    // what KWin was not there to hear, once it answers
    void leftToDo()
    {
        const auto left = [](const Turn &wish, const Running &now) {
            const Turn turn = leftOf(wish, effectsFor(u"blur"_s, now));
            return std::pair(turn.off, turn.on);
        };
        const QStringList both{u"blur"_s, u"better_blur_dx"_s};
        const Turn wish{.off = {u"better_blur_dx"_s}, .on = u"blur"_s, .entries = {}, .kept = {}};
        const std::pair<QStringList, QString> nothing;
        put(u"config/kwinrc"_s, "[Plugins]\nbetter_blur_dxEnabled=false\nblurEnabled=true\n");
        QCOMPARE(left(wish, with(both, {u"better_blur_dx"_s})), std::pair(wish.off, wish.on));
        QCOMPARE(left(wish, with(both, {u"blur"_s})), nothing);
        QCOMPARE(left(wish, with(both, {}, {u"blur"_s})), nothing);
        // (chosen otherwise meanwhile: never two)
        put(u"config/kwinrc"_s, "[Plugins]\nbetter_blur_dxEnabled=true\nblurEnabled=false\n");
        QCOMPARE(left(wish, with(both, {u"better_blur_dx"_s})), nothing);
        QCOMPARE(left(wish, with(both, {})), nothing);
    }

    // --- Alt+Tab

    void pictures()
    {
        QVERIFY(layouts().isEmpty());
        QCOMPARE(shownLayout(u"gone"_s, layouts()), u"thumbnail_grid"_s);
        put(u"share/kwin/tabbox/compact/contents/ui/main.qml"_s, "Item {}");
        put(u"share/kwin/tabbox/compact/metadata.json"_s, R"({"KPlugin":{"Id":"compact","Name":"Compact"}})");
        put(u"share/kwin/tabbox/thumbnail_grid/contents/ui/main.qml"_s, "Item {}");
        put(u"share/kwin/tabbox/broken/metadata.json"_s, R"({"KPlugin":{"Id":"broken","Name":"Broken"}})");
        put(u"data/kwin/tabbox/compact/contents/ui/main.qml"_s, "Item { }");
        // (KDE's in our order, whatever they are called; the others by name)
        for (const auto &[id, name] : {std::pair(u"coverswitch"_s, "Alpha"), std::pair(u"big_icons"_s, "Zulu"), std::pair(u"abc"_s, "Theirs"), std::pair(u"xyz"_s, "Another")}) {
            put("share/kwin/tabbox/"_L1 + id + "/contents/ui/main.qml"_L1, "Item {}");
            put("share/kwin/tabbox/"_L1 + id + "/metadata.json"_L1, QByteArray(R"({"KPlugin":{"Id":"x","Name":"%1"}})").replace("%1", name));
        }
        const auto all = layouts();
        QStringList ids;
        for (const Layout &one : all) {
            ids.append(one.id);
        }
        QCOMPARE(ids, (QStringList{u"thumbnail_grid"_s, u"compact"_s, u"big_icons"_s, u"coverswitch"_s, u"xyz"_s, u"abc"_s}));
        QCOMPARE(all.at(0).id, u"thumbnail_grid"_s);
        QCOMPARE(all.at(1).id, u"compact"_s);
        QVERIFY(all.at(1).file.contains("/data/"_L1)); // (the user's own wins)
        QCOMPARE(shownLayout(u"compact"_s, all), u"compact"_s);
        QCOMPARE(shownLayout(u"broken"_s, all), u"thumbnail_grid"_s);
    }
    void keys()
    {
        QLocale::setDefault(QLocale::c());
        const QString action = u"Switch One Desktop to the Left"_s;
        QCOMPARE(shortcutsOf(action, u"Meta+Ctrl+Left"_s).size(), 1);
        QCOMPARE(shortcutsOf(action, u"Meta+Ctrl+Left"_s).constFirst().constLast(), u"\u2190"_s);
        QCOMPARE(shortcutsOf(action, u"Meta+Ctrl+Left"_s).constFirst().size(), 3);
        put(u"config/kglobalshortcutsrc"_s, "[kwin]\nSwitch One Desktop to the Left=none,Meta+Ctrl+Left,Left\nWalk Through Windows=Meta+Tab\\tAlt+Tab,Meta+Tab\\tAlt+Tab,Walk\n");
        QVERIFY(shortcutsOf(action, u"Meta+Ctrl+Left"_s).isEmpty());
        QCOMPARE(shortcutsOf(u"Walk Through Windows"_s, {}).size(), 2);
    }
};

QTEST_GUILESS_MAIN(WindowsTest)

#include "windowstest.moc"
