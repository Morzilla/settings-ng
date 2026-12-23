/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "nightlight.h"
#include "nightrules.h"

#include <QLocale>

using namespace Qt::StringLiterals;

namespace
{
constexpr int Neutral = 6500; // (kelvin: KWin leaves the colours as they are)
}

NightLight::NightLight(QObject *parent)
    : QObject(parent)
{
    connect(&m_kwin, &KWinLight::changed, this, &NightLight::look);
    // (at each step while the colours change: told only when they are warm no more, or are again)
    connect(&m_kwin, &KWinLight::warmthSaid, this, [this] {
        if (warm() != m_warm) {
            look();
        }
    });
    // (what it is doing goes by the clock too)
    m_minute.setInterval(20000);
    connect(&m_minute, &QTimer::timeout, this, &NightLight::changed);
    m_minute.start();
    m_unheard.setSingleShot(true);
    m_unheard.setInterval(3000);
    connect(&m_unheard, &QTimer::timeout, this, [this] {
        if (m_wanted) {
            m_wanted.reset();
            m_error = u"unheard"_s;
            Q_EMIT changed();
        }
    });
    refresh();
}

void NightLight::refresh()
{
    m_locked = NgNightRules::read().locked.contains(u"Active"_s);
    m_kwin.ask();
}

void NightLight::look()
{
    const bool enabled = m_kwin.values().value(u"enabled"_s).toBool();
    if (m_kwin.working()) {
        if (m_wanted == enabled) {
            m_wanted.reset();
            m_unheard.stop();
        }
        // (what went wrong is over once it is as it was asked for, or once it is changed elsewhere)
        if (m_seen.has_value() && m_seen != enabled) {
            m_error.clear();
        }
        m_seen = enabled;
    }
    m_warm = warm();
    Q_EMIT changed();
}

void NightLight::turn(bool on)
{
    m_error.clear();
    // (as the page "Night light" writes it)
    if (NgNightRules::write(u"kwinrc"_s, {{u"NightColor"_s, u"Active"_s, on ? u"true"_s : u"false"_s, !on}})) {
        m_wanted = on;
        m_unheard.start();
    } else {
        m_wanted.reset();
        m_unheard.stop();
        m_error = u"write"_s;
    }
    look();
}

void NightLight::dismissError()
{
    if (!m_error.isEmpty()) {
        m_error.clear();
        Q_EMIT changed();
    }
}

QString NightLight::state() const
{
    return m_kwin.state();
}

bool NightLight::on() const
{
    return m_wanted.value_or(m_kwin.values().value(u"enabled"_s).toBool());
}

bool NightLight::changing() const
{
    return m_wanted.has_value();
}

QString NightLight::doing() const
{
    return m_kwin.doing(QDateTime::currentDateTime()).what;
}

QString NightLight::until() const
{
    const QDateTime until = m_kwin.doing(QDateTime::currentDateTime()).until;
    return until.isValid() ? QLocale().toString(until.toLocalTime().time(), QLocale::ShortFormat) : QString();
}

bool NightLight::warm() const
{
    const int kelvin = m_kwin.working() ? m_kwin.values().value(u"currentTemperature"_s).toInt() : 0;
    return kelvin > 0 && kelvin < Neutral;
}

bool NightLight::locked() const
{
    return m_locked;
}

QString NightLight::error() const
{
    return m_error;
}

#include "moc_nightlight.cpp"
