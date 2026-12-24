/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include "soundthemes.h"

#include <KConfigWatcher>

#include <QObject>
#include <QTimer>
#include <QVariantList>

class SoundPlayer;

// The system's sounds, for the page: on or off, which ones, and a way to hear them
class SystemSounds : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool on READ on NOTIFY changed)
    Q_PROPERTY(bool onLocked READ onLocked NOTIFY changed)
    Q_PROPERTY(bool themeLocked READ themeLocked NOTIFY changed)
    // [{id, name}]
    Q_PROPERTY(QVariantList themes READ themes NOTIFY changed)
    // which of them; -1: one that is not installed
    Q_PROPERTY(int theme READ theme NOTIFY changed)
    // the last change could not be written
    Q_PROPERTY(bool failed READ failed NOTIFY changed)
    // "", "playing"; "silent": the sound that was asked for could not be played; "late": nobody has answered yet
    Q_PROPERTY(QString trial READ trial NOTIFY trialChanged)

public:
    explicit SystemSounds(QObject *parent);
    ~SystemSounds() override;

    bool on() const;
    bool onLocked() const;
    bool themeLocked() const;
    QVariantList themes() const;
    int theme() const;
    bool failed() const;
    QString trial() const;

    Q_INVOKABLE void turn(bool on);
    Q_INVOKABLE void choose(int theme);
    Q_INVOKABLE void tryIt();
    Q_INVOKABLE void refresh();

Q_SIGNALS:
    void changed();
    void trialChanged();

private:
    void setTrial(const QString &trial);
    void wrote(bool well);
    void begun(uint ask, bool well);
    void ended(uint ask, bool well);

    QList<NgSounds::Theme> m_themes;
    NgSounds::Rules m_rules;
    KConfigWatcher::Ptr m_watcher;
    SoundPlayer *m_player = nullptr;
    uint m_ask = 0;
    bool m_waiting = false; // for the player's answer
    bool m_again = false; // asked for once more meanwhile
    QTimer m_patience;
    QString m_trial;
    bool m_failed = false;
};
