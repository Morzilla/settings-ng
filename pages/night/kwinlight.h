/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QDateTime>
#include <QObject>
#include <QTimer>
#include <QVariantMap>

// What KWin says of its night light, followed as it changes: for the page "Night light" and for the home. It says nothing
// until it is asked to (ask).
class KWinLight : public QObject
{
    Q_OBJECT
public:
    explicit KWinLight(QObject *parent = nullptr);

    // "asking", "here", "away" (KWin was there: it is starting again), "none" (nobody here can do it),
    // "unable" (KWin says that it cannot)
    QString state() const;
    // its properties, as KWin calls them; what is in them holds only while it is working
    QVariantMap values() const;
    bool working() const;

    struct Doing {
        // "off", "paused", "always", "day", "warming", "night", "cooling"; empty: not known
        QString what;
        // when that ends; not valid: it does not, or it is not known
        QDateTime until;
    };
    Doing doing(const QDateTime &now) const;
    // the same, from what KWin says
    static Doing doingOf(const QVariantMap &values, const QDateTime &now);

    void ask();

Q_SIGNALS:
    // the warmth on the screen, in kelvin: at every step while it changes
    void warmthSaid(int warmth);
    void thereChanged(bool there);
    void changed();

private Q_SLOTS:
    void propertiesChanged(const QString &interface, const QVariantMap &values, const QStringList &gone);

private:
    QString m_state = QStringLiteral("asking");
    QVariantMap m_light;
    QTimer m_patience;
    QTimer m_retry;
    int m_asking = 0;
    bool m_asked = false;
};
