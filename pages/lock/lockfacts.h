/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <KConfig>

#include <QKeySequence>
#include <QList>
#include <QVariantMap>

// What is around the screen lock: its picture, its keys, whether one gets in without a password anyway. Reading only.
namespace LockFacts
{
// The picture of the lock screen. "kind": "picture" ("picture", a file's url), "colour" ("colour"), "slides", "other" (a
// kind of wallpaper that has no picture to show here), "gone" (its file is not there any more), "missing" (the kind of
// wallpaper is not installed); "name"; "clock": it shows one
QVariantMap picture(const KConfig &config);

// the caps to press, one list for each way: ["Meta", "L"]. Those with the special "lock" key are in "special", and told
// in words: many keyboards do not have it
QVariantMap keys(const QList<QKeySequence> &sequences);

// The computer goes into this user's session by itself when it is turned on, as the login screen in use (SDDM or Plasma's)
// is told in its files, that anyone may read. False also when it cannot be known. "root" is for the tests
bool entersAlone(const QString &user, const QString &root = QString());
}
