/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include "history.h"

// Telling the running programs what was put back, each in the way KDE's own pages do it.
namespace NgHistory
{
// the global shortcuts are held by a service that writes the file itself: it is asked to set them. False: it refused
bool askForShortcuts(const QList<Change> &changes);
// everything else, after the files are written
bool tellPrograms(const QList<Change> &changes);
}
