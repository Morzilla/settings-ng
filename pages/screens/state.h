/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <KScreen/Types>

#include <QMap>
#include <QStringList>
#include <QVariantMap>

// How the screens are set, in plain values that another program can have too (a mode by its size and its rhythm: its number
// is another in each program)
namespace NgScreens
{
// the settings of each screen, by the name of its plug
using State = QMap<QString, QVariantMap>;

// what may leave one without a picture: it is tried first
bool isRisky(const QString &setting);
// what a try puts back when it is not kept (not the brightness one has set meanwhile)
bool isTried(const QString &setting);
// what KWin remembers for each set of screens (and for the closed lid), not for the screen: whether it is on, where it is
bool isPlace(const QString &setting);

State stateOf(const KScreen::ConfigPtr &config);
// what in the first is not so in the second
State difference(const State &before, const State &after, bool triedOnly = false);
bool isRisky(const State &difference);
// something in it may leave holes between the screens, or put one over another
bool moves(const State &some);
// adds what the other says; "over": its word is the last
void merge(State &state, const State &more, bool over);
// whether all of this is so now
bool holds(const State &some, const State &now);

// The screens that are there take what is said of them, the others stay out of it; one at least is left on. False: a screen
// has not that resolution any more
bool put(const KScreen::ConfigPtr &config, const State &state, bool triedOnly = false);
// the same, and no more than what is said
bool assign(const KScreen::ConfigPtr &config, const State &state, bool triedOnly = false);
// the same, but it only says whether each screen that is there still has what is said of it
bool offers(const KScreen::ConfigPtr &config, const State &state);
// of one state, what another says something of
State pick(const State &some, const State &from);
// the names of the screens of a state that are not plugged in (another screen on the same plug is not it)
QStringList missing(const KScreen::ConfigPtr &config, const State &state);

// A screen that was off may have no resolution yet, and is refused without one. False: it has none at all
bool turnOn(const KScreen::OutputPtr &output);
// what follows from where the screens are: no holes, the desktop begins at 0,0, a copy is where its original is
void settle(const KScreen::ConfigPtr &config, const KScreen::OutputPtr &still, bool tidy);

QByteArray toJson(const State &state);
State fromJson(const QByteArray &json);
}
