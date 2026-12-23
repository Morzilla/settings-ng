/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include "configfile.h"

// What the history keeps, and what it never looks at.
namespace NgHistory::Policy
{
// the files it watches, by their name in the configuration folder: only settings, none that can hold a secret
// (networks, wallets, accounts and browsers are not here and must not be added)
QStringList files();
// where the values of the global theme are written, under the user's own: "kdedefaults/kwinrc" is the theme's kwinrc
inline constexpr QLatin1String ThemeFolder{"kdedefaults/"};
QString baseName(const QString &file);

enum Kind {
    Noise, // never kept: sizes of windows, what was opened last, dates, places
    Companion, // kept only together with a setting of the same file, and not shown: its checksum, for one
    Setting,
};
Kind kindOf(const QString &file, const QString &group, const QString &key);
// the note of the page "Accessibility" beside what is on trial (see trialNote in pages/access/settings.h)
bool isTrialNote(const QString &file, const QString &group, const QString &key);

// whether two values say the same. For the shortcuts, "active,default,name", only the active keys count: the file is
// rewritten when a program just introduces itself, or when the language changes
bool isSame(const QString &file, const QString &group, const Value &one, const Value &other);
// what to write to go back to "before": that value itself; for a shortcut that was not there, its default keys, which
// is what the program that holds them understands
Value toPutBack(const QString &file, const QString &group, const Value &before, const Value &now);

// the values longer than this are not kept (the change is, without an undo)
constexpr qsizetype LongestValue = 8 * 1024;
}
