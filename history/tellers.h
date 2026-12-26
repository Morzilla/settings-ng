/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include "history.h"

// Telling the running programs what was put back, each in the way KDE's own pages do it.
namespace NgHistory
{
// the actions that have now a key these shortcuts would take; nothing: the service does not say
std::optional<QList<Holder>> shortcutHolders(const QList<Change> &changes);
// The global shortcuts are held by a service that writes the file itself: it is asked to set them, and to take their
// keys away from who has them now. False: it refused, or some are of other
// actions and they are not to be taken; nothing has changed
bool askForShortcuts(const QList<Change> &changes, bool take);
// the effects of KWin's whose own settings are among these: it does not read those again by itself
QStringList effectsOf(const QList<Change> &changes);
// everything else, after the files are written
bool tellPrograms(const QList<Change> &changes);
}
