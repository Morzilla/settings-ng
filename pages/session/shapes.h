/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QFile>
#include <QString>

// A file just as it is, for an undo to put back the very same one: what is in it, or where it leads if it is a link, who
// may read it, when it was written.
namespace NgSession
{
struct Shape {
    enum Kind {
        None,
        File,
        Link,
        Rights, // a file of which only who may do what with it is kept
        Other, // a folder, or one that cannot be read: not for us to touch
    };
    Kind kind = None;
    QByteArray bytes;
    QString target;
    QFile::Permissions permissions = QFile::ReadOwner | QFile::WriteOwner | QFile::ReadGroup | QFile::ReadOther;
    QDateTime modified;
    // (of "Rights": which file it is, as another may take its name)
    quint64 device = 0;
    quint64 inode = 0;

    // (when it was written says nothing about what it is)
    bool same(const Shape &other) const;
};

Shape shapeOf(const QString &path);
// only who may read, write and run it
Shape rightsOf(const QString &path);
// Written beside and renamed over: a link is replaced, not followed. False: nothing has changed
bool put(const QString &path, const Shape &shape);

// Where the changes to a file go: the file itself, or the one a link leads to if it is the user's to write. A link to the
// launcher of an app is not followed: "off" written there would take the app away from the menus.
QString writtenAt(const QString &path);
}
