/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <NetworkManagerQt/ActiveConnection>
#include <NetworkManagerQt/Device>

#include <QDeadlineTimer>
#include <QHash>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantMap>

// The old password of a known network whose new one has not proved right yet, when the page that was trying it is left or
// the program closed. The attempt goes on without the page: it is followed to its end, and unless the new password proves
// right the old one is written back. One for the program, which waits for it (a little) before it ends.
class Unproven : public QObject
{
    Q_OBJECT
public:
    struct Password {
        QString uuid{}; // (of the saved connection)
        QVariantMap previous{};
        QStringList tries{}; // (the passwords that have been written in its place)
        bool tried = false; // (NetworkManager has been asked to connect with the new one)
        QString active{}; // (the attempt, if it is known already)
    };
    static Unproven *self();

    void keep(const Password &password);
    // the page tries that network again, and looks after it itself: what was kept, empty if nothing was
    Password take(const QString &uuid);
    // the program is about to end
    void finish();

    enum class Verdict { Waiting, Right, Over };
    // of an attempt, from how it is and how its card is
    static Verdict verdict(NetworkManager::ActiveConnection::State attempt, NetworkManager::Device::State card, NetworkManager::Device::StateChangeReason reason);

Q_SIGNALS:
    // the program is about to end: who has something to keep says so now
    void ending();
    // (inside)
    void idle();

private:
    explicit Unproven(QObject *parent);

    struct Kept {
        quint64 id = 0;
        Password password;
        bool over = false; // (the old one is to be written back)
        bool writing = false;
        int tries = 5;
        QDeadlineTimer start; // (for the attempt to appear)
        QDeadlineTimer limit;
    };
    void look();
    Verdict follow(Kept &kept) const;
    void putBack(const QString &uuid, const QString &path);
    void write(const QString &uuid, quint64 id, const QString &path);
    // the answer to a question about the one with this number, if it is still kept
    Kept *still(const QString &uuid, quint64 id);
    void written(const QString &uuid, quint64 id, bool done);

    QHash<QString, Kept> m_kept; // (by uuid)
    quint64 m_count = 0;
    bool m_finishing = false;
    QTimer m_look;
};
