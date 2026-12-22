/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// What the guided path "Make the battery last longer" has to work out by itself (tested in autotests/pathstest.cpp)

// the hours and the minutes of a time in seconds (rounded together, or an hour could have 60 minutes)
export function hoursAndMinutes(seconds) {
    const all = Math.round(seconds / 60);
    return [Math.floor(all / 60), all % 60];
}

// the light to propose for when it runs on battery: lower than now, and never too dark to see
export function lowerLight(now) {
    return Math.max(10, Math.min(50, Math.round(now * 0.7 / 5) * 5));
}
