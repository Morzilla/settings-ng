/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include <memory>

// Which computer this is, for the home: what it is called, whether it is a laptop, how its battery is doing. Followed as it
// changes; nothing is waited for.
class Computer : public QObject
{
    Q_OBJECT
    // false until everybody has answered, or has not in time: until then none of the others is to be believed
    Q_PROPERTY(bool ready READ ready NOTIFY changed)
    // "laptop" or "desktop"
    Q_PROPERTY(QString kind READ kind NOTIFY changed)
    // the name somebody gave to this computer; empty: nobody did
    Q_PROPERTY(QString prettyName READ prettyName NOTIFY changed)
    // of who is using it, from the account's full name; empty: the account has none
    Q_PROPERTY(QString firstName READ firstName CONSTANT)
    // empty: there is none, or it is not known. See Batteries::main; and "stop": the per cent where charging stops, if it is
    // not the full
    Q_PROPERTY(QVariantMap battery READ battery NOTIFY changed)
    // the batteries of the mouse, the headphones…, see Batteries::others
    Q_PROPERTY(QVariantList accessories READ accessories NOTIFY changed)

public:
    explicit Computer(QObject *parent = nullptr);

    bool ready() const;
    QString kind() const;
    QString prettyName() const;
    QString firstName() const;
    QVariantMap battery() const;
    QVariantList accessories() const;

    // chassis: as hostnamed says it
    static QString kindOf(const QString &chassis, bool lid, bool battery);
    static QString firstOf(const QString &fullName);

public Q_SLOTS:
    void refresh();

Q_SIGNALS:
    void changed();

private Q_SLOTS:
    void later();

private:
    struct Round;
    void finish(const Round &round);

    QTimer m_later;
    std::weak_ptr<Round> m_round;
    bool m_again = false;
    bool m_ready = false;
    QString m_chassis;
    QString m_prettyName;
    bool m_lid = false;
    QVariantMap m_battery;
    QVariantList m_accessories;
};
