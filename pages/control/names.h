/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include "history.h"

#include <QVariantMap>

// The changes of the history in plain words: what the common keys are called, what their values mean, on which page
// they are set. A key that is not in the table keeps its technical name.
namespace NgNames
{
// {"title", "to", "from", "page", "technical", "rank"}; "page" is the id of the settings page, if known. "many": the
// title alone, because the values would say nothing. "toColour", "fromColour": when the values are colours. No text is
// longer than a couple of lines, whatever the file holds; none of them is meant as rich text.
// battery: the computer has one, and what is set "plugged in" is not all there is.
QVariantMap describe(const NgHistory::Change &change, bool battery = true);
}
