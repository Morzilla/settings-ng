/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include "history.h"

#include <QHash>
#include <QList>
#include <QMap>
#include <QString>
#include <QVariantMap>

#include <optional>

// How the look was before each change made on the page, to go back to it exactly. What is kept are the lines of KDE's
// files, the user's and the ones where a theme writes its own values (kdedefaults), as they were written: Breeze NG and
// its settings come back as they were too. Kept in a file of the user's, so that closing the program does not lose it.
class LookUndo
{
public:
    using Wallpapers = QHash<int, QVariantMap>; // of each screen, as Plasma tells it; a colour is a QColor

    struct Shot {
        QHash<QString, NgHistory::Groups> files; // only the ones that are there
        QString note; // the theme's own note of which one it is
        bool noted = false;
        bool operator==(const Shot &other) const = default;
    };
    struct Step {
        QString kind; // "theme", "mode", "accent"
        QString name;
        qint64 time = 0;
        QList<NgHistory::Change> changes;
        QStringList newFiles; // the files that were not there
        QVariantMap marks; // what tells that the look is still the one of this step
        QString note; // the theme's note as it was
        bool noted = false;
        Wallpapers wallpapers; // the ones to put back
        bool layout = false; // the panels were changed: that does not come back
        // it turned the automatic change on: Plasma changes the theme later by itself, so every line of the look is in
        // "changes", also the ones that were still the same
        bool whole = false;
        QStringList replaced; // the parts the user had chosen on their own, which this change replaced
    };
    // a change that has begun: kept from before it starts, so that who leaves the page at once can go back too
    struct Pending {
        QString kind;
        QString name;
        qint64 time = 0;
        Shot before;
        Wallpapers wallpapers;
        bool layout = false;
        QMap<QString, QString> own; // the parts chosen on their own: NgThemes::ownParts()
        QVariantMap expected; // of the marks (see marks()), the ones that tell it was made
    };

    LookUndo(const QString &configFolder, const QString &store);
    // on the user's own files
    static LookUndo ofUser();
    // reads what the home or another window has written meanwhile
    void reload();

    Shot shot() const;
    // "before" and the time are filled in here; record() or drop() ends it
    void begin(Pending pending);
    const std::optional<Pending> &pending() const;
    void drop();
    // Pending::expected for a theme; without one, for the automatic change
    static QVariantMap expectedOf(const QString &theme, const QString &scheme);
    // whether how things are now is what the change was to do
    static bool isDone(const Pending &pending, const Shot &now);
    // notes what is different now; false when nothing is
    bool record(const QString &kind, const QString &name, const Shot &before, const Shot &after, const Wallpapers &wallpapers, bool layout,
                const QStringList &replaced = {});

    const QList<Step> &steps() const; // oldest first
    // takes away the steps that no longer lead to how things are now: the look was changed elsewhere since
    void prune(const Shot &now);
    // Goes back before the last "count" steps. False: a file could not be written (looked at before writing
    // the first: nothing has changed then), and the steps stay to try again.
    // "changes" is what the running programs are to be told, "wallpapers" what Plasma is to be asked.
    bool undo(int count, QList<NgHistory::Change> *changes, Wallpapers *wallpapers);
    void forget();

private:
    QString pathOf(const QString &file) const;
    // the theme, the colours and where they come from
    static QVariantMap marks(const Shot &shot);
    void load();
    void save() const;

    QString m_folder;
    QString m_store;
    QList<Step> m_steps;
    std::optional<Pending> m_pending;
};
