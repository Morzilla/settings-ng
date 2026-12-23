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
    bool existed = false;
    QByteArray before;
    QByteArray after;
    QList<Key> keys;
};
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
bool write(const QString &path, const QList<Entry> &entries, Steps &done);

// something of the change is still as it was written
bool stands(const Steps &steps);
// Puts back what was there before; what others have changed since is left to them. False: it could not be written.
bool undo(const Steps &steps);

// the value of a key as KConfig writes a text
NgHistory::Value textValue(const QString &text);
}
