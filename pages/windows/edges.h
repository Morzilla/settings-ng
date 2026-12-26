/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include "rules.h"

#include <array>

// The corners and the edges of the screen, and what happens when the pointer is taken there. KWin keeps it in many places:
// five actions of its own in one key for each place, and a list of places for each effect or script that wants some.
namespace NgWindows
{
// (the numbers are KWin's: ElectricBorder)
enum Place {
    Top,
    TopRight,
    Right,
    BottomRight,
    Bottom,
    BottomLeft,
    Left,
    TopLeft,
    Places,
};

struct Action {
    // "none"; "desktop", "lock", "search", "activities", "launcher" (KWin's own); "overview", "grid", "all", "current",
    // "class", "switch", "switch2"; "effect/" or "script/" and its id
    QString id;
    // the effect or the script it is of; empty: KWin's own, always there
    QString owner;
    QString name; // of the last kind alone, in the user's language: the page has names for the others
    bool on = true; // its effect or script is turned on
    bool locked = false;
};
// all there are here, the turned off ones too
QList<Action> actions();

struct Corner {
    // what happens there; more than one is possible, and the first is what KWin tries first
    QStringList actions;
    // it is taken by an effect that is turned off: nothing happens until it is on again
    QStringList asleep;
    bool locked = false;
};
std::array<Corner, Places> corners(const QList<Action> &actions);

// the entries that make this action, and no other, happen there; those of what is turned off are left as they are.
// Empty: it is so already
QList<Entry> entriesFor(Place place, const QString &action, const QList<Action> &actions);
// the effects to be told of these entries (KWin reads the rest again by itself)
QStringList effectsIn(const Steps &steps);
}
