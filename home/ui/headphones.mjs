/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// What the guided path "Bluetooth headphones or speakers" has to work out by itself (tested in autotests/pathstest.cpp)

// the services of what plays sound: A2DP, headset, hands-free, LE Audio
const audio = ["110b", "1108", "111e", "184e"];

// whether it is something to listen from: a phone or a computer sends sound, it is not one of them
export function isAudio(deviceClass, icon, uuids) {
    const major = (deviceClass >> 8) & 0x1f;
    if (major === 4) {
        return true;
    }
    if (major === 1 || major === 2 || major === 5) {
        return false;
    }
    // (a Low Energy one has no class: its icon, or its services, say it)
    return /^audio-(headset|headphones|card|speakers)/.test(icon ?? "") || (uuids ?? []).some(uuid => audio.includes(uuid.toLowerCase().replace(/^0000/, "").slice(0, 4)));
}

// whether an output of the sound is the one of that device: PipeWire and PulseAudio write its address in the name
// (bluez_output.AA_BB_CC_DD_EE_FF.1, bluez_sink.AA_BB_CC_DD_EE_FF.a2dp_sink) and in the properties
export function isOutputOf(address, name, properties) {
    const plain = text => (text ?? "").toString().toUpperCase().replace(/[^0-9A-F]/g, "");
    const wanted = plain(address);
    if (wanted.length !== 12) {
        return false;
    }
    const written = /([0-9A-F]{2}[_:]){5}[0-9A-F]{2}/i.exec(name ?? "");
    return (isBluetooth(name) && written !== null && plain(written[0]) === wanted)
        || plain(properties?.["api.bluez5.address"]) === wanted || plain(properties?.["device.string"]) === wanted;
}

// whether an output is of something connected by Bluetooth
export function isBluetooth(name) {
    return /^bluez/.test(name ?? "");
}

// what went wrong, from BluezQt's number of the error: "off", "refused", "wait", "silent" (did not answer)
export function reasonOf(error) {
    switch (error) {
    case 1: return "off";
    case 8: return "wait";
    case 3: case 14: case 15: case 16: case 17: case 18: return "refused";
    default: return "silent";
    }
}
