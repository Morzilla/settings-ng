/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QList>
#include <QMap>
#include <QVariantList>
#include <QVariantMap>

// What UPower knows of the batteries, as the page tells it. Nothing is asked here: the devices' properties come in, with
// their "path" added, and what is to be shown goes out.
struct Batteries {
    // The computer's own, all together; empty: it has none. "percent", "state", "plugged" (known only with a state),
    // "seconds" (to empty or to full; only when it is known and says something), "health" and "cycles" (of an only battery)
    // The states: "charging", "full", "held" (kept at the charge limit), "idle" (plugged in, not charging), "draining"
    // (plugged in, and still going down), "discharging", "unknown"
    QVariantMap main;
    // each of them, when there are several: percent, state, health, cycles
    QVariantList each;
    // of the mouse, the headphones…: name, kind, percent (or, where only that is known, level: "low", "normal", "high",
    // "full"), charging
    QVariantList others;
    // "supported", "on" (of one at least), "partly" (not of all), "start" and "end" (per cent; 0: not known, or not the same
    // for all), "elsewhere" (a limit set another way, in per cent), "stop" (where charging stops now; 0: not before the full)
    QVariantMap limit;
    // the batteries the limit is for, by path, and whether it is on
    QMap<QString, bool> limited;

    // stop: the per cent at which PowerDevil says that charging stops (100, or -1 where it does not know)
    static Batteries read(const QList<QVariantMap> &devices, const QVariantMap &together, const QVariantMap &computer, int stop);
};
