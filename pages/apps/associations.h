/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include "configfile.h"

#include <QByteArray>
#include <QList>
#include <QString>

// The files that say which app opens what, written line by line: mimeapps.list belongs to every desktop, people write in
// it by hand, and KConfig would drop their comments and put it in an order of its own.
namespace Associations
{
struct Wish {
    QString type;
    QString app;
};

// What a change did to one file, enough to take it back
struct Step {
    struct Key {
        QString group;
        QString key;
        NgHistory::Value before;
        NgHistory::Value after;
    };
    QString path;
    // where the path led then: a link that leads elsewhere since is not this file any more
    QString file;
    bool existed = false;
    QByteArray before;
    QByteArray after;
    // (also those that said it already: an older change must not take them back)
    QList<Key> keys;
    // all of its keys are here still: if nothing else has moved, the file goes back to the letter
    bool whole = true;
};
// the first file is the one the change is about; the others only have to agree with it
using Steps = QList<Step>;

// the user's own list
QString userList();
// the first app the user's list names for a type (any of its names); empty: none
QString chosen(const QString &type);
// those of the types whose app is fixed by who manages this computer
QStringList locked(const QStringList &types);
// the list that decides before the user's one (for this desktop only) and names the type; empty: none
QString overruledBy(const QString &type);

// Each type with its app, as KDE's KApplicationTrader::setPreferredService writes them. False: nothing was written.
bool prefer(const QList<Wish> &wishes, Steps &done);
// any other file of KDE's settings
struct Entry {
    QString group;
    QString key;
    NgHistory::Value value;
};
// (what is marked [$i] in the file is left as it is)
bool write(const QString &path, const QList<Entry> &entries, Steps &done);

// what no newer change wants as well: that is the newer one's
Steps own(Steps steps, const Steps &newer);
// Of the changes made here, the oldest first: the keys that somebody else has written since are not theirs any more, not
// even if they come to say the same again.
void forget(const QList<Steps *> &changes);
// something of the change is still as it was written
bool stands(const Steps &steps);
enum class Undone {
    All,
    Partly, // the first file is as it was, "steps" are those still to put back
    Nothing,
};
// Puts back what was there before; what others have changed since is left to them. types: those whose app came back.
Undone undo(Steps &steps, QStringList &types);

// the value of a key as KConfig writes a text
NgHistory::Value textValue(const QString &text);
}
