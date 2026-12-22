/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The batteries of the mouse, the headphones and the like, small

import QtQuick

Card {
    id: card
    required property NgPage page
    readonly property var kinds: ({
        mouse: ["input-mouse-symbolic", page.t("Mouse", "Mouse")], keyboard: ["input-keyboard-symbolic", page.t("Keyboard", "Tastiera")],
        phone: ["smartphone-symbolic", page.t("Phone", "Telefono")], tablet: ["tablet-symbolic", page.t("Tablet", "Tablet")],
        gamepad: ["input-gamepad-symbolic", page.t("Controller", "Controller")], pen: ["input-tablet-symbolic", page.t("Pen", "Penna")],
        touchpad: ["input-touchpad-symbolic", page.t("Touchpad", "Touchpad")], headphones: ["audio-headphones-symbolic", page.t("Headphones", "Cuffie")],
        speaker: ["audio-speakers-symbolic", page.t("Speaker", "Cassa")], other: ["battery-symbolic", page.t("Accessory", "Accessorio")]
    })

    title: page.t("Batteries of your accessories", "Batterie degli accessori")

    Repeater {
        model: kcm.accessories.length
        delegate: Small {
            required property int index
            readonly property var item: kcm.accessories[index] ?? {}
            readonly property var kind: card.kinds[item.kind] ?? card.kinds.other
            page: card.page
            icon: kind[0]
            name: item.name || kind[1]
            text: item.charging ? page.t("Charging", "In carica") : ""
            percent: item.percent ?? -1
            level: item.level === "low" ? page.t("Low", "Scarica") : item.level === "normal" ? page.t("Fair", "Discreta") : item.level === "high" ? page.t("Good", "Buona") : item.level === "full" ? page.t("Full", "Carica") : ""
            tint: item.level === "low" ? page.look.bad : page.toneOf(percent < 0 ? 100 : percent, !item.charging)
        }
    }
}
