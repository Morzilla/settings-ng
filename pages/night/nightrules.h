/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <KDarkLightSchedule>

#include <QList>
#include <QString>
#include <QStringList>
#include <QTime>
#include <QVariant>

#include <optional>
#include <utility>

// What the page reads and writes, away from the page: KWin's settings of the night light (kwinrc) and those of the hours
// (knighttimerc), the times people type, the hours of a night. Nothing here speaks on the bus.
namespace NgNightRules
{
// (KWin's: nightlightsettings.kcfg)
constexpr int Neutral = 6500;
constexpr int UsualNight = 4500;

struct Settings {
    bool active = false;
    bool always = false;
    int night = UsualNight;
    int day = Neutral;
    bool ownHours = false;
    // where the computer is: found by the system, or typed on KDE's page
    bool findPlace = true;
    double latitude = 0;
    double longitude = 0;
    QTime evening{18, 0};
    QTime morning{6, 0};
    // how long the change takes, in seconds
    int change = 1800;
    // keys that who manages the computer has fixed
    QStringList locked;
    bool operator==(const Settings &) const = default;
};
Settings read();

struct Entry {
    QString group;
    QString key;
    QString value;
    // KDE's own value: not written down, as KDE's pages do
    bool usual = false;
};
// All of them or none; KWin and the hours' service are told, as they are by KDE's pages. false: it is not in the file
bool write(const QString &file, const QList<Entry> &entries);

// "always", "sunset" or "own"
bool writeWhen(const Settings &now, const QString &when);

bool writeWarmth(int kelvin);

// The place that the hours' service found last, if it ever did
struct Place {
    double latitude = 0;
    double longitude = 0;
};
std::optional<Place> placeFound();

// "7", "7:30", "7.30", "0730", "7 30", "7pm". "twelve": the clock is a 12 hour one, and a time without am or pm is taken
// for the half of the day that makes sense
QTime timeFrom(const QString &typed, bool twelve, bool evening);

// The night or the day would be shorter than the change itself: KDE's page does not take it either
bool tooClose(const QTime &evening, const QTime &morning, int change);

// Evening and morning once "time" is typed for one of them. "other": what is typed for the other one and waits, or not
// valid. Someone who works at night turns the two around, and the first of them alone would be too close to the old one.
// Nothing: they are too close
std::optional<std::pair<QTime, QTime>> hoursWith(const Settings &now, bool evening, const QTime &time, const QTime &other);
// Only what changes, both or none
bool writeHours(const Settings &now, const QTime &evening, const QTime &morning);

// The hours as the service sends them ("Schedule"); no cycles: not understood
KDarkLightSchedule scheduleFrom(const QVariant &sent);
// The same made here, when the service is not running
std::optional<KDarkLightSchedule> scheduleFor(const Settings &settings, const std::optional<Place> &found, const QDateTime &now);
// The hours are the fixed ones, that the service goes by when it does not know the place or the sun does not set there
bool isFixed(const KDarkLightSchedule &schedule, const Settings &settings, const QDateTime &now);

struct Night {
    QDateTime evening;
    QDateTime eveningEnd;
    QDateTime morning;
    QDateTime morningEnd;
};
// This night, or by day the next one; none: with those hours it never comes
std::optional<Night> nightAt(const KDarkLightSchedule &schedule, const QDateTime &now);
}
