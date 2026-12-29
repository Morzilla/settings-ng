/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Where the screens may stand, how they are remembered and put back, what they are called

#include "places.h"
#include "screennames.h"
#include "state.h"
#include "uses.h"
#include "wayback.h"

#include <KScreen/Config>
#include <KScreen/Mode>
#include <KScreen/Output>
#include <KScreen/Screen>

#include <QTest>

#include <functional>

using namespace Qt::StringLiterals;
using namespace NgScreens;
using namespace NgScreenNames;

namespace
{
KScreen::OutputPtr screen(int id, const QString &name, const QSize &size, const QPoint &pos, uint32_t priority, bool on = true)
{
    auto output = KScreen::OutputPtr::create();
    output->setId(id);
    output->setName(name);
    output->setUuid(u"uuid-"_s + name);
    output->setConnected(true);
    KScreen::ModeList modes;
    int number = id * 10;
    for (const auto &[wide, rate] : {std::pair(size, 60.0F), std::pair(size, 144.0F), std::pair(QSize(1280, 720), 60.0F)}) {
        auto mode = KScreen::ModePtr::create();
        mode->setId(QString::number(number++));
        mode->setSize(wide);
        mode->setRefreshRate(rate);
        modes.insert(mode->id(), mode);
    }
    output->setModes(modes);
    output->setPreferredModes({QString::number(id * 10)});
    output->setCurrentModeId(QString::number(id * 10));
    output->setCapabilities(KScreen::Output::Capability::Disable);
    output->setPos(pos);
    output->setScale(1);
    output->setRotation(KScreen::Output::None);
    output->setEnabled(on);
    output->setPriority(on ? priority : 0);
    return output;
}

KScreen::ConfigPtr desk(const QList<KScreen::OutputPtr> &screens)
{
    auto config = KScreen::ConfigPtr::create();
    config->setScreen(KScreen::ScreenPtr::create());
    for (const auto &output : screens) {
        config->addOutput(output);
    }
    settle(config, {}, false);
    return config;
}

KScreen::OutputPtr of(const KScreen::ConfigPtr &config, const QString &name)
{
    const auto outputs = config->connectedOutputs();
    for (const auto &output : outputs) {
        if (output->name() == name) {
            return output;
        }
    }
    return {};
}

const QString One = u"DP-1"_s;
const QString Two = u"HDMI-A-1"_s;
const QString Three = u"eDP-1"_s;

// the screens on a desk with a KWin that remembers the places for each set of them, as it does
class Desk
{
public:
    explicit Desk(const QList<KScreen::OutputPtr> &screens)
        : config(desk(screens))
    {
    }

    void unplug(const QString &name)
    {
        change(name, false);
    }
    void plug(const QString &name)
    {
        change(name, true);
    }

    KScreen::ConfigPtr config;

private:
    void change(const QString &name, bool there)
    {
        m_sets.insert(stateOf(config).keys(), stateOf(config));
        const auto outputs = config->outputs();
        for (const auto &output : outputs) {
            if (output->name() == name) {
                output->setConnected(there);
            }
        }
        const State known = m_sets.value(stateOf(config).keys());
        if (!known.isEmpty()) {
            State places = known;
            for (QVariantMap &values : places) {
                values.removeIf([](const auto &setting) {
                    return setting.key() != "uuid"_L1 && !isPlace(setting.key());
                });
            }
            assign(config, places);
        } else {
            const auto left = config->connectedOutputs();
            for (const auto &output : left) {
                output->setEnabled(true);
                output->setReplicationSource(0);
            }
            settle(config, {}, true);
        }
    }

    QMap<QStringList, State> m_sets;
};

// what the page does: the change, and what it tells the guard
WayBack tried(const KScreen::ConfigPtr &config, const std::function<void()> &change, bool closed = false)
{
    const State before = stateOf(config);
    change();
    return WayBack(before, difference(before, stateOf(config), true), closed);
}

// as the guard does it: until nothing changes any more. True: it has nothing to wait for
bool giveBack(WayBack &way, const KScreen::ConfigPtr &config, bool closed = false)
{
    for (int i = 0; i < 5; ++i) {
        const State now = stateOf(config);
        if (!way.put(config, closed) || difference(stateOf(config), now).isEmpty()) {
            return way.done(config, closed);
        }
    }
    return false;
}
}

class ScreensTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void touches()
    {
        const QRect one(0, 0, 1920, 1080);
        QVERIFY(touch(one, {1920, 0, 100, 100}));
        QVERIFY(touch(one, {1921, 0, 100, 100})); // (the rounding of a fraction)
        QVERIFY(!touch(one, {1925, 0, 100, 100}));
        QVERIFY(!touch(one, {1920, 1080, 100, 100})); // (a corner: the pointer does not pass)
        QVERIFY(!overlap(one, {1919, 0, 100, 100}));
        QVERIFY(overlap(one, {1900, 0, 100, 100}));
        QVERIFY(inOrder({one}));
        QVERIFY(inOrder({one, {1920, 200, 100, 100}, {-100, 0, 100, 100}}));
        QVERIFY(!inOrder({one, {1920, 200, 100, 100}, {-200, 0, 100, 100}}));
        QVERIFY(!inOrder({one, {1920, 0, 1000, 1000}, {2000, 0, 1000, 1000}}));
    }

    void lands_data()
    {
        QTest::addColumn<QPoint>("wanted");
        QTest::addColumn<QPoint>("place");
        QTest::newRow("on the right, on the line") << QPoint(1900, 30) << QPoint(1920, 0);
        QTest::newRow("on the right, off the lines") << QPoint(1990, 100) << QPoint(1920, 100);
        QTest::newRow("feet together") << QPoint(1900, 350) << QPoint(1920, 360);
        QTest::newRow("in the middle") << QPoint(1950, 190) << QPoint(1920, 180);
        QTest::newRow("on the left") << QPoint(-1300, 5) << QPoint(-1280, 0);
        QTest::newRow("above") << QPoint(300, -900) << QPoint(320, -720);
        QTest::newRow("below") << QPoint(100, 1300) << QPoint(100, 1080);
        QTest::newRow("far away it comes back") << QPoint(9000, 0) << QPoint(1920, 0);
        QTest::newRow("on top of it") << QPoint(1500, 100) << QPoint(1920, 100);
    }
    void lands()
    {
        QFETCH(QPoint, wanted);
        QFETCH(QPoint, place);
        const QList<QRect> others{{0, 0, 1920, 1080}};
        QCOMPARE(landing({1280, 720}, wanted, others, 40), place);
    }

    void landsNowhereElse()
    {
        // whatever is asked, among three others: beside one, over none
        const QList<QRect> others{{0, 0, 1920, 1080}, {1920, 0, 1440, 2560}, {-1280, 300, 1280, 720}};
        for (int x = -4000; x <= 5000; x += 333) {
            for (int y = -3000; y <= 4000; y += 277) {
                const QRect place(landing({1422, 800}, {x, y}, others, 60), QSize(1422, 800));
                QVERIFY2(inOrder(others + QList<QRect>{place}), qPrintable(u"%1 %2"_s.arg(x).arg(y)));
            }
        }
        QCOMPARE(landing({100, 100}, {7, 8}, {}, 10), QPoint(7, 8));
    }

    void steps()
    {
        const QList<QRect> others{{0, 0, 1920, 1080}};
        QRect screen(1920, 0, 1280, 720);
        // down the side, line by line, then below
        screen.moveTopLeft(next(screen, others, {0, 1}));
        QCOMPARE(screen.topLeft(), QPoint(1920, 180));
        screen.moveTopLeft(next(screen, others, {0, 1}));
        QCOMPARE(screen.topLeft(), QPoint(1920, 360));
        screen.moveTopLeft(next(screen, others, {0, 1}));
        QCOMPARE(screen.y(), 1080);
        // and it always gets to the other side
        screen.moveTopLeft({1920, 0});
        for (int i = 0; i < 6; ++i) {
            screen.moveTopLeft(next(screen, others, {-1, 0}));
        }
        QCOMPARE(screen.x(), -1280);
        QCOMPARE(next(screen, others, {-1, 0}), screen.topLeft());
        QCOMPARE(next({0, 0, 10, 10}, {}, {1, 0}), QPoint(0, 0));
    }

    void tidies()
    {
        const QList<QRect> well{{0, 0, 1920, 1080}, {1920, 0, 1280, 720}};
        QCOMPARE(tidied(well, 0), well);
        // the first has become narrower: the others follow
        const auto hole = tidied({{0, 0, 1536, 864}, {1920, 0, 1280, 720}, {3200, 0, 1280, 720}}, 0);
        QVERIFY(inOrder(hole));
        QCOMPARE(hole.at(0), QRect(0, 0, 1536, 864));
        QCOMPARE(hole.at(1).x(), 1536);
        QCOMPARE(hole.at(2).x(), 1536 + 1280);
        // larger: over the other
        const auto over = tidied({{0, 0, 3840, 2160}, {1920, 0, 1280, 720}}, 0);
        QVERIFY(inOrder(over));
        QCOMPARE(over.at(0), QRect(0, 0, 3840, 2160));
        QVERIFY(tidied({}, 0).isEmpty());
    }

    void remembers()
    {
        const auto config = desk({screen(1, One, {2560, 1440}, {0, 0}, 1), screen(2, Two, {1920, 1080}, {2560, 0}, 2)});
        const State before = stateOf(config);
        QCOMPARE(fromJson(toJson(before)).keys(), before.keys());
        QVERIFY(difference(before, stateOf(config)).isEmpty());

        const auto two = of(config, Two);
        two->setCurrentModeId(u"22"_s);
        two->setScale(1.35);
        two->setRotation(KScreen::Output::Left);
        two->setBrightness(0.4);
        const State was = difference(before, stateOf(config));
        QCOMPARE(was.keys(), QStringList{Two});
        QCOMPARE(was.value(Two).value(u"mode"_s).toString(), u"1920x1080@60000"_s);
        QVERIFY(isRisky(was));
        QVERIFY(!difference(before, stateOf(config), true).value(Two).contains(u"brightness"_s));

        // through the pipe of the guard, and back
        QVERIFY(put(config, fromJson(toJson(before)), true));
        QCOMPARE(two->currentModeId(), u"20"_s);
        QCOMPARE(two->scale(), 1.0);
        QCOMPARE(two->rotation(), KScreen::Output::None);
        QCOMPARE(two->pos(), QPoint(2560, 0));
        QCOMPARE(two->brightness(), 0.4); // (not on trial)
        QVERIFY(put(config, was));
        QVERIFY(holds(was, stateOf(config)));
    }

    // the two halves of HDR, that another program may have set apart
    void halfOfHdr()
    {
        const auto config = desk({screen(1, One, {2560, 1440}, {0, 0}, 1)});
        const auto one = of(config, One);
        one->setCapabilities({KScreen::Output::Capability::HighDynamicRange, KScreen::Output::Capability::WideColorGamut});
        one->setHdrEnabled(false);
        one->setWcgEnabled(true);
        const State before = stateOf(config);
        auto way = tried(config, [&] {
            one->setHdrEnabled(true);
        });
        QVERIFY(giveBack(way, config));
        QVERIFY(!one->isHdrEnabled() && one->isWcgEnabled());
        // (the page's switch turns off both, and only one of them was on)
        way = tried(config, [&] {
            one->setHdrEnabled(false);
            one->setWcgEnabled(false);
        });
        QVERIFY(giveBack(way, config));
        QVERIFY(difference(before, stateOf(config)).isEmpty());
        QVERIFY(isRisky(u"wcg"_s));
    }

    // a copy is of a screen, not of a plug: only the copy was on trial, and its original comes back on another plug
    void copyOfOneThatMoved()
    {
        const auto config = desk({screen(1, One, {2560, 1440}, {0, 0}, 1), screen(2, Two, {1920, 1080}, {2560, 0}, 2)});
        of(config, Two)->setReplicationSource(1);
        settle(config, {}, false);
        auto way = tried(config, [&] {
            of(config, Two)->setReplicationSource(0);
            of(config, Two)->setPos({2560, 0});
        });
        way = WayBack::fromJson(way.toJson());
        of(config, One)->setName(u"DP-9"_s);
        QVERIFY(giveBack(way, config));
        QCOMPARE(of(config, Two)->replicationSource(), 1);
        // (and not of another one that is on that plug now)
        of(config, Two)->setReplicationSource(1);
        const State copy{{Two, stateOf(config).value(Two)}};
        of(config, u"DP-9"_s)->setUuid(u"somebody else"_s);
        put(config, copy);
        QCOMPARE(of(config, Two)->replicationSource(), 0);
    }

    void calm()
    {
        const auto config = desk({screen(1, One, {2560, 1440}, {0, 0}, 1)});
        const State before = stateOf(config);
        of(config, One)->setBrightness(0.5);
        of(config, One)->setSharpness(0.3);
        QVERIFY(!isRisky(difference(before, stateOf(config))));
        QVERIFY(!isRisky(State()));
        // (they change what goes through the cable)
        of(config, One)->setOverscan(3);
        QVERIFY(isRisky(difference(before, stateOf(config))));
        for (const QString &setting : {u"power"_s, u"range"_s, u"bits"_s, u"hdr"_s, u"wcg"_s}) {
            QVERIFY(isRisky(setting));
        }
    }

    void onlyWhatIsSaid()
    {
        // what another has changed meanwhile stays
        const auto config = desk({screen(1, One, {2560, 1440}, {0, 0}, 1), screen(2, Two, {1920, 1080}, {2560, 0}, 2)});
        assign(config, {{One, {{u"brightness"_s, 500}}}});
        QCOMPARE(of(config, One)->brightness(), 0.5);
        of(config, Two)->setPos({3000, 40});
        assign(config, {{One, {{u"sharpness"_s, 500}}}});
        QCOMPARE(of(config, Two)->pos(), QPoint(3000, 40));
        QVERIFY(!moves({{One, {{u"brightness"_s, 500}, {u"priority"_s, 2}}}}));
        QVERIFY(moves({{One, {{u"x"_s, 500}}}}));
        State state{{One, {{u"scale"_s, 120}}}};
        merge(state, {{One, {{u"scale"_s, 240}, {u"x"_s, 1}}}}, false);
        QCOMPARE(state.value(One), (QVariantMap{{u"scale"_s, 120}, {u"x"_s, 1}}));
        merge(state, {{One, {{u"scale"_s, 240}}}}, true);
        QCOMPARE(state.value(One).value(u"scale"_s).toInt(), 240);
    }

    void goesBack()
    {
        const auto config = desk({screen(1, One, {2560, 1440}, {0, 0}, 1), screen(2, Two, {1920, 1080}, {2560, 0}, 2)});
        const State before = stateOf(config);
        auto way = tried(config, [&] {
            of(config, One)->setScale(2);
            settle(config, {}, true);
        });
        way = WayBack::fromJson(way.toJson());
        QVERIFY(way.isValid());
        QVERIFY(!WayBack::fromJson("nothing").isValid());
        QVERIFY(giveBack(way, config));
        QVERIFY(difference(before, stateOf(config)).isEmpty());
    }

    void goesBackWithWhatCameAfter()
    {
        const auto config = desk({screen(1, One, {2560, 1440}, {0, 0}, 1), screen(2, Two, {1920, 1080}, {2560, 0}, 2)});
        const State before = stateOf(config);
        auto way = tried(config, [&] {
            of(config, One)->setScale(2);
            settle(config, {}, true);
        });
        const State between = stateOf(config);
        of(config, Two)->setRotation(KScreen::Output::Left);
        way.add(difference(between, stateOf(config), true));
        QVERIFY(giveBack(way, config));
        QVERIFY(difference(before, stateOf(config)).isEmpty());
    }

    void leavesTheOthersAlone()
    {
        // somebody else turns the second one during the trial of the first
        const auto config = desk({screen(1, One, {2560, 1440}, {0, 0}, 1), screen(2, Two, {1920, 1080}, {2560, 0}, 2)});
        of(config, One)->setVrrPolicy(KScreen::Output::VrrPolicy::Never);
        auto way = tried(config, [&] {
            of(config, One)->setVrrPolicy(KScreen::Output::VrrPolicy::Always);
        });
        of(config, Two)->setRotation(KScreen::Output::Left);
        of(config, Two)->setScale(1.5);
        QVERIFY(giveBack(way, config));
        QCOMPARE(of(config, One)->vrrPolicy(), KScreen::Output::VrrPolicy::Never);
        QCOMPARE(of(config, Two)->rotation(), KScreen::Output::Left);
        QCOMPARE(of(config, Two)->scale(), 1.5);
    }

    void unplugged_data()
    {
        QTest::addColumn<QString>("how");
        QTest::addColumn<QString>("gone");
        for (const QString &gone : {One, Two}) {
            for (const char *how : {"same", "only/DP-1", "only/HDMI-A-1", "moved", "scale"}) {
                QTest::newRow(qPrintable(QLatin1StringView(how) + u" without "_s + gone)) << QString::fromLatin1(how) << gone;
            }
        }
    }
    void unplugged()
    {
        QFETCH(QString, how);
        QFETCH(QString, gone);
        Desk desk({screen(1, One, {2560, 1440}, {0, 0}, 1), screen(2, Two, {1920, 1080}, {2560, 0}, 2)});
        const auto config = desk.config;
        const State before = stateOf(config);
        auto way = tried(config, [&] {
            if (how == "moved"_L1) {
                of(config, Two)->setPos({-1920, 0});
                settle(config, {}, true);
            } else if (how == "scale"_L1) {
                of(config, One)->setScale(2);
                settle(config, {}, true);
            } else {
                QVERIFY(use(config, how));
            }
        });
        desk.unplug(gone);
        QVERIFY(!giveBack(way, config));
        QCOMPARE(config->connectedOutputs().size(), 1);
        QVERIFY(config->connectedOutputs().first()->isEnabled());
        desk.plug(gone);
        QVERIFY(giveBack(way, config));
        QVERIFY2(difference(before, stateOf(config)).isEmpty(), toJson(difference(before, stateOf(config))).constData());
    }

    void unpluggedAndUsed()
    {
        // what is done with the one that is left is not undone when the other comes back
        Desk desk({screen(1, One, {2560, 1440}, {0, 0}, 1), screen(2, Two, {1920, 1080}, {2560, 0}, 2)});
        const auto config = desk.config;
        auto way = tried(config, [&] {
            of(config, One)->setScale(2);
            settle(config, {}, true);
        });
        desk.unplug(Two);
        QVERIFY(!giveBack(way, config));
        QCOMPARE(of(config, One)->scale(), 1.0);
        of(config, One)->setScale(1.5);
        desk.plug(Two);
        QVERIFY(giveBack(way, config));
        QCOMPARE(of(config, One)->scale(), 1.5);
        QVERIFY(inOrder({QRect(of(config, One)->pos(), config->logicalSizeForOutputInt(*of(config, One))), QRect(of(config, Two)->pos(), QSize(1920, 1080))}));
    }

    // the restorer is started again (KWin went down) while it waits: it goes on from where it was
    void startedAgainWhileItWaits()
    {
        Desk desk({screen(1, One, {2560, 1440}, {0, 0}, 1), screen(2, Two, {1920, 1080}, {2560, 0}, 2)});
        const auto config = desk.config;
        auto way = tried(config, [&] {
            of(config, One)->setScale(2);
            settle(config, {}, true);
        });
        desk.unplug(Two);
        QVERIFY(!giveBack(way, config));
        QCOMPARE(of(config, One)->scale(), 1.0);
        QVERIFY(!way.was().value(One).contains(u"scale"_s));
        // (the user goes on with the one that is left)
        of(config, One)->setScale(1.5);
        way = WayBack::fromJson(way.toJson());
        QVERIFY(!giveBack(way, config));
        QCOMPARE(of(config, One)->scale(), 1.5);
        desk.plug(Two);
        QVERIFY(giveBack(way, config));
        QCOMPARE(of(config, One)->scale(), 1.5);
        QVERIFY(!way.lacks());
    }

    // a resolution that the screen has no more is told, not taken for done
    void modeThatIsGone_data()
    {
        QTest::addColumn<bool>("unplugged");
        QTest::newRow("there all the time") << false;
        QTest::newRow("unplugged meanwhile") << true;
    }
    void modeThatIsGone()
    {
        QFETCH(bool, unplugged);
        Desk desk({screen(1, One, {2560, 1440}, {0, 0}, 1), screen(2, Two, {1920, 1080}, {2560, 0}, 2)});
        const auto config = desk.config;
        const auto two = of(config, Two);
        auto way = tried(config, [&] {
            two->setCurrentModeId(u"22"_s);
            two->setRotation(KScreen::Output::Left);
            settle(config, {}, true);
        });
        KScreen::ModeList modes = two->modes();
        modes.remove(u"20"_s);
        modes.remove(u"21"_s);
        if (unplugged) {
            desk.unplug(Two);
            QVERIFY(!giveBack(way, config));
            QVERIFY(!way.lacks());
        }
        two->setModes(modes);
        if (unplugged) {
            desk.plug(Two);
        }
        QVERIFY(!way.isOffered(config, false));
        QVERIFY(giveBack(way, config));
        QVERIFY(way.lacks());
        QVERIFY(WayBack::fromJson(way.toJson()).lacks());
        QCOMPARE(two->currentModeId(), u"22"_s);
        QCOMPARE(two->rotation(), KScreen::Output::None); // (the rest is back)
    }

    void anotherIsPlugged()
    {
        // a third one comes during the trial, and goes later
        const auto third = screen(3, Three, {1920, 1200}, {0, 0}, 3);
        Desk desk({screen(1, One, {2560, 1440}, {0, 0}, 1), screen(2, Two, {1920, 1080}, {2560, 0}, 2), third});
        const auto config = desk.config;
        desk.unplug(Three);
        const State before = stateOf(config);
        auto way = tried(config, [&] {
            QVERIFY(use(config, u"same"_s));
        });
        desk.plug(Three);
        QVERIFY(!giveBack(way, config));
        desk.unplug(Three);
        QVERIFY(giveBack(way, config));
        QVERIFY(difference(before, stateOf(config)).isEmpty());
    }

    void lidClosed()
    {
        // the size of the other one is on trial, and the computer is closed: its own screen stays off
        const auto panel = screen(3, Three, {1920, 1200}, {0, 0}, 1);
        panel->setType(KScreen::Output::Panel);
        const auto config = desk({panel, screen(1, One, {2560, 1440}, {1920, 0}, 2)});
        auto way = tried(config, [&] {
            of(config, One)->setScale(2);
        });
        QVERIFY(use(config, u"only/DP-1"_s));
        auto kept = way;
        QVERIFY(giveBack(way, config, true));
        QVERIFY(!of(config, Three)->isEnabled());
        QCOMPARE(of(config, One)->scale(), 1.0);
        // (the same, but nobody has closed anything: that was the user's own doing, and stays as well)
        QVERIFY(giveBack(kept, config, false));
        QVERIFY(!of(config, Three)->isEnabled());
    }

    void lidClosedOnTheOnlyOne()
    {
        // the laptop's own screen was turned off by the trial: it is given back when the computer is opened
        const auto panel = screen(3, Three, {1920, 1200}, {0, 0}, 1);
        panel->setType(KScreen::Output::Panel);
        const auto config = desk({panel, screen(1, One, {2560, 1440}, {1920, 0}, 2)});
        const State before = stateOf(config);
        auto way = tried(config, [&] {
            QVERIFY(use(config, u"only/DP-1"_s));
        });
        QVERIFY(!giveBack(way, config, true));
        QVERIFY(!of(config, Three)->isEnabled());
        QVERIFY(giveBack(way, config, false));
        QVERIFY(difference(before, stateOf(config)).isEmpty());
    }

    void anotherOnThePlug()
    {
        const auto config = desk({screen(1, One, {2560, 1440}, {0, 0}, 1), screen(2, Two, {1920, 1080}, {2560, 0}, 2)});
        State state = stateOf(config);
        state[Two][u"uuid"_s] = u"somebody else"_s;
        state[Two][u"scale"_s] = 240;
        QCOMPARE(missing(config, state), QStringList{Two});
        put(config, state);
        QCOMPARE(of(config, Two)->scale(), 1.0);
        // the same one on another plug
        state[Two][u"uuid"_s] = QString(u"uuid-"_s + Two);
        state.insert(u"DP-9"_s, state.take(Two));
        QVERIFY(missing(config, state).isEmpty());
        put(config, state);
        QCOMPARE(of(config, Two)->scale(), 2.0);
    }

    void neverAllOff()
    {
        const auto config = desk({screen(1, One, {2560, 1440}, {0, 0}, 1), screen(2, Two, {1920, 1080}, {2560, 0}, 2)});
        State state = stateOf(config);
        state[One][u"on"_s] = false;
        state[Two][u"on"_s] = false;
        put(config, state);
        QVERIFY(of(config, One)->isEnabled() || of(config, Two)->isEnabled());
    }

    void noSuchSize()
    {
        const auto config = desk({screen(1, One, {2560, 1440}, {0, 0}, 1)});
        QVERIFY(!put(config, {{One, {{u"mode"_s, u"800x600@60000"_s}}}}));
        QCOMPARE(of(config, One)->currentModeId(), u"10"_s);
        // (a rhythm told with a little less care)
        QVERIFY(put(config, {{One, {{u"mode"_s, u"2560x1440@143990"_s}}}}));
        QCOMPARE(of(config, One)->currentModeId(), u"11"_s);
    }

    void settles()
    {
        // negative places, and a copy of a screen that is off
        const auto config = desk({screen(1, One, {2560, 1440}, {0, 0}, 1), screen(2, Two, {1920, 1080}, {2560, 0}, 2)});
        of(config, One)->setPos({-1920, -100});
        of(config, Two)->setPos({640, -100});
        settle(config, {}, true);
        QCOMPARE(of(config, One)->pos(), QPoint(0, 0));
        QCOMPARE(of(config, Two)->pos(), QPoint(2560, 0));
        of(config, Two)->setReplicationSource(1);
        settle(config, {}, true);
        QCOMPARE(of(config, Two)->pos(), QPoint(0, 0));
        of(config, One)->setEnabled(false);
        settle(config, {}, true);
        QCOMPARE(of(config, Two)->replicationSource(), 0);
        QCOMPARE(of(config, Two)->priority(), 1u);
    }

    void uses()
    {
        const auto config = desk({screen(1, One, {2560, 1440}, {0, 0}, 1), screen(2, Two, {1920, 1080}, {2560, 0}, 2)});
        QCOMPARE(useOf(config), u"beside"_s);
        QVERIFY(use(config, u"same"_s));
        QCOMPARE(useOf(config), u"same"_s);
        QCOMPARE(of(config, Two)->replicationSource(), 1);
        QVERIFY(use(config, u"only/HDMI-A-1"_s));
        QCOMPARE(useOf(config), u"only/HDMI-A-1"_s);
        QVERIFY(!of(config, One)->isEnabled());
        QCOMPARE(mainOf(config)->name(), Two);
        QCOMPARE(of(config, Two)->pos(), QPoint(0, 0));
        QVERIFY(use(config, u"beside"_s));
        QCOMPARE(useOf(config), u"beside"_s);
        QCOMPARE(mainOf(config)->name(), Two); // (it stays the main one)
        QCOMPARE(of(config, One)->pos(), QPoint(1920, 0));
        QVERIFY(!use(config, u"only/nobody"_s));
        QVERIFY(!use(config, u"upside down"_s));
    }

    void usesOfThree()
    {
        const auto config = desk({screen(1, One, {2560, 1440}, {0, 0}, 1), screen(2, Two, {1920, 1080}, {2560, 0}, 2), screen(3, Three, {1920, 1200}, {0, 0}, 0, false)});
        QCOMPARE(useOf(config), QString());
        QVERIFY(use(config, u"beside"_s));
        QCOMPARE(of(config, Three)->pos(), QPoint(4480, 0));
        QCOMPARE(of(config, Three)->priority(), 3u);
        of(config, Three)->setReplicationSource(2);
        QCOMPARE(useOf(config), QString());
        QVERIFY(use(config, u"same"_s));
        QCOMPARE(useOf(config), u"same"_s);
        QVERIFY(use(config, u"beside"_s));
        QList<QRect> places;
        for (const QString &name : {One, Two, Three}) {
            places.append(QRect(of(config, name)->pos(), config->logicalSizeForOutputInt(*of(config, name))));
        }
        QVERIFY(inOrder(places));
    }

    void cannotBeOff()
    {
        const auto config = desk({screen(1, One, {2560, 1440}, {0, 0}, 1), screen(2, Two, {1920, 1080}, {2560, 0}, 2)});
        of(config, One)->setCapabilities({});
        QVERIFY(!use(config, u"only/HDMI-A-1"_s));
        QVERIFY(use(config, u"only/DP-1"_s));
    }

    void brands_data()
    {
        QTest::addColumn<QString>("vendor");
        QTest::addColumn<QString>("brand");
        QTest::newRow("dell") << u"Dell Inc."_s << u"Dell"_s;
        QTest::newRow("lg") << u"GoldStar Company Ltd"_s << u"LG"_s;
        QTest::newRow("lg now") << u"LG Electronics"_s << u"LG"_s;
        QTest::newRow("asus") << u"Ancor Communications Inc"_s << u"ASUS"_s;
        QTest::newRow("hp") << u"Hewlett Packard"_s << u"HP"_s;
        QTest::newRow("samsung") << u"Samsung Electric Company"_s << u"Samsung"_s;
        QTest::newRow("another") << u"Seiko Epson Corporation"_s << u"Seiko Epson"_s;
        QTest::newRow("china") << u"Beihai Century Joint Innovation Technology Co.,Ltd"_s << u"Beihai Century Joint Innovation"_s;
        QTest::newRow("company") << u"Technology Company"_s << u"Technology"_s;
        QTest::newRow("unknown") << u"Unknown"_s << QString();
        QTest::newRow("none") << QString() << QString();
    }
    void brands()
    {
        QFETCH(QString, vendor);
        QFETCH(QString, brand);
        QCOMPARE(brandOf(vendor), brand);
    }

    void inches()
    {
        QCOMPARE(inchesOf({597, 336}), 27);
        QCOMPARE(inchesOf({309, 174}), 14);
        QCOMPARE(inchesOf({160, 90}), 0);
        QCOMPARE(inchesOf({1600, 900}), 0);
        QCOMPARE(inchesOf({16, 9}), 0);
        QCOMPARE(inchesOf({0, 0}), 0);
        QCOMPARE(inchesOf({1210, 680}), 55);
    }

    void words()
    {
        QCOMPARE(modelOf(u"DELL U2723QE"_s, u"Dell Inc."_s), u"U2723QE"_s);
        QCOMPARE(modelOf(u"DELL"_s, u"Dell Inc."_s), u"DELL"_s);
        QCOMPARE(modelOf(QString(), QString()), QString());
        QCOMPARE(plugOf(u"HDMI-A-1"_s).kind, u"HDMI"_s);
        QCOMPARE(plugOf(u"HDMI-A-2"_s).number, 2);
        QCOMPARE(plugOf(u"DP-3"_s).kind, u"DisplayPort"_s);
        QCOMPARE(plugOf(u"DVI-D-1"_s).kind, u"DVI"_s);
        QCOMPARE(plugOf(u"eDP-1"_s).kind, QString());
        QCOMPARE(shapeOf({1366, 768}), u"16:9"_s);
        QCOMPARE(shapeOf({3440, 1440}), u"21:9"_s);
        QCOMPARE(shapeOf({1920, 1200}), u"16:10"_s);
        QCOMPARE(shapeOf({1000, 1000}), QString());
        QCOMPARE(shapeOf({}), QString());
    }
};

QTEST_GUILESS_MAIN(ScreensTest)

#include "screenstest.moc"
