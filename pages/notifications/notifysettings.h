/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <KSharedConfig>

#include <QDateTime>
#include <QVariantMap>

// The settings of Plasma's notifications (plasmanotifyrc): what holds, and writing one key and nothing else. The keys,
// their names and what they are when nobody set them are those of libnotificationmanager (kcfg/*.kcfg).
namespace NotifySettings
{
extern const QString File;

struct Entry {
    QStringList group;
    QString key;
    QVariant standard; // when nobody has set it: also says its type
};

// "fullscreen", "sharing", "mirrored" (silent by itself), "urgent" (shown all the same), "position", "timeout", "until"
Entry entry(const QString &what);
// "popups", "dnd", "history", "badges" of an app ("app/…") or a service ("service/…")
Entry entryOf(const QString &sender, const QString &what);

// all of the first; "position" as a number (see Place), "until" as it is written, "badges" (counted on the icons, for
// all the apps), "locked": the ones fixed by who manages the computer
QVariantMap general(const KConfig &config);
// all of the second; "locked" as above
QVariantMap behaviour(const KConfig &config, const QString &sender);

enum Place {
    NearTray,
    TopLeft,
    TopCenter,
    TopRight,
    BottomLeft,
    BottomCenter,
    BottomRight,
};

// Told to who is listening (the panel). An invalid value, or the one that holds anyway, leaves nothing in the user's
// file. False if it is not on the disk in the end: then nothing of it is left behind.
bool write(const KSharedConfig::Ptr &config, const Entry &entry, const QVariant &value);

// The hours of Plasma's own menu, so that the two say the same
struct Hours {
    QDateTime hour; // an hour from now, or an hour more
    QDateTime evening; // invalid: it is evening already
    QDateTime morning; // the next one
    QDateTime ever; // Plasma has no "for good": a year
};
Hours hours(const QDateTime &now, const QDateTime &until = {});
// so far away that it means "until I say so"
bool isForGood(const QDateTime &now, const QDateTime &until);
// whether this silence was started by the panel's own keys between these two moments
bool isFromKeys(const QDateTime &until, const QDateTime &from, const QDateTime &to);

// where the panel with the notifications' icon is, as Plasma has written it: "edge" ("top", "bottom", "left", "right"),
// "end" (the icon is in the second half of it). Empty if there is none
QVariantMap panel(const KConfig &desktop);
}
