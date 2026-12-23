/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QDBusObjectPath>
#include <QMap>
#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include <optional>

class QDBusMessage;

// The network in a few words, for the home: whether there is a Wi-Fi card and it is on, and what the computer is connected
// to. NetworkManager is asked for everything it knows in one question, and nothing is waited for: its own library, which the
// page "Wi-Fi & networks" is made with, stops the program until the answer comes, and this opens with it.
class NetLink : public QObject
{
    Q_OBJECT
    // false until NetworkManager has answered, or has not in time
    Q_PROPERTY(bool ready READ ready NOTIFY changed)
    // whether it is there: if not, nothing is known of the network
    Q_PROPERTY(bool running READ running NOTIFY changed)
    // a Wi-Fi card; on: as asked for here, then as it is; blocked: a switch or a key of the computer keeps it off
    Q_PROPERTY(bool card READ card NOTIFY changed)
    Q_PROPERTY(bool on READ on NOTIFY changed)
    Q_PROPERTY(bool changing READ changing NOTIFY changed)
    Q_PROPERTY(bool blocked READ blocked NOTIFY changed)
    // the last turn() was refused, or nothing came of it
    Q_PROPERTY(bool failed READ failed NOTIFY changed)
    // what it is connected to, or connecting to, the main one first: kind ("wifi", "cable", "phone", "mobile": with a SIM), name, connecting, and of
    // the Wi-Fi bars (0 to 4, as Nearby::bars) and point (its path), if the signal is known
    Q_PROPERTY(QVariantList links READ links NOTIFY changed)
    // the name of the hotspot this computer is making; empty: none
    Q_PROPERTY(QString hotspot READ hotspot NOTIFY changed)
    // "full", "none", "limited", "portal" (a page to sign in) or "unknown"
    Q_PROPERTY(QString internet READ internet NOTIFY changed)

public:
    // object, interface, property
    using Objects = QMap<QDBusObjectPath, QMap<QString, QVariantMap>>;
    struct Picture {
        bool card = false;
        bool on = false;
        bool blocked = false;
        QVariantList links;
        QString hotspot;
        QString internet = QStringLiteral("unknown");
        bool operator==(const Picture &) const = default;
    };

    explicit NetLink(QObject *parent = nullptr);

    bool ready() const;
    bool running() const;
    bool card() const;
    bool on() const;
    bool changing() const;
    bool blocked() const;
    bool failed() const;
    QVariantList links() const;
    QString hotspot() const;
    QString internet() const;

    Q_INVOKABLE void turn(bool on);
    Q_INVOKABLE void dismiss();

    static Picture pictureOf(const Objects &objects);

public Q_SLOTS:
    void refresh();

Q_SIGNALS:
    void changed();

private Q_SLOTS:
    void heard(const QDBusMessage &message);
    void later();

private:
    void settle();
    void send();

    QTimer m_later;
    QTimer m_unheard;
    bool m_asking = false;
    bool m_again = false;
    bool m_ready = false;
    bool m_running = false;
    bool m_failed = false;
    std::optional<bool> m_wanted;
    bool m_asked = false; // (the last one: it holds after m_wanted is over too)
    bool m_sending = false; // (NetworkManager has not answered yet: what is wanted meanwhile waits)
    Picture m_now;
};
