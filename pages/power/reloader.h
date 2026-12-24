/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QDBusMessage>
#include <QDeadlineTimer>
#include <QObject>
#include <QStringList>
#include <QTimer>

#include <functional>
#include <optional>

// Makes PowerDevil act on what was written in powerdevilrc, without the rest of what it does then. When it is told to
// reload the profile in use, it also goes back to the mode, the brightness and the keyboard light that are set for it:
// who has changed them since did not ask for that, so they are put back.
// It outlives the page, or leaving at once would lose them: one for the program.
class Reloader : public QObject
{
    Q_OBJECT
public:
    static Reloader *self();

    // settings of "AC" or "Battery" have been written
    void written(const QString &profile);
    // sets the mode; "then" is told whether it was accepted, as long as "context" is there
    void chooseMode(const QString &mode, QObject *context, const std::function<void(bool)> &then);
    // the mode to show for the one just read: not the one of an instant, that is about to be put back
    QString modeToShow(const QString &read) const;
    // why what was written does not hold yet: "" (it does), "hold" (a program keeps a mode, which a reload would take
    // away from it), "lid" (it is closed, and a reload would do at once what is set for closing it) or
    // "unread" (nobody says whether the lid is closed: it is asked again)
    QString waiting() const;

Q_SIGNALS:
    // done, or put off. What went wrong: "" (nothing; also when PowerDevil is not there: it reads the settings when it
    // starts), "service" (it did not answer) or "back" (the mode or a brightness of before could not be put back)
    void told(const QString &error);
    // (inside)
    void idle();

private Q_SLOTS:
    void look();
    void profileLoaded();

private:
    explicit Reloader(QObject *parent);

    // something PowerDevil sets when it loads a profile, and how it was before
    struct Kept {
        QString before;
        QString set;
        QDBusMessage read;
        std::function<QString(const QDBusMessage &)> value;
        std::function<QDBusMessage(const QString &)> put;
        bool done = false;
        bool refused = false; // (the last time it was put back)
        bool unread = false; // (the last time it was asked for)
        bool pending() const
        {
            return !done && !before.isEmpty() && before != set;
        }
    };
    void begin();
    void waitFor(const QString &why, const QString &profile);
    void remember(const QString &profile);
    void rememberScreen(int percent);
    void rememberKeyboard(int percent);
    void reload();
    void watch();
    void end(const QString &error);
    void part(const QDBusMessage &message, const std::function<void(const QDBusMessage &)> &then);

    QTimer m_start;
    QTimer m_watch;
    QTimer m_askAgain;
    QStringList m_written;
    bool m_running = false;
    QString m_waiting;
    QString m_waitingProfile;

    std::optional<Kept> m_mode;
    int m_choosing = 0; // (modes asked for and not yet answered)
    QList<Kept> m_lights;
    // (questions under way)
    int m_parts = 0;
    std::function<void()> m_whole;
    QDeadlineTimer m_limit;
};
