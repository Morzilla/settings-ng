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

// The profile to propose for when it is plugged in again: the one in use now. Not if it is the saving one it goes to on
// battery too: it was left there the last time, and there would be nothing to go back to.
export function returnProfile(now, onBattery, profiles) {
    return now === "power-saver" && onBattery === now && profiles.includes("balanced") ? "balanced" : now;
}

// and the light: the one of now, if it is higher than on battery
export function returnLight(now, onBattery) {
    return now > onBattery ? now : Math.max(80, onBattery);
}
