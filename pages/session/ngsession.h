/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include "entries.h"
#include "sessionrules.h"
#include "units.h"

#include <KQuickConfigModule>
#include <KService>

#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>

#include <optional>

class QDBusPendingCallWatcher;

// Settings NG's page for what starts by itself, what opens again at login and what is asked before leaving. It writes the
// files that systemd and Plasma read, at once, each change with its undo; it starts and closes nothing.
class NgSessionPage : public KQuickConfigModule
{
    Q_OBJECT
    // What starts by itself, the user's own first, as maps: "id", "own", "name", "line", "icon", "command", "script",
    // "on", "locked", "problem" and "detail" (see NgSession::Entry), "waits", "wait", "loss", "changed", "app" (it is an
    // installed one), "open" (it is running now), "failed" (at the last login)
    Q_PROPERTY(QVariantList entries READ entries NOTIFY changed)
    // "before", "after", "old": how many scripts run at other moments
    Q_PROPERTY(QVariantMap scripts READ scripts NOTIFY changed)
    // "mode", "ask", "never" (maps: "id", "name", "icon"), "modeLocked", "askLocked", "neverLocked"
    Q_PROPERTY(QVariantMap rules READ rules NOTIFY changed)
    // what would open again: "apps" (as above), "when"; "kept": the names of the apps that do not, whatever is chosen,
    // because they are in the list and turned off
    Q_PROPERTY(QVariantMap saved READ saved NOTIFY changed)
    // the last change that can be undone: "number", "what", "name", "place" (as for the errors), "count"; empty: none
    Q_PROPERTY(QVariantMap undoable READ undoable NOTIFY changed)
    // "place" ("add", "mode", "ask", "never", "undo", or "entry/" and the id) and "what" ("write")
    Q_PROPERTY(QVariantMap error READ error NOTIFY changed)

public:
    NgSessionPage(QObject *parent, const KPluginMetaData &data);

    QVariantList entries() const;
    QVariantMap scripts() const;
    QVariantMap rules() const;
    QVariantMap saved() const;
    QVariantMap undoable() const;
    QVariantMap error() const;

    Q_INVOKABLE void turn(const QString &id, bool on);
    Q_INVOKABLE void setWait(const QString &id, int seconds);
    Q_INVOKABLE void remove(const QString &id);
    Q_INVOKABLE void restore(const QString &id);
    // the script of an entry may run from now on
    Q_INVOKABLE void allow(const QString &id);

    // the installed apps: "id", "name", "line", "icon", "starts" (by itself already), "never", "terminal" (it needs one,
    // and at login nobody opens it)
    Q_INVOKABLE QVariantList find(const QString &text);
    // the id of its entry; empty: it could not be added
    Q_INVOKABLE QString addApp(const QString &app);
    // "problem" (see NgSession::Typed; "there": it is in the list already), "program", "name", "shell"
    Q_INVOKABLE QVariantMap check(const QString &command) const;
    Q_INVOKABLE QString addCommand(const QString &name, const QString &command);
    // the path of a file as one would type it
    Q_INVOKABLE QString typed(const QUrl &file) const;

    Q_INVOKABLE void setMode(const QString &mode);
    Q_INVOKABLE void setAsk(bool ask);
    Q_INVOKABLE void setNever(const QString &app, bool never);

    // "number": of the change one was shown; if it is not the last any more, nothing is done
    Q_INVOKABLE void undo(int number);
    Q_INVOKABLE void dismissError();
    Q_INVOKABLE void copy(const QString &text) const;
    Q_INVOKABLE void openPage(const QString &pluginId) const;
    // the page is in sight
    Q_INVOKABLE void watch(bool on);

public Q_SLOTS:
    void refresh();

Q_SIGNALS:
    void changed();

private:
    struct Change {
        QString what;
        QString name;
        QString place; // where it was made
        NgSession::Steps files;
        std::optional<NgSession::KeyStep> key;
        int number = 0;
    };

    void listen();
    void askUnits();
    void unitsTold(QDBusPendingCallWatcher *call);
    // what somebody else has changed since is not ours to take back
    void forget();
    void done(const Change &change);
    void failed(const QString &place);
    const NgSession::Entry *entry(const QString &id) const;
    QVariantMap appMap(const QString &launcher) const;
    const KService::List &apps();
    // an entry that starts this app already
    const NgSession::Entry *starting(const QString &app) const;

    QList<NgSession::Entry> m_entries;
    QList<NgSession::Unit> m_units;
    KService::List m_apps;
    QVariantList m_shownEntries;
    QVariantMap m_scripts;
    QVariantMap m_rules;
    QVariantMap m_saved;
    QVariantMap m_error;
    // the oldest first. (They outlive the page, which goes when one looks at another: a command taken off by mistake cannot
    // be put together again)
    static inline QList<Change> s_changes;
    static inline int s_number = 0;
    QTimer m_soon;
    QTimer m_openTimer;
};
