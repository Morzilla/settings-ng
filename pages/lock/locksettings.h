/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <KConfig>
#include <KSharedConfig>

#include <QVariantMap>

// The settings of KDE's screen lock (kscreenlockerrc, [Daemon]): what holds, writing one of them and nothing else, and
// what comes of them together with the power settings. The rules are those of kscreenlocker (ksldapp.cpp).
namespace LockSettings
{
// for a time that never comes
constexpr int Never = -1;

struct Values {
    double minutes = 5; // without use, before it locks; 0: never by itself
    bool password = true; // one is asked at all
    int grace = 5; // seconds, after it has locked by itself, in which it opens without; Never: always without
    bool resume = true; // it locks when the computer goes to sleep
    bool start = false; // it locks as soon as one is logged in
    QStringList locked; // "after", "password", "resume", "start": fixed by who manages the computer
    bool operator==(const Values &) const = default;
};
Values read(const KConfig &config);
QVariantMap toMap(const Values &values);

// What: "after" (minutes; 0: never), "password" (seconds; 0: at once; Never), "ask" (a password or none, the seconds as
// they are), "byHand" (one is asked, but not when it has locked by itself), "resume", "start". All or nothing; false if it is not on the disk in the end.
bool write(const KSharedConfig::Ptr &config, const QString &what, double value);

// when nobody uses the computer (seconds; 0: never), if it is known
struct Power {
    bool known = false;
    int off = 0;
    int sleep = 0;
    int action = 0; // what it does after "sleep": see PowerSettings::Action
};

// What happens to who leaves the computer:
//  how: "lock", "sleep" (it locks because it goes to sleep), "open" (it goes to sleep, and wakes up open), "never"
//  after: seconds, of the above; 0 if never
//  password: seconds after that; Never: it opens without
//  off: seconds, if the screen goes off before that, or goes off and nothing locks; else 0
//  late: seconds after which it goes to sleep, if that is before the time set for the lock, which then never comes; else 0
QVariantMap outcome(const Values &values, const Power &power);
}
