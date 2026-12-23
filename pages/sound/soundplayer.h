/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QObject>
#include <QStringList>

#include <cstdint>

struct ca_context;

// Plays one sound at a time, on a thread of its own: libcanberra waits for the sound server, which may never answer.
// Everything here is called through its thread's queue.
class SoundPlayer : public QObject
{
    Q_OBJECT
public:
    // on a thread that is its own and goes with it. To be rid of it: deleteLater(), and nobody waits
    static SoundPlayer *make();
    ~SoundPlayer() override;

    // the first of the sounds that the theme has. "ask": a number to know it by
    void play(const QString &theme, const QStringList &sounds, uint ask);
    void stop();

Q_SIGNALS:
    // the server has taken it, or it could not be played
    void begun(uint ask, bool well);
    // it has come to its end, or was cut short (well), or was not heard
    void ended(uint ask, bool well);

private:
    SoundPlayer() = default;

    ca_context *m_context = nullptr;
    uint32_t m_last = 0;
};
