/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QList>
#include <QMap>
#include <QString>
#include <QStringList>

// KDE's settings of the keyboard: kxkbrc (the layouts and the keyboard's options, that KWin follows) and [Keyboard] in
// kcminputrc (what a key does while it is held down). As KWin reads them, which is not always what they seem to say.
namespace NgKeyRules
{
// (KWin and the keymaps go no further)
constexpr int Most = 4;

struct Unit {
    QString layout;
    QString variant;
    QString label; // the letters on the panel's button, if the user has chosen some

    bool operator==(const Unit &) const = default;
    QString id() const
    {
        return variant.isEmpty() ? layout : layout + u'(' + variant + u')';
    }
};

// the computer's own keyboard, that holds where the user has chosen nothing
struct System {
    QString layouts;
    QString variants;
    QString options;
};
// as it is told to the session when it starts
System systemFromEnvironment();

struct Settings {
    // empty: the user has chosen none, the system's hold. (KWin does not look at "Use": a list that is there is in use)
    QList<Unit> units;
    // the ones KWin goes by: the user's, or the system's if he has none
    QStringList options;
    QString switchMode; // "Global", "Window", "WinClass", "Desktop"

    QString held; // "repeat", "nothing" or "accent"
    int delay = 600; // milliseconds
    double rate = 25; // each second
    int numLock = 2; // 0: on, 1: off, 2: as it was

    // fixed by who manages the computer: "layouts", "options", "switchMode", "KeyRepeat", "RepeatDelay", "RepeatRate", "NumLock"
    QStringList locked;
};
Settings read(const System &system);

QList<Unit> unitsFrom(const QString &layouts, const QString &variants, const QString &labels = QString());

// one of those KWin goes by writes the letters from a to z
bool anyLatin(const QList<Unit> &units);
// there was one, and there would be none any more
bool losesLatin(const QList<Unit> &before, const QList<Unit> &after);

// --- the options, as "compose:ralt,caps:escape"

QStringList split(const QString &options);
// all those of a group ("grp": how to change layout; "compose"), joined
QString inGroup(const QStringList &options, const QString &group);
// the group says only this, and the others stay as they are, where they are; empty: nothing
QStringList withGroup(QStringList options, const QString &group, const QString &option);
// what Caps Lock does: "" (as usual), "escape", "ctrl", "none"; the options themselves if it is something else
QString capsLock(const QStringList &options);
QStringList withCapsLock(QStringList options, const QString &what);
// who else has taken Caps Lock: "compose", "grp" (to change layout), "other", or nobody
QString capsLockTakenBy(const QStringList &options);

// --- writing. false: it could not

bool writeUnits(const QList<Unit> &units);
bool writeOptions(const QStringList &options, const System &system);
bool writeSwitchMode(const QString &mode);
// "KeyRepeat", "RepeatDelay", "RepeatRate", "NumLock"
bool writeHeld(const QMap<QString, QString> &values);

// what the user's kxkbrc says of what this page changes, word for word, to put it back
using Words = QMap<QString, QString>;
Words words();
bool putBack(const Words &words);
}
