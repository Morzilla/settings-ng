/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include "configfile.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QTimer>

#include <functional>
#include <optional>

class QSocketNotifier;

// The history of the settings that change, with an undo of each: watches the configuration folder, compares the files
// of Policy::files() with how they were, and keeps what changed in a file only the user can read.
namespace NgHistory
{
struct Change {
    QString file;
    QString group;
    QString key;
    Value before;
    Value after;
    bool companion = false; // (Policy::Companion: put back with the others, not shown)
    bool tooLong = false; // the values were too long to keep: no undo
};

struct Entry {
    qint64 id = 0;
    qint64 time = 0; // milliseconds since 1970
    qint64 undoOf = 0; // the entry this one took back
    QList<Change> changes;
};

// an action that has a key now
struct Holder {
    QString key; // as in "Meta+G"
    QString action;
    QString program;
};

QJsonObject toJson(const Entry &entry);
Entry entryFromJson(const QJsonObject &object);

// the files of the history, in its folder
QString defaultFolder();
QString entriesFile(const QString &folder);
QString snapshotFile(const QString &folder);
// takes the history away (the page does it, when the service is off)
void removeHistory(const QString &folder);
// takes away the entries that are too old, while the service is off and does not do it
void forgetOldEntries(const QString &folder);

class History : public QObject
{
    Q_OBJECT
public:
    // what tells the running programs, called with what was just put back; false: a program refused it
    using Teller = std::function<bool(const QList<Change> &)>;
    // the same, and whether the keys that are of other actions now may be taken from them
    using Asker = std::function<bool(const QList<Change> &, bool take)>;
    // nothing: it could not be known
    using HoldersOf = std::function<std::optional<QList<Holder>>(const QList<Change> &)>;

    History(const QString &configFolder, const QString &folder, QObject *parent = nullptr);
    ~History() override;

    // before: the shortcuts, which a program holds and writes itself, are asked for (when it is false, nothing changed);
    // after: everything is written
    void setTellers(const Asker &before, const Teller &after);
    // who holds now the keys that these shortcuts would take; none: they are free
    void setHolders(const HoldersOf &holders);
    // the quiet time after the last write, and the longest wait when writes never stop (the tests make them short)
    void setQuietTime(int quiet, int longest);

    // reads what was kept, notes what changed meanwhile, and watches; false when it cannot
    bool start();

    // compares now, without waiting for the quiet time; true when something had changed
    bool compare();

    // newest first; each with "state": "now" (what it set is still there), "back" (what was there before it is there
    // again) or "changed" (something else has been set since)
    QJsonArray entries(int limit) const;
    int count() const;

    // {"result": "done" | "partly" | "nothing" | "changed" | "immutable" | "failed" | "unknown", ...}
    // "changed" writes nothing: it lists what is there now ("changed") and whose keys would be taken ("taken"), and
    // force puts it back all the same
    QJsonObject undo(qint64 id, bool force);

    void clear();

Q_SIGNALS:
    void changed();

private:
    void watch();
    void readEvents();
    void wake();
    Groups read(const QString &file, bool *ok) const;
    QString pathOf(const QString &file) const;
    Value current(const Change &change) const;
    void record(const QList<Change> &changes, qint64 time, qint64 undoOf);
    bool compareAs(qint64 undoOf, bool atStart);
    void loadEntries();
    void prune();
    bool writeEntries() const;
    void loadSnapshot();
    void saveSnapshot() const;

    QString m_configFolder;
    QString m_folder;
    Asker m_before;
    Teller m_after;
    HoldersOf m_holders;
    QTimer m_quiet;
    QTimer m_longest;
    QTimer m_daily;
    int m_inotify = -1;
    QSocketNotifier *m_notifier = nullptr;
    QHash<int, QStringList> m_watches; // a watched folder's names in it that matter
    QHash<QString, Groups> m_snapshot;
    QList<Entry> m_entries; // oldest first
};
}
