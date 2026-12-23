/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// How to make a device show itself to this computer

import QtQuick
import QtQuick.Layouts

ColumnLayout {
    id: tips
    required property var page
    Layout.fillWidth: true
    spacing: 6
    Tip { icon: "audio-headphones-symbolic"; text: tips.page.t("Headphones and speakers: hold the power or Bluetooth button until a light blinks quickly.", "Cuffie e casse: tieni premuto il tasto di accensione o Bluetooth finché una luce lampeggia veloce.") }
    Tip { icon: "audio-headset-symbolic"; text: tips.page.t("Earbuds: open the case and hold its button.", "Auricolari: apri la custodia e tieni premuto il suo tasto.") }
    Tip { icon: "smartphone-symbolic"; text: tips.page.t("Phones: open their Bluetooth settings and leave them on the screen.", "Telefoni: apri le loro impostazioni Bluetooth e lasciale sullo schermo.") }
}
