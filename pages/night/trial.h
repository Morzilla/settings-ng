/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QObject>
#include <QTimer>

// A warmth shown on the screen while it is being chosen (KWin's preview). It ends a moment after the last move, at once
// when the page goes, and if the page crashes KWin ends it by itself, 15 seconds after it was last asked for.
class Trial : public QObject
{
    Q_OBJECT
public:
    explicit Trial(QObject *parent = nullptr);
    // (what is on the screen is let go; what was being chosen is for who owns this to write)
    ~Trial() override;

    // 0: nothing is being tried
    int warmth() const;

    void show(int warmth);
    // a hand is on the slider: it lasts until it lets go
    void setHeld(bool held);
    // give the screen back. "sure": wait until KWin has it, for a program that is about to end
    void end(bool sure = false);

    // what KWin says is on the screen
    void onScreen(int warmth);
    // KWin came or went
    void setThere(bool there);

Q_SIGNALS:
    // the moment has passed: write it, then call end()
    void chosen();

private:
    void send();

    int m_warmth = 0;
    int m_sent = 0;
    int m_onScreen = 0;
    int m_corrections = 0;
    bool m_held = false;
    bool m_there = false;
    QTimer m_pace;
    QTimer m_moment;
    QTimer m_again;
    QTimer m_check;
};
