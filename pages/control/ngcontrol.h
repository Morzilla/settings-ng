/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include "checks.h"

#include <KPluginMetaData>
#include <KQuickConfigModule>

#include <QDateTime>
#include <QElapsedTimer>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

// Settings NG, "Check-up": what can be read about the computer (checks.h) and the history of the settings that
// changed, kept by a service of its own (history/) that this page turns on and off.
class NgControl : public KQuickConfigModule
{
    Q_OBJECT
    // what the checks found: a map for each that could be read
    Q_PROPERTY(QVariantMap facts READ facts NOTIFY factsChanged)
    // those that one does not want to hear about (checks.h)
    Q_PROPERTY(QStringList ignored READ ignored NOTIFY ignoredChanged)
    // (not valid until the first answers have come)
    Q_PROPERTY(QDateTime checkedAt READ checkedAt NOTIFY checkedAtChanged)
    // the pages there are, by id: "name" and "icon"
    Q_PROPERTY(QVariantMap pages READ pages NOTIFY pagesChanged)
    Q_PROPERTY(bool canShowSpace READ canShowSpace CONSTANT)
    // the history: "off", "starting", "on", or "unavailable" (its service is not installed, or there is no systemd)
    Q_PROPERTY(QString history READ history NOTIFY historyChanged)
    // the service did not start
    Q_PROPERTY(bool historyFailed READ historyFailed NOTIFY historyChanged)
    // with the history off: something kept from before is still on the disk
    Q_PROPERTY(bool historyKept READ historyKept NOTIFY historyChanged)
    // the entries, newest first, and how many there are in all
    Q_PROPERTY(QVariantList entries READ entries NOTIFY entriesChanged)
    Q_PROPERTY(int entryCount READ entryCount NOTIFY entriesChanged)
    // "loading" until the service has given them, "ready", or "failed"
    Q_PROPERTY(QString entriesState READ entriesState NOTIFY entriesChanged)

public:
    NgControl(QObject *parent, const KPluginMetaData &data);

    QVariantMap facts() const;
    QStringList ignored() const;
    QDateTime checkedAt() const;
    QVariantMap pages() const;
    bool canShowSpace() const;
    QString history() const;
    bool historyFailed() const;
    bool historyKept() const;
    QVariantList entries() const;
    int entryCount() const;
    QString entriesState() const;

    Q_INVOKABLE void check();
    // "nightLight" or "lock"; false: it could not
    Q_INVOKABLE bool fix(const QString &what);
    // false: it could not be written
    Q_INVOKABLE bool setIgnored(const QString &fact, bool on);
    Q_INVOKABLE void openPage(const QString &pluginId);
    // the program that shows what takes the space
    Q_INVOKABLE void showSpace();

    Q_INVOKABLE void turnHistoryOn();
    // the service stops and does not start again; what it kept stays, unless it is to be forgotten
    Q_INVOKABLE void turnHistoryOff(bool forget);
    Q_INVOKABLE void forgetHistory();
    Q_INVOKABLE void showMore();
    // the answer comes with undone(); "unanswered" when the service gave none
    Q_INVOKABLE void undo(qlonglong id, bool force);

Q_SIGNALS:
    void pagesChanged();
    void factsChanged();
    void ignoredChanged();
    void checkedAtChanged();
    void historyChanged();
    void entriesChanged();
    // result: as NgHistory::History::undo; what: for "changed", the settings that are different now, in words
    void undone(qlonglong id, const QString &result, const QVariantList &what);

public Q_SLOTS:
    // asks the service for the entries again
    void loadEntries();

private:
    void namePages();
    QString unitFile() const;
    void setHistory(const QString &state, bool failed = false);
    void serviceAppeared();
    void giveUpHistory();

    QVariantMap m_facts;
    QStringList m_ignored = NgChecks::ignored();
    QDateTime m_checkedAt;
    bool m_checking = false;
    bool m_checkAgain = false;
    QList<KPluginMetaData> m_plugins;
    QVariantMap m_pages;
    QString m_history;
    bool m_historyFailed = false;
    QTimer m_starting;
    bool m_stopping = false;
    QElapsedTimer m_appeared;
    QVariantList m_entries;
    int m_entryCount = 0;
    QString m_entriesState = QStringLiteral("loading");
    int m_limit = 30;
};
