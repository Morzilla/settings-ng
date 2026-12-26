/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// How bright the chosen screen is: what one changes most, right under its name

import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

ColumnLayout {
    id: light
    required property var page
    readonly property var its: page.its
    readonly property var can: its.can ?? {}
    readonly property bool hdr: (can.hdr ?? false) && (its.hdr ?? false)
    readonly property bool dims: hdr || (can.brightness ?? false)
    // whose brightness is in the hands of its own buttons
    readonly property bool handsOff: (can.ddc ?? false) && !(its.ddc ?? true) && !hdr
    spacing: 14

    Amount {
        // (KWin says if it can: without the cable it may still dim the picture by itself)
        visible: light.dims
        objectName: "brightness"
        page: light.page
        name: light.page.t("Brightness", "Luminosità")
        whose: light.its.autoBrightness && light.can.autoBrightness ? light.page.t("it also follows the light in the room", "segue anche la luce della stanza") : ""
        glyph: "brightness-high-symbolic"
        setting: "brightness"
        now: light.its.brightness ?? 1
    }
    Hint {
        visible: !light.dims
        font: Kirigami.Theme.defaultFont
        text: light.handsOff ? light.page.t("You set the brightness of this screen with its own buttons, as you chose further down.", "La luminosità di questo schermo la regoli con i suoi tasti, come hai scelto più sotto.")
                             : light.page.t("The computer cannot set the brightness of this screen: use the buttons on it.", "Il computer non può regolare la luminosità di questo schermo: usa i tasti che ha sopra.")
    }
    SwitchRow {
        ring: true
        visible: light.dims && (light.can.autoBrightness ?? false)
        text: light.page.t("Follow the light in the room", "Segui la luce della stanza")
        hint: light.page.t("Brighter by day, dimmer in the evening, by itself.", "Più luce di giorno, meno la sera, da solo.")
        on: light.its.autoBrightness ?? false
        onToggled: on => kcm.set(light.its.name, "autoBrightness", on)
    }
}
