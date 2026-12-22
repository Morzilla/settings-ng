/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "trial.h"

#include <QDBusConnection>
#include <QDBusMessage>

#include <cstdlib>

using namespace Qt::StringLiterals;

namespace
{
constexpr int Pace = 80; // between two requests, while the slider moves
constexpr int Moment = 1800; // that it stays after the last move
constexpr int Forgotten = 30000; // a slider held this long without moving it
constexpr int Again = 9000; // KWin ends it by itself after 15 seconds
constexpr int Step = 50; // KWin's own

QDBusMessage message(const QString &method)
{
    auto message = QDBusMessage::createMethodCall(u"org.kde.KWin.NightLight"_s, u"/org/kde/KWin/NightLight"_s, u"org.kde.KWin.NightLight"_s, method);
    message.setAutoStartService(false);
    return message;
}
}

Trial::Trial(QObject *parent)
    : QObject(parent)
{
    m_pace.setSingleShot(true);
    m_pace.setInterval(Pace);
    connect(&m_pace, &QTimer::timeout, this, [this] {
        if (m_warmth && m_warmth != m_sent) {
            send();
        }
    });
    m_moment.setSingleShot(true);
    connect(&m_moment, &QTimer::timeout, this, &Trial::chosen);
    m_again.setInterval(Again);
    connect(&m_again, &QTimer::timeout, this, &Trial::send);
    // KWin goes to a colour in small steps, and one asked for on its way there that is the same as the colour of that
    // instant is passed over: it goes on to the one before. Once it has settled, it is asked again.
    m_check.setInterval(400);
    connect(&m_check, &QTimer::timeout, this, [this] {
        if (m_warmth == 0 || m_corrections >= 3 || std::abs(m_onScreen - m_warmth) <= Step) {
            m_check.stop();
            return;
        }
        ++m_corrections;
        send();
    });
}

Trial::~Trial()
{
    end(true);
}

int Trial::warmth() const
{
    return m_warmth;
}

void Trial::show(int warmth)
{
    m_warmth = warmth;
    m_corrections = 0;
    m_moment.start(m_held ? Forgotten : Moment);
    if (!m_pace.isActive()) {
        send();
    }
}

void Trial::setHeld(bool held)
{
    m_held = held;
    if (m_warmth) {
        m_moment.start(held ? Forgotten : Moment);
    }
}

void Trial::end(bool sure)
{
    for (QTimer *timer : {&m_pace, &m_moment, &m_again, &m_check}) {
        timer->stop();
    }
    const bool shown = m_sent != 0;
    m_warmth = 0;
    m_sent = 0;
    if (!shown || !m_there) {
        return;
    }
    if (sure) {
        QDBusConnection::sessionBus().call(message(u"stopPreview"_s), QDBus::Block, 400);
    } else {
        QDBusConnection::sessionBus().send(message(u"stopPreview"_s));
    }
}

void Trial::onScreen(int warmth)
{
    m_onScreen = warmth;
}

void Trial::setThere(bool there)
{
    if (m_there == there) {
        return;
    }
    m_there = there;
    m_sent = 0;
    if (there && m_warmth) {
        send();
    }
}

void Trial::send()
{
    if (!m_there || !m_warmth) {
        return;
    }
    auto ask = message(u"preview"_s);
    ask << uint(m_warmth);
    QDBusConnection::sessionBus().send(ask);
    m_sent = m_warmth;
    m_pace.start();
    m_again.start();
    m_check.start();
}
