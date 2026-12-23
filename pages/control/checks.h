/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QStringList>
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
// heard, if there is a context: later, whether who locks the screen has read it
bool turnOnScreenLock(QObject *context = nullptr, const std::function<void(bool)> &heard = {});

// The facts that one does not want to hear about any more, kept in the program's own settings: the home does not show them, and
// neither of the two counts them.
QStringList ignored();
// the same, without those that are as they should be by now: should it happen again, it is told again. Not so for what is
// switched on and off all the time (Bluetooth, the night light), which stays ignored. If that cannot be written it holds all the
// same until the program is closed, and is tried again.
QStringList stillIgnored(const QVariantMap &facts);
// false: locked, or not written
bool setIgnored(const QString &fact, bool on);
}
