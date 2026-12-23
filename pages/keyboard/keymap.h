/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QList>
#include <QString>
#include <QStringList>

// What the keys write, from the same keymap that KWin makes
namespace NgKeymap
{
// one key's writing; "waits": it is an accent that waits for a letter
struct Sign {
    QString text;
    bool waits = false;

    bool operator==(const Sign &) const = default;
};
struct Key {
    int code = 0; // as the events of the keyboard say it
    Sign plain;
    Sign shift;
    Sign altGr;
    Sign altGrShift;
};

// four rows, from the digits down, of the keys that write with these options. Empty: there is no such layout
QList<QList<Key>> keysOf(const QString &layout, const QString &variant, const QStringList &options = {});

// it can be made into a keymap
bool exists(const QString &layout, const QString &variant);

// the letters from a to z, which passwords are mostly made of (all, or nearly: some Latin alphabets lack a few)
bool writesLatin(const QString &layout, const QString &variant);

// the name KWin gives to it (it is written in the layout itself, and may not be the list's)
QString nameOf(const QString &layout, const QString &variant);

// what one could no longer write with these options and could with the others: the signs that are only on the third or
// fourth level, if there is no key left to get there. The commonest first.
QStringList lost(const QString &layout, const QString &variant, const QStringList &before, const QStringList &after);
}
