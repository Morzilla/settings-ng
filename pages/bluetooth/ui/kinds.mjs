/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// What a Bluetooth device is, to the eye: a glyph, a colour, a word (tested in autotests/devicestest.cpp)

const kinds = {
    headphones: { icon: "audio-headphones-symbolic", tint: "#8a5ad8", en: "Headphones", it: "Cuffie" },
    speaker: { icon: "audio-speakers-symbolic", tint: "#d9772f", en: "Speaker", it: "Altoparlante" },
    mouse: { icon: "input-mouse-symbolic", tint: "#3f8fd9", en: "Mouse", it: "Mouse" },
    keyboard: { icon: "input-keyboard-symbolic", tint: "#17877f", en: "Keyboard", it: "Tastiera" },
    controller: { icon: "input-gamepad-symbolic", tint: "#c2509a", en: "Controller", it: "Controller" },
    pen: { icon: "input-tablet-symbolic", tint: "#17877f", en: "Drawing tablet", it: "Tavoletta grafica" },
    phone: { icon: "smartphone-symbolic", tint: "#2f9e6a", en: "Phone", it: "Telefono" },
    computer: { icon: "computer-laptop-symbolic", tint: "#5a6b8c", en: "Computer", it: "Computer" },
    watch: { icon: "clock-symbolic", tint: "#5a6b8c", en: "Watch", it: "Orologio" },
    printer: { icon: "printer-symbolic", tint: "#5a6b8c", en: "Printer", it: "Stampante" },
    camera: { icon: "camera-photo-symbolic", tint: "#5a6b8c", en: "Camera", it: "Fotocamera" },
    screen: { icon: "video-display-symbolic", tint: "#6a5ad8", en: "TV or screen", it: "TV o schermo" },
    other: { icon: "network-bluetooth-symbolic", tint: "#4a55c9", en: "", it: "" }
};

const byIcon = {
    "input-mouse": "mouse", "input-keyboard": "keyboard", "input-gaming": "controller", "input-tablet": "pen", "phone": "phone", "computer": "computer",
    "printer": "printer", "camera-photo": "camera", "camera-video": "camera", "video-display": "screen", "audio-card": "speaker"
};

// audio: whether it is something to listen from, as home/ui/headphones.mjs tells
export function nameOf(audio, deviceClass, icon, appearance) {
    const major = (deviceClass >> 8) & 0x1f;
    const minor = (deviceClass >> 2) & 0x3f;
    const look = appearance >> 6; // (what a Low Energy device says it is: its category)
    // (a television plays sound too, and is not a pair of headphones)
    if (icon === "video-display" || (major === 4 && minor >= 11 && minor <= 16 && byIcon[icon] !== "camera")) {
        return "screen";
    }
    if (audio) {
        return icon === "audio-card" || (major === 4 && (minor === 5 || minor === 7 || minor === 8 || minor === 10)) || look === 33 ? "speaker" : "headphones";
    }
    if (look === 3 || (major === 7 && minor === 1)) {
        return "watch";
    }
    return byIcon[icon] ?? ({ 1: "phone", 2: "computer", 5: "screen" })[look] ?? ({ 1: "computer", 2: "phone" })[major] ?? "other";
}

// whether it is used to point or type (as BluetoothDevice::isInput)
export function isInput(deviceClass, icon, appearance) {
    if (icon.startsWith("input-")) {
        return icon !== "input-gaming";
    }
    return (((deviceClass >> 8) & 0x1f) === 5 && (deviceClass & 0xc0) !== 0) || [0x3c1, 0x3c2, 0x3c5].includes(appearance);
}

export function kindOf(audio, deviceClass, icon, appearance) {
    return kinds[nameOf(audio, deviceClass, icon, appearance)];
}
