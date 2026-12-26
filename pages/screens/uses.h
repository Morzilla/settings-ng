/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <KScreen/Types>

#include <QString>

// How two or more screens are used together
namespace NgScreens
{
// "beside": a desktop as large as all of them; "same": the main one's picture on all; "only/" and a name: that one, the
// others off. False: it cannot be done (there are screens that cannot be turned off)
bool use(const KScreen::ConfigPtr &config, const QString &how);
// the same words; empty: something else, as with two alike and a third beside
QString useOf(const KScreen::ConfigPtr &config);
// the main one: where the panel is
KScreen::OutputPtr mainOf(const KScreen::ConfigPtr &config);
// a screen that comes on finds its place at the right of the others
void placeLast(const KScreen::ConfigPtr &config, const KScreen::OutputPtr &output);
}
