/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include "rules.h"

#include <optional>

// The effects of KWin's the page turns on and off: "wobbly", "dim", "blur". For the blur there may be more than one that does
// it, KDE's and others made from it: they are one switch, and never two at work at the same time.
namespace NgWindows
{
extern const QStringList EffectSwitches;
// the ones that do it, KDE's own the last
QStringList effectsBehind(const QString &what);

// what KWin says of its effects
struct Running {
    QStringList known;
    QStringList loaded;
    QStringList unsupported; // (there, but this computer or this KWin cannot run them)
};

struct Effect {
    QString id;
    bool here = false;
    bool works = false;
    bool loaded = false;
    bool enabled = false; // for the next time KWin starts
    bool written = false; // ...because somebody said so, not by the effect's own default
    bool standard = false; // that default
    bool locked = false;
};
// "running": nothing while KWin does not answer; what is written tells how they are
QList<Effect> effectsFor(const QString &what, const std::optional<Running> &running);

bool isOn(const QList<Effect> &effects);
// why the switch cannot be moved: "locked" (by an administrator), "computer" (there is none it can show); empty: it can
QString hindrance(const QList<Effect> &effects);

struct Turn {
    QStringList off;
    QString on;
    QList<Entry> entries;
    // the keys an undo leaves alone: there were two at work, and only the first comes back
    QStringList kept;
};
// To be done in this order: first off, then on, or there would be two for a moment. Nothing in it: it cannot be done
Turn turnTo(const QString &what, bool on, const QList<Effect> &effects);

// What is left to do of "wish" when KWin answers again: it may have done it meanwhile, or somebody may have chosen otherwise
Turn leftOf(const Turn &wish, const QList<Effect> &effects);

// the one that was turned off here last, and where that is remembered; empty: none
QString lastOf(const QString &what);
QString memoryFile();
}
