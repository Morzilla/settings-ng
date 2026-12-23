/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Bluetooth as the home needs it: whether it is there and on, what is connected, turning it on and off and knowing whether
// it did

import QtQuick
import org.kde.bluezqt as BluezQt
import "headphones.mjs" as Audio
import "kinds.mjs" as Kinds

QtObject {
    id: state
    readonly property var manager: BluezQt.Manager
    // (without its adapter too, if it is blocked: some computers take it away altogether)
    readonly property bool there: manager.operational && (manager.adapters.length > 0 || manager.bluetoothBlocked)
    readonly property bool working: manager.bluetoothOperational
    readonly property bool on: wanted.length > 0 ? wanted === "on" : working
    // "on" or "off" while it is being turned
    property string wanted
    property bool failed
    // the devices connected now: name, kind and input (kinds.mjs), battery in per cent or below zero if it does not say
    readonly property var devices: manager.connectedDevices.map(device => ({
        name: device.name,
        kind: Kinds.nameOf(Audio.isAudio(device.deviceClass, device.icon, device.uuids), device.deviceClass, device.icon, 0),
        input: Kinds.isInput(device.deviceClass, device.icon, device.appearance),
        battery: device.battery ? device.battery.percentage : -1
    }))
    readonly property var headphones: devices.find(one => one.kind === "headphones") ?? null
    // what stops at once if it is turned off
    readonly property var inputs: devices.filter(one => one.input).map(one => one.name)

    // (as Plasma's own switch does: an adapter can be off without being blocked)
    function turn(on) {
        failed = false;
        wanted = on ? "on" : "off";
        manager.bluetoothBlocked = !on;
        power(on);
        again.restart();
        patience.restart();
        settle();
    }
    function power(on) {
        manager.adapters.forEach(adapter => { adapter.powered = on; });
    }
    function settle() {
        if (wanted === (working ? "on" : "off")) {
            wanted = "";
            again.stop();
            patience.stop();
        }
    }
    onWorkingChanged: { failed = false; settle(); }
    // (an adapter that was blocked comes back a moment later)
    readonly property Timer again: Timer { interval: 1200; onTriggered: if (state.wanted === "on") state.power(true) }
    // (or later still, and off)
    readonly property Connections arrivals: Connections {
        target: state.manager
        function onAdapterAdded(adapter) {
            if (state.wanted === "on") {
                adapter.powered = true;
            }
        }
    }
    readonly property Timer patience: Timer { interval: 6000; onTriggered: { state.failed = true; state.wanted = ""; } }
}
