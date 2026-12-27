/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include "state.h"

// The way back from a trial: what it has changed, and how all was before it.
//
// KWin remembers where the screens are for each set of them (and for the closed lid): if one is unplugged during the trial, the
// set they were in keeps what was being tried, and comes back with it. So the places are put back again when all of that set,
// and no other, is there.
namespace NgScreens
{
// how the guard ends (guard.cpp), for the page
enum End {
    Back = 0,
    Failed = 1,
    Unusable = 2, // it was not told what it needs
    Kept = 3, // it was told to keep, in time
    Partly = 4, // all is back but a resolution that its screen has no more
};

class WayBack
{
public:
    WayBack() = default;
    // all: as it was before; was: of that, what the trial changes; closed: the lid already was
    WayBack(const State &all, const State &was, bool closed);

    // the trial has gone on: more has changed
    void add(const State &was);
    bool isValid() const;

    // Puts on it what there is to put back now. "closed": the lid is, and the laptop's own screen is off for that. False:
    // there is nothing for these screens
    bool put(const KScreen::ConfigPtr &config, bool closed) const;
    // whether the screens that are there still have the resolution they are to go back to
    bool isOffered(const KScreen::ConfigPtr &config, bool closed) const;
    // these screens are as they were, as far as they can: forgets what is of them alone. True: nothing is left to wait for
    bool done(const KScreen::ConfigPtr &config, bool closed);
    // one of them could not have its resolution back
    bool lacks() const;
    // what is still to be put back
    const State &was() const;

    // (with how far it has come: who goes on from here does not do again what is done, for it may have been changed since)
    QByteArray toJson() const;
    static WayBack fromJson(const QByteArray &json);

private:
    // of what is to be put back, that of the screens that are not there
    QStringList away(const KScreen::ConfigPtr &config, bool closed) const;
    // just the screens of before
    bool isWhole(const KScreen::ConfigPtr &config, bool closed) const;
    State due(const KScreen::ConfigPtr &config, bool closed) const;

    State m_all;
    State m_was;
    bool m_closed = false;
    // the first time is over: from now on the places wait for all the screens
    bool m_waits = false;
    bool m_lacks = false;
};
}
