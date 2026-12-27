/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Which page comes up of several asked for one after the other, and what is seen meanwhile

#include "pageturn.h"

#include <QSignalSpy>
#include <QElapsedTimer>
#include <QTest>

using namespace Qt::StringLiterals;

class PageTurnTest : public QObject
{
    Q_OBJECT

    // What happened, in order: "cover A", "make A", "show A", "uncover"
    QStringList m_log;
    std::unique_ptr<PageTurn> m_turn;
    bool m_paints = true; // (whether the stand-in gets painted, as soon as it is up)

    void ask(const QString &page, bool quick = false, const PageTurn::Step &inside = {})
    {
        m_turn->ask(
            page,
            quick,
            [this, page, inside] {
                m_log << u"make "_s + page;
                if (inside) {
                    inside();
                }
            },
            [this, page] {
                m_log << u"show "_s + page;
            });
    }

private Q_SLOTS:
    void init()
    {
        m_log.clear();
        m_paints = true;
        m_turn = std::make_unique<PageTurn>();
        connect(m_turn.get(), &PageTurn::cover, this, [this](const QString &page) {
            m_log << u"cover "_s + page;
            if (m_paints) {
                QMetaObject::invokeMethod(m_turn.get(), &PageTurn::covered, Qt::QueuedConnection);
            }
        });
        connect(m_turn.get(), &PageTurn::uncover, this, [this] {
            m_log << u"uncover"_s;
        });
    }

    void slowPageIsCoveredFirst()
    {
        ask(u"A"_s);
        // (nothing is made in the click itself)
        QCOMPARE(m_log, QStringList{u"cover A"_s});
        QCOMPARE(m_turn->awaited(), u"A"_s);
        QVERIFY(!m_turn->begun());
        QTRY_COMPARE(m_log, (QStringList{u"cover A"_s, u"make A"_s, u"show A"_s, u"uncover"_s}));
        QVERIFY(m_turn->awaited().isEmpty());
        QVERIFY(!m_turn->begun());
    }

    void quickPageNeedsNoCover()
    {
        ask(u"A"_s, true);
        QCOMPARE(m_log, (QStringList{u"make A"_s, u"show A"_s}));
        QVERIFY(m_turn->awaited().isEmpty());
    }

    void onlyTheLastOfSeveralClicks()
    {
        ask(u"A"_s);
        ask(u"B"_s);
        ask(u"C"_s);
        QTRY_VERIFY(m_log.contains(u"uncover"_s));
        QTest::qWait(PageTurn::PaintPatience + 50);
        QCOMPARE(m_log, (QStringList{u"cover A"_s, u"cover B"_s, u"cover C"_s, u"make C"_s, u"show C"_s, u"uncover"_s}));
    }

    void aQuickOneAfterASlowOne()
    {
        // (the stand-in is up: the quick page comes in its place, and the slow one is never made)
        ask(u"A"_s);
        ask(u"B"_s, true);
        QTRY_VERIFY(m_log.contains(u"uncover"_s));
        QVERIFY(!m_log.contains(u"make A"_s));
        QCOMPARE(m_log.last(2), (QStringList{u"show B"_s, u"uncover"_s}));
    }

    void clicksWhileAPageIsMade()
    {
        // The clicks made while the program is held come all together when it is free again, before the page is shown
        ask(u"A"_s, false, [this] {
            QMetaObject::invokeMethod(
                this,
                [this] {
                    QVERIFY(m_turn->begun());
                    ask(u"B"_s);
                    ask(u"C"_s);
                },
                Qt::QueuedConnection);
        });
        QTRY_VERIFY(m_log.contains(u"uncover"_s));
        QCOMPARE(m_log, (QStringList{u"cover A"_s, u"make A"_s, u"cover B"_s, u"cover C"_s, u"make C"_s, u"show C"_s, u"uncover"_s}));
    }

