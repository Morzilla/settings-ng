/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Settings NG: from the click on a row to its page.
//
// Making a page holds the program for a few tenths of a second, and nothing can be painted meanwhile. So a page that takes
// time is not made in the click itself: first a stand-in for it is put up (`cover`: its title and a few empty cards), and
// the page is made when that has reached the screen (`covered`). Of several clicks in a row only the last one gets its
// page: one that comes before the page is begun takes its place, and one that came while it was being made is heard before
// the page is shown, which then is not.

#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QTimer>

#include <functional>

class PageTurn : public QObject
{
    Q_OBJECT
public:
    using Step = std::function<void()>;

    explicit PageTurn(QObject *parent = nullptr);

    // Goes to a page: `make` makes it, `show` puts it up. One that is quick is made and shown at once, with no stand-in
    // (unless there is one up already, that stays until the page is there). `settle`: for a page that goes on
    // changing its looks right after it is made: it stays under the stand-in until the program has nothing more to do, and
    // no longer than this, in ms.
    void ask(const QString &page, bool quick, const Step &make, const Step &show, int settle = 0);
    // The stand-in has been painted
    void covered();
    // The page that was there is wanted after all (only while the next one has not been begun: see begun)
    void forget();

    // the page on its way (empty: none)
    QString awaited() const;
    // the page that was there is gone, or going
    bool begun() const;

    // How long the stand-in is given to be painted, before the page is made anyway (a window that is minimised or covered
    // paints nothing), and to get from there to the screen, with the row's new colours beside it
    static constexpr int PaintPatience = 150;
    static constexpr int ScreenPatience = 12;
    // The program has nothing more to do when this many of these moments (in ms) in a row have come in time
    static constexpr int QuietMoments = 3;
    static constexpr int Moment = 8;

Q_SIGNALS:
    void cover(const QString &page);
    void uncover();

private:
    void go();
    void settled();
    void finish();

    struct Turn {
        QString page;
        Step make;
        Step show;
        int settle = 0;
    };
    Turn m_next; // (asked for, not begun)
    Turn m_made; // (made, not shown)
    QString m_making;
    bool m_up = false; // (the stand-in)
    bool m_painted = false;
    QTimer m_wait;
    QTimer m_showing;
    QElapsedTimer m_settling;
    qint64 m_moment = 0; // (when the last one came)
    int m_quiet = 0;
};
