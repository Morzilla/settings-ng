/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "systemsounds.h"
#include "soundplayer.h"

#include <algorithm>

using namespace Qt::StringLiterals;

SystemSounds::SystemSounds(QObject *parent)
    : QObject(parent)
    , m_watcher(KConfigWatcher::create(KSharedConfig::openConfig()))
{
    connect(m_watcher.data(), &KConfigWatcher::configChanged, this, [this](const KConfigGroup &group) {
        if (group.name() == "Sounds"_L1) {
            refresh();
        }
    });
    m_patience.setSingleShot(true);
    m_patience.setInterval(3000);
    connect(&m_patience, &QTimer::timeout, this, [this] {
        setTrial(u"late"_s);
    });
    refresh();
}

SystemSounds::~SystemSounds()
{
    if (m_player) {
        // (not waited for: it may be stuck)
        m_player->deleteLater();
    }
}

bool SystemSounds::on() const
{
    return m_rules.on;
}

bool SystemSounds::onLocked() const
{
    return m_rules.onLocked;
}

bool SystemSounds::themeLocked() const
{
    return m_rules.themeLocked;
}

QVariantList SystemSounds::themes() const
{
    QVariantList all;
    for (const NgSounds::Theme &theme : m_themes) {
        all.append(QVariantMap{{u"id"_s, theme.id}, {u"name"_s, theme.name}});
    }
    return all;
}

int SystemSounds::theme() const
{
    const auto found = std::ranges::find(m_themes, m_rules.theme, &NgSounds::Theme::id);
    return found != m_themes.end() ? int(found - m_themes.begin()) : -1;
}

bool SystemSounds::failed() const
{
    return m_failed;
}

QString SystemSounds::trial() const
{
    return m_trial;
}

void SystemSounds::refresh()
{
    m_rules = NgSounds::rules();
    m_themes = NgSounds::themes();
    Q_EMIT changed();
}

void SystemSounds::wrote(bool well)
{
    m_failed = !well;
    refresh();
}

void SystemSounds::turn(bool on)
{
    if (!on && m_player) {
        m_again = false;
        QMetaObject::invokeMethod(m_player, &SoundPlayer::stop, Qt::QueuedConnection);
    }
    wrote(NgSounds::setOn(on));
}

void SystemSounds::choose(int theme)
{
    if (theme >= 0 && theme < m_themes.size()) {
        wrote(NgSounds::setTheme(m_themes.at(theme).id));
        if (!m_failed) {
            tryIt();
        }
    }
}

void SystemSounds::setTrial(const QString &trial)
{
    if (m_trial != trial) {
        m_trial = trial;
        Q_EMIT trialChanged();
    }
}

void SystemSounds::begun(uint ask, bool well)
{
    m_waiting = false;
    m_patience.stop();
    if (m_again) {
        m_again = false;
        tryIt();
    } else if (ask == m_ask && !well) {
        setTrial(u"silent"_s);
    } else if (ask == m_ask && m_trial == "late"_L1) {
        setTrial(u"playing"_s);
    }
}

void SystemSounds::ended(uint ask, bool well)
{
    // (one that a newer one has cut short says nothing)
    if (ask == m_ask) {
        setTrial(well ? QString() : u"silent"_s);
    }
}

void SystemSounds::tryIt()
{
    if (!m_rules.on) {
        return;
    }
    if (m_waiting) {
        // (the last choice is the one to be heard, once there is an answer)
        m_again = true;
        return;
    }
    if (!m_player) {
        m_player = SoundPlayer::make();
        connect(m_player, &SoundPlayer::begun, this, &SystemSounds::begun, Qt::QueuedConnection);
        connect(m_player, &SoundPlayer::ended, this, &SystemSounds::ended, Qt::QueuedConnection);
    }
    // what it wants to be heard by, or the sound of a message: the one that is heard most
    const int which = theme();
    QStringList sounds{u"theme-demo"_s, u"message-new-instant"_s, u"message"_s, u"bell"_s};
    if (which >= 0 && !m_themes.at(which).example.isEmpty()) {
        sounds.prepend(m_themes.at(which).example);
    }
    m_waiting = true;
    m_patience.start();
    setTrial(u"playing"_s);
    QMetaObject::invokeMethod(m_player, [player = m_player, theme = m_rules.theme, sounds, ask = ++m_ask] {
        player->play(theme, sounds, ask);
    }, Qt::QueuedConnection);
}
