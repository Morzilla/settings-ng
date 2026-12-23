/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <KSharedConfig>

#include <QDateTime>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QVariantMap>
#include <QWindow>

#include <functional>

class QQuickItem;

// "Do not disturb", for the page "Notifications" and for the home: what Plasma's settings and who shows the notifications
// say of it, starting a silence and ending it. It reads nothing until it is asked to (refresh).
class Silence : public QObject
{
    Q_OBJECT
    // "how": "none", "until", "forGood", "other" (silent, but not because of a time), "asking" (who shows them has not said yet);
    // with "until": "at" (a date) and "days" (from today); with "other": "why" ("mirrored", "here": this window is in full
    // screen, "": not known); "chosen" ("evening", "morning", "ever": the one that holds), "evening" and "morning": when the
    // choices would end, "evening" missing if it is evening; "today": that morning is today's
    Q_PROPERTY(QVariantMap now READ silence NOTIFY changed)
    // who shows them: "plasma", "other" (with "serverName"), "none"
    Q_PROPERTY(QString server READ server NOTIFY serverChanged)
    Q_PROPERTY(QString serverName READ serverName NOTIFY serverChanged)
    // "" or "write" (not saved), "end" (the silence did not end); who uses this may add its own
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(QString errorAt READ errorAt NOTIFY errorChanged)

public:
    explicit Silence(QObject *parent = nullptr);
    ~Silence() override;

    // who has the keys, and the panel's own action
    static const QString Shortcuts;
    static const QString Toggle;

    KSharedConfig::Ptr config() const;
    // see NotifySettings::general
    QVariantMap settings() const;
    QVariantMap silence() const;
    QString server() const;
    QString serverName() const;
    QString error() const;
    QString errorAt() const;

    // how long: "hour" (one more, if there is a time already), "evening", "morning", "ever"
    Q_INVOKABLE void beSilent(const QString &howLong);
    Q_INVOKABLE void endSilence();
    Q_INVOKABLE void dismissError();
    // the file and who shows them, again
    Q_INVOKABLE void refresh();
    // what is seen: from it, the window it is in
    Q_INVOKABLE void setPage(QQuickItem *page);

    // what: see NotifySettings::entry
    bool write(const QString &what, const QVariant &value);
    void askServer();
    void fail(const QString &error, const QString &at);
    void succeed(const QString &what);

public Q_SLOTS:
    void readFile();

Q_SIGNALS:
    void settingsChanged();
    void changed();
    void serverChanged();
    void errorChanged();
    // the file was read again, whether something was new in it or not
    void fileRead();
    // somebody else shows them now, or nobody
    void serverReplaced();

private Q_SLOTS:
    void serverSaid(const QString &interface, const QVariantMap &values, const QStringList &gone);

private:
    // of who shows them: NoAnswer is not a no
    enum Answer {
        Yes,
        No,
        NoAnswer,
    };
    enum Ending {
        NotEnding,
        Asking, // (is there silence?)
        Asked, // (the panel was told to end it)
    };
    void listen();
    void askInhibited(const std::function<void(Answer)> &then);
    void look();
    void settle(int time);
    void take(Answer answer);
    bool fullScreen();
    bool timed() const;
    QDateTime lengthOf(const QString &howLong) const;
    void checkEnd();

    KSharedConfig::Ptr m_config;
    QVariantMap m_settings;
    QVariantMap m_silence;
    QString m_server = QStringLiteral("plasma"); // (until it is known: no warning that goes away at once)
    QString m_serverName;
    QString m_error;
    QString m_errorAt;
    // whether who shows them says that they are silent, whoever asked for it; NoAnswer: not known
    Answer m_said = NoAnswer;
    // ...which it says a little after the time has ended or has been taken away: until then a yes is not believed
    QTimer m_settling;
    // (it was too busy to answer: asked again, with more patience)
    QTimer m_again;
    bool m_slow = false;
    QPointer<QQuickItem> m_page;
    QPointer<QWindow> m_window; // (followed: whole screen or not)
    QTimer m_soon;
    QTimer m_end;

    // the silence that is being ended: one at a time, and what is chosen meanwhile waits for it or takes its place
    Ending m_ending = NotEnding;
    int m_turn = 0;
    QTimer m_check;
    QDateTime m_ended; // the time there was
    QDateTime m_told; // when the panel was told
    bool m_telling = false; // (the panel's keys have not been passed on yet)
    bool m_byHand = false; // (it was taken out of the file from here, or it must not be any more)
    QString m_next;
};
