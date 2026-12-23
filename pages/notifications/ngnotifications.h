/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <KQuickConfigModule>
#include <KSharedConfig>

#include <QDateTime>
#include <QPointer>
#include <QSet>
#include <QTimer>
#include <QWindow>
#include <QVariantList>
#include <QVariantMap>

#include "senders.h"

class QQuickItem;

// Settings NG's page for the notifications: the silence, who may show up, where and for how long. Opening it only reads.
// What is chosen is written at once to Plasma's own settings, one key at a time, and the panel follows by itself.
class NgNotifications : public KQuickConfigModule
{
    Q_OBJECT
    // see NotifySettings::general
    Q_PROPERTY(QVariantMap settings READ settings NOTIFY settingsChanged)
    // "how": "none", "until", "forGood", "other" (silent, but not because of a time), "asking" (who shows them has not said yet);
    // with "until": "at" (a date) and "days" (from today); with "other": "why" ("mirrored", "here": this window is in full
    // screen, "": not known); "chosen" ("evening", "morning", "ever": the one that holds), "evening" and "morning": when the
    // choices would end, "evening" missing if it is evening; "today": that morning is today's
    Q_PROPERTY(QVariantMap silence READ silence NOTIFY silenceChanged)
    // who shows them: "plasma", "other" (with "serverName"), "none"
    Q_PROPERTY(QString server READ server NOTIFY serverChanged)
    Q_PROPERTY(QString serverName READ serverName NOTIFY serverChanged)
    // { id, name, icon, events, system, other, first }, in the order to show them; "first": it has sent one, or the user has
    // chosen something about it
    Q_PROPERTY(QVariantList senders READ senders NOTIFY sendersChanged)
    // for each id, see NotifySettings::behaviour; "mine": whether it comes through the silence was chosen by the user
    Q_PROPERTY(QVariantMap behaviours READ behaviours NOTIFY behavioursChanged)
    // see NotifySettings::panel
    Q_PROPERTY(QVariantMap panel READ panel NOTIFY panelChanged)
    // the keys that turn the silence on and off; "" if there are none
    Q_PROPERTY(QString keys READ keys NOTIFY keysChanged)
    // "" or "write" (not saved), "end" (the silence did not end), "trial" (the one to try did not go)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    // beside what to tell it: "top" (the silence), "where" (place and time), or the id of a sender
    Q_PROPERTY(QString errorAt READ errorAt NOTIFY errorChanged)

public:
    NgNotifications(QObject *parent, const KPluginMetaData &data);
    ~NgNotifications() override;

    QVariantMap settings() const;
    QVariantMap silence() const;
    QString server() const;
    QString serverName() const;
    QVariantList senders() const;
    QVariantMap behaviours() const;
    QVariantMap panel() const;
    QString keys() const;
    QString error() const;
    QString errorAt() const;

    // how long: "hour" (one more, if there is a time already), "evening", "morning", "ever"
    Q_INVOKABLE void beSilent(const QString &howLong);
    Q_INVOKABLE void endSilence();
    // what: see NotifySettings::entry and entryOf
    Q_INVOKABLE void set(const QString &what, const QVariant &value);
    Q_INVOKABLE void setOf(const QString &sender, const QString &what, bool value);
    // a notification to see where it goes and how long it stays
    Q_INVOKABLE void showOne(const QString &app, const QString &title, const QString &text);
    Q_INVOKABLE void dismissError();
    // KDE's page, on one sender if it is given
    Q_INVOKABLE void openAdvanced(const QString &sender = {});

    // all of it, in a new order
    Q_INVOKABLE void refresh();
    // what is seen: from it, the window it is in
    Q_INVOKABLE void setPage(QQuickItem *page);

Q_SIGNALS:
    void settingsChanged();
    void silenceChanged();
    void serverChanged();
    void sendersChanged();
    void behavioursChanged();
    void panelChanged();
    void keysChanged();
    void errorChanged();

private Q_SLOTS:
    void readFile();
    void askKeys();
    void serverSaid(const QString &interface, const QVariantMap &values, const QStringList &gone);
    void closed(uint id);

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
    void askServer();
    void askInhibited(const std::function<void(Answer)> &then);
    void readSenders(bool anew);
    void readPanel();
    void look();
    void settle(int time);
    void take(Answer answer);
    bool fullScreen();
    bool timed() const;
    void fail(const QString &error, const QString &at);
    void succeed(const QString &what);
    bool write(const QString &what, const QVariant &value);
    QDateTime lengthOf(const QString &howLong) const;
    void checkEnd();

    KSharedConfig::Ptr m_config;
    QVariantMap m_settings;
    QVariantMap m_silence;
    QVariantList m_senders;
    QVariantMap m_behaviours;
    QVariantMap m_panel;
    QString m_server = QStringLiteral("plasma"); // (until it is known: no warning that goes away at once)
    QString m_serverName;
    QString m_keys;
    QString m_error;
    QString m_errorAt;
    // the apps that have sent some
    QSet<QString> m_seen;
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
    uint m_shown = 0;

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
