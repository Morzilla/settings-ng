/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QDBusMessage>
#include <QObject>
#include <QTimer>

// systemd's service for the clock (org.freedesktop.timedate1). It asks for the password by itself, and answers only after
// that: a question may take as long as one takes to type it.
class TimeService : public QObject
{
    Q_OBJECT

public:
    explicit TimeService(QObject *parent = nullptr);

    struct State {
        QByteArray zone;
        // the computer's inner clock goes by the local hour, as Windows wants it
        bool localRtc = false;
        // there is a program that sets the clock from the network, it is on, and it has done it
        bool canNtp = false;
        bool ntp = false;
        bool synchronized = false;
        bool operator==(const State &) const = default;
    };
    // "asking", "slow" (still no answer), "here", "none"
    QString reach() const;
    const State &state() const;

    // asked again and again only while somebody looks: that the clock has been set is not told by itself
    void watch(bool seen);
    void refresh();
    // the same, and "done" again after it
    void confirm();

    void setZone(const QByteArray &id);
    void setNtp(bool on);
    // by so much: the time it takes to type the password does not make it wrong
    void moveClock(qint64 milliseconds);

Q_SIGNALS:
    void changed();
    // "error": empty, all well; "refused" (no password, or not the right one: the service does not say which), "agent"
    // (nothing asked for it), "auto" (the network sets it), "gone" (no answer), "failed"
    void done(const QString &error);

private Q_SLOTS:
    void propertiesChanged(const QString &interface, const QVariantMap &values, const QStringList &others);

private:
    void take(const QVariantMap &values);
    void setReach(const QString &reach);
    void call(const QString &method, const QVariantList &arguments);

    State m_state;
    QString m_reach = QStringLiteral("asking");
    QTimer m_again;
    QTimer m_slow;
    bool m_asking = false;
    bool m_askAgain = false;
    bool m_carriedOut = false;
    bool m_seen = false;
};
