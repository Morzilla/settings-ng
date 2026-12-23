/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <KQuickConfigModule>

#include <QHash>
#include <QPointer>
#include <QProcess>
#include <QSet>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>

#include "associations.h"
#include "uses.h"

// Settings NG's page for the apps that open things: the usual ones by what one uses them for, and any kind of file by its
// name. What opens a file is asked to KDE's services (every list of the desktop and of the system counts there); what is
// chosen is written at once, in the user's own list, as KDE's page writes it.
class NgApps : public KQuickConfigModule
{
    Q_OBJECT
    // For each use: "id"; "app" (id, name, icon; not there if nothing opens it); "gone" (the name of the one chosen, if
    // it is not installed any more); "standsIn" ("app" opens it only because that one is gone); "others" (name, icon, labels,
    // able, fixed) for the types that open with another app, "able": the one in use could open them, "fixed": who manages
    // this computer wants it so; "orphans": labels of the types that nothing opens; "locked"; "undo": the app that "Undo"
    // brings back ("": none, or nothing known), "undoKinds": labels, if it comes back for these only; "canUndo"; "apps",
    // all that can do it: id, name, icon, chosen, made (it is made for this), opens and misses (labels), origin and file
    // (to tell two of the same name apart)
    Q_PROPERTY(QVariantList uses READ uses NOTIFY changed)
    // The kind of file that was asked for: "state" ("": none asked; "known", "unknown", "missing": no such file here),
    // "asked", "type", "name", "icon", "program" (it is not opened, it starts), and "app", "gone", "locked", "undo",
    // "canUndo", "apps" as above
    Q_PROPERTY(QVariantMap kind READ kind NOTIFY changed)
    // what went wrong: "place" (the id of a use, or "kind"), "what" ("write"; "overruled": written, but another list decides;
    // "partly": done, but not in a file that other programs read) and "file", the list or that file
    Q_PROPERTY(QVariantMap error READ error NOTIFY changed)
    // the name of the program to get apps from; empty: none is installed
    Q_PROPERTY(QString store READ store NOTIFY changed)

public:
    NgApps(QObject *parent, const KPluginMetaData &data);
    ~NgApps() override;

    QVariantList uses() const;
    QVariantMap kind() const;
    QVariantMap error() const;
    QString store() const;

    // place: the id of a use, or "kind"; everywhere: also for the types that were given to another app on purpose
    Q_INVOKABLE void choose(const QString &place, const QString &appId, bool everywhere = false);
    Q_INVOKABLE void undo(const QString &place);
    Q_INVOKABLE void dismissError();
    // "webp", ".webp", "photo.webp" or the path of a file; empty: nothing is asked any more
    Q_INVOKABLE void ask(const QString &text);
    Q_INVOKABLE void askFile(const QUrl &url);
    // the software centre, at the apps for that
    Q_INVOKABLE void openStore(const QString &place);
    Q_INVOKABLE void openPage(const QString &pluginId);

public Q_SLOTS:
    void refresh();

Q_SIGNALS:
    void changed();

private:
    struct Asked {
        QString text;
        QString type;
        bool missing = false;
    };
    struct Undo {
        QString place;
        Associations::Steps steps;
        QString appBefore;
        QString app;
        // what opened each type before: launchers, empty for none
        QHash<QString, QString> held;
    };
    // what a choice should come to, looked at when the services have been read again
    struct Expected {
        QString place;
        QString type;
        QString app;
    };

    void listen();
    // the services are read anew by a program of KDE's: here it would stop the page for a moment
    void rebuild();
    void built();
    // the program that reads them goes on without the page (closed with ours, it leaves the work to the next one that asks)
    void letGo();
    // the services are about to be read again: what they say now is old, and asking them would do that work here
    bool busy() const;
    // what opens a type, with what has just been chosen
    KService::Ptr holder(const QString &type) const;
    void check();
    void setAsked(const Asked &asked);
    QVariantMap readUse(const Uses::Use &use);
    QVariantMap readKind();
    QVariantMap appMap(const Uses::App &app) const;
    // the app that a launcher belongs to; one that is not listed is one of its own
    Uses::App appOf(const KService::Ptr &service) const;
    // the last change of a place of which something is still as it was made; -1: none
    qsizetype standing(const QString &place) const;
    // what a change can still take back
    Associations::Steps left(qsizetype at) const;
    // what somebody else has changed since is not ours to take back
    void forget();
    void partly(const QString &place, const QString &path);
    void putUndo(QVariantMap &map, const QString &place) const;
    QString undoPlace(const QString &place) const;
    QString nameOf(const QString &appId) const;

    QList<Uses::App> m_apps;
    QVariantList m_uses;
    QVariantMap m_kind;
    QVariantMap m_error;
    KService::Ptr m_store;
    Asked m_asked;
    QList<Undo> m_undo; // the oldest first
    // written, but the services do not know yet: the launcher of each type
    QHash<QString, QString> m_pending;
    QList<Expected> m_expected;
    // not made for a use, but in use for it when the page was opened: listed with those that are
    QHash<QString, QSet<QString>> m_welcome;

    QPointer<QProcess> m_builder;
    QTimer m_later;
    QTimer m_tooLong;
    bool m_again = false;
    QByteArray m_lists;
};
