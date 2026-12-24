/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "soundplayer.h"

#include <QCoreApplication>
#include <QThread>

#include <canberra.h>

using namespace Qt::StringLiterals;

SoundPlayer *SoundPlayer::make()
{
    auto *thread = new QThread;
    thread->setObjectName(u"system sounds"_s);
    auto *player = new SoundPlayer;
    player->moveToThread(thread);
    // (at once from its own thread: the program's may be over by then)
    connect(player, &QObject::destroyed, thread, &QThread::quit, Qt::DirectConnection);
    connect(thread, &QThread::finished, thread, &QObject::deleteLater);
    thread->start();
    return player;
}

SoundPlayer::~SoundPlayer()
{
    if (m_context) {
        ca_context_destroy(m_context);
    }
}

void SoundPlayer::stop()
{
    if (m_context && m_last > 0) {
        ca_context_cancel(m_context, m_last);
    }
}

void SoundPlayer::play(const QString &theme, const QStringList &sounds, uint ask)
{
    if (!m_context) {
        if (ca_context_create(&m_context) != CA_SUCCESS) {
            m_context = nullptr;
            Q_EMIT begun(ask, false);
            return;
        }
        ca_context_change_props(m_context, CA_PROP_APPLICATION_NAME, qUtf8Printable(QCoreApplication::applicationName()), nullptr);
    }
    stop();
    const auto done = [](ca_context *, uint32_t number, int error, void *player) {
        // (it comes from a thread of the library's own)
        Q_EMIT static_cast<SoundPlayer *>(player)->ended(number, error == CA_SUCCESS || error == CA_ERROR_CANCELED || error == CA_ERROR_DESTROYED);
    };
    m_last = ask;
    int result = CA_ERROR_NOTFOUND;
    for (const QString &sound : sounds) {
        ca_proplist *what = nullptr;
        ca_proplist_create(&what);
        ca_proplist_sets(what, CA_PROP_CANBERRA_XDG_THEME_NAME, theme.toUtf8().constData());
        ca_proplist_sets(what, CA_PROP_CANBERRA_CACHE_CONTROL, "volatile");
        ca_proplist_sets(what, CA_PROP_EVENT_ID, sound.toUtf8().constData());
        // (as loud as the notifications: what it is like, not only which)
        ca_proplist_sets(what, CA_PROP_MEDIA_ROLE, "event");
        result = ca_context_play_full(m_context, ask, what, done, this);
        ca_proplist_destroy(what);
        if (result != CA_ERROR_NOTFOUND) {
            break;
        }
    }
    Q_EMIT begun(ask, result == CA_SUCCESS);
}