    void aPageIsLeftToSettle()
    {
        // Under the stand-in until the program has nothing more to do: one that goes on working is waited for, up to a point
        QElapsedTimer time;
        int work = 0;
        QTimer busy;
        connect(&busy, &QTimer::timeout, this, [&] {
            QTest::qSleep(30);
            if (--work <= 0) {
                busy.stop();
            }
        });
        const auto turn = [&](int pieces) {
            m_log.clear();
            work = pieces;
            m_turn->ask(
                u"A"_s,
                false,
                [&] {
                    m_log << u"make A"_s;
                    time.start();
                    if (work > 0) {
                        busy.start(1);
                    }
                },
                [&] {
                    m_log << u"show A"_s;
                },
                200);
            QTRY_VERIFY(m_log.contains(u"uncover"_s));
            QCOMPARE(m_log, (QStringList{u"cover A"_s, u"make A"_s, u"show A"_s, u"uncover"_s}));
        };
        turn(3);
        QVERIFY(time.elapsed() >= 90);
        QCOMPARE(work, 0);
        turn(1000);
        QVERIFY(time.elapsed() >= 200);
        QVERIFY(work > 0);
        busy.stop();
    }

    void aPageThatSettlesIsStillLeftForAnother()
    {
        const auto made = [this] {
            m_log << u"make A"_s;
        };
        const auto shown = [this] {
            m_log << u"show A"_s;
        };
        m_turn->ask(u"A"_s, false, made, shown, 1000);
        QTRY_VERIFY(m_log.contains(u"make A"_s));
        ask(u"B"_s);
        QTRY_VERIFY(m_log.contains(u"uncover"_s));
        QTest::qWait(120);
        QCOMPARE(m_log, (QStringList{u"cover A"_s, u"make A"_s, u"cover B"_s, u"make B"_s, u"show B"_s, u"uncover"_s}));
    }

    void askedFromInsideTheMaking()
    {
        // (a page that asks something as it is made runs the events: a page is never begun inside another)
        ask(u"A"_s, false, [this] {
            ask(u"B"_s);
            m_log << u"end A"_s;
        });
        QTRY_VERIFY(m_log.contains(u"uncover"_s));
        QCOMPARE(m_log, (QStringList{u"cover A"_s, u"make A"_s, u"end A"_s, u"cover B"_s, u"make B"_s, u"show B"_s, u"uncover"_s}));

        // (nor inside a quick one)
        m_log.clear();
        ask(u"A"_s, true, [this] {
            ask(u"B"_s, true);
            m_log << u"end A"_s;
        });
        QTRY_VERIFY(m_log.contains(u"uncover"_s));
        QCOMPARE(m_log, (QStringList{u"make A"_s, u"end A"_s, u"cover B"_s, u"make B"_s, u"show B"_s, u"uncover"_s}));
    }

    void backToThePageThatWasThere()
    {
        ask(u"A"_s);
        m_turn->forget();
        QCOMPARE(m_log, (QStringList{u"cover A"_s, u"uncover"_s}));
        QVERIFY(m_turn->awaited().isEmpty());
        QTest::qWait(PageTurn::PaintPatience + 50);
        QCOMPARE(m_log.size(), 2);
        // (and with nothing on its way, nothing to forget)
        m_turn->forget();
        QCOMPARE(m_log.size(), 2);
    }

    void aWindowThatPaintsNothing()
    {
        m_paints = false;
        ask(u"A"_s);
        QTRY_COMPARE_WITH_TIMEOUT(m_log, (QStringList{u"cover A"_s, u"make A"_s, u"show A"_s, u"uncover"_s}), 2000);
    }

    void paintedAgainMeansNothing()
    {
        ask(u"A"_s);
        // (a stand-in painted over and over does not put its page off)
        QTimer again;
        connect(&again, &QTimer::timeout, m_turn.get(), &PageTurn::covered);
        again.start(1);
        QTRY_VERIFY_WITH_TIMEOUT(m_log.contains(u"uncover"_s), PageTurn::PaintPatience);
        QCOMPARE(m_log.count(u"make A"_s), 1);
    }
};

QTEST_GUILESS_MAIN(PageTurnTest)

#include "pageturntest.moc"
