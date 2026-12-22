/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QVariantMap>

#include <functional>

class QObject;

// What can really be read about the computer, without asking for a password and without changing anything. What cannot
// be read is not in the map, and the page does not show it. Used by the page and by the home, which says how many
// things there are to look at: each fact has its own "ok", so that the two always agree.
namespace NgChecks
{
// Asks everything at the same time, without waiting, and gives the facts all together: usually at once, after three
// seconds at most if a service does not answer. Not at all if the context goes first.
void read(QObject *context, const std::function<void(const QVariantMap &)> &done);

// the two that the page can put right by itself, in the user's own settings; false: locked, or not written
bool turnOnNightLight();
bool turnOnScreenLock();
}
