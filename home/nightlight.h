/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include "kwinlight.h"

#include <QObject>
#include <QTimer>

#include <optional>

// The night light, for the home's switch: on or off, and what it is really doing, as KWin says it.
class NightLight : public QObject
{
    Q_OBJECT
    // see KWinLight: "here" is the only one in which it can be used
    Q_PROPERTY(QString state READ state NOTIFY changed)
    // from the click on: "changing" until KWin says that it is so
    Q_PROPERTY(bool on READ on NOTIFY changed)
    Q_PROPERTY(bool changing READ changing NOTIFY changed)
    // see KWinLight::Doing; "until" as the user's clock writes it
    Q_PROPERTY(QString doing READ doing NOTIFY changed)
    Q_PROPERTY(QString until READ until NOTIFY changed)
    // the colours on the screen are warm now, for whatever reason
    Q_PROPERTY(bool warm READ warm NOTIFY changed)
    // fixed by who manages the computer
    Q_PROPERTY(bool locked READ locked NOTIFY changed)
    // "" or "write" (it could not be written) or "unheard" (written, but KWin does something else)
    Q_PROPERTY(QString error READ error NOTIFY changed)

public:
    explicit NightLight(QObject *parent = nullptr);

    QString state() const;
    bool on() const;
    bool changing() const;
    QString doing() const;
    QString until() const;
    bool warm() const;
    bool locked() const;
    QString error() const;

    Q_INVOKABLE void turn(bool on);
    Q_INVOKABLE void dismissError();

public Q_SLOTS:
    void refresh();

Q_SIGNALS:
    void changed();

private:
    void look();

    KWinLight m_kwin;
    std::optional<bool> m_wanted;
    std::optional<bool> m_seen; // (as KWin last said)
    bool m_locked = false;
    bool m_warm = false; // (as last told)
    QString m_error;
    QTimer m_minute;
    QTimer m_unheard;
};
