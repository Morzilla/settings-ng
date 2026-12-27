/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "pageturn.h"

#include <utility>

PageTurn::PageTurn(QObject *parent)
    : QObject(parent)
{
    m_wait.setSingleShot(true);
    m_wait.setTimerType(Qt::PreciseTimer);
    connect(&m_wait, &QTimer::timeout, this, &PageTurn::go);
    m_showing.setSingleShot(true);
    connect(&m_showing, &QTimer::timeout, this, &PageTurn::settled);
    m_showing.setTimerType(Qt::PreciseTimer);
}

void PageTurn::ask(const QString &page, bool quick, const Step &make, const Step &show, int settle)
{
    m_next = {page, make, show, settle};
    // (a page made and not yet shown is not going to be)
    m_showing.stop();
    m_made = {};
    if (!m_making.isEmpty()) {
        return; // (asked from inside the making of another, that runs the events: its turn comes at the end of that)
    }
    if (quick && !m_up) {
        go();
        return;
    }
    m_up = true;
    m_painted = false;
    m_wait.start(PaintPatience);
    Q_EMIT cover(page);
}

void PageTurn::covered()
{
    // (painted again for reasons of its own: nothing new)
    if (m_up && !m_painted && !m_next.page.isEmpty() && m_making.isEmpty()) {
        m_painted = true;
        m_wait.start(ScreenPatience);
    }
}

void PageTurn::forget()
{
    m_wait.stop();
    m_next = {};
    if (m_up && m_making.isEmpty() && m_made.page.isEmpty()) {
        m_up = false;
        Q_EMIT uncover();
    }
}

QString PageTurn::awaited() const
{
    return !m_next.page.isEmpty() ? m_next.page : !m_making.isEmpty() ? m_making : m_made.page;
}

bool PageTurn::begun() const
{
    return !m_making.isEmpty() || !m_made.page.isEmpty();
}

void PageTurn::go()
{
    m_wait.stop();
    if (m_next.page.isEmpty()) {
        return;
    }
    Turn turn = std::exchange(m_next, {});
    m_making = turn.page;
    turn.make();
    m_making.clear();
    if (!m_next.page.isEmpty()) {
        // (another was asked for from inside)
        m_up = true;
        m_painted = false;
        m_wait.start(PaintPatience);
        Q_EMIT cover(m_next.page);
        return;
    }
    m_made = std::move(turn);
    if (m_up) {
        // (the clicks that came meanwhile first)
        m_settling.start();
        m_moment = 0;
        m_quiet = 0;
        m_showing.start(m_made.settle > 0 ? Moment : 0);
    } else {
        finish();
    }
}

void PageTurn::settled()
{
    const qint64 now = m_settling.elapsed();
    m_quiet = now - m_moment < Moment * 2 ? m_quiet + 1 : 0;
    m_moment = now;
    if (now < m_made.settle && m_quiet < QuietMoments) {
        m_showing.start(Moment);
        return;
    }
    finish();
}

void PageTurn::finish()
{
    const Turn turn = std::exchange(m_made, {});
    if (turn.page.isEmpty()) {
        return;
    }
    turn.show();
    if (m_up) {
        m_up = false;
        Q_EMIT uncover();
    }
}

#include "moc_pageturn.cpp"
