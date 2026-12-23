/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <KQuickConfigModule>

#include <QSet>
#include <QVariantList>
#include <QVariantMap>

#include "senders.h"
#include "silence.h"

class QQuickItem;

// Settings NG's page for the notifications: the silence, who may show up, where and for how long. Opening it only reads.
// What is chosen is written at once to Plasma's own settings, one key at a time, and the panel follows by itself.
class NgNotifications : public KQuickConfigModule
{
    Q_OBJECT
    // see NotifySettings::general
    Q_PROPERTY(QVariantMap settings READ settings NOTIFY settingsChanged)
    // see Silence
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
    void askKeys();
    void closed(uint id);

private:
    void readSenders(bool anew);
    void readPanel();

    // (the file of the settings, and what went wrong, are its own)
    Silence m_silence;
    QVariantList m_senders;
    QVariantMap m_behaviours;
    QVariantMap m_panel;
    QString m_keys;
    // the apps that have sent some
    QSet<QString> m_seen;
    uint m_shown = 0;
};
