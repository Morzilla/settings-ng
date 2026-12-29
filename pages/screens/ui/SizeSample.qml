/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A few words and a window, as large as they would be with that size of things

import QtQuick
import QtQuick.Controls as QQC2

ScreenFace {
    id: sample
    // per cent
    property int size: 100
    frame: 3
    readonly property real grown: size / 100
    Rectangle {
        x: 7
        y: 7
        width: parent.width
        height: parent.height
        radius: 4
        color: sample.dark ? "#e6323c57" : "#ebf1f6fe"
        border.color: sample.dark ? "#33ffffff" : "#33324a78"
        clip: true
        Column {
            x: 5 * sample.grown
            y: 4 * sample.grown
            spacing: 3 * sample.grown
            QQC2.Label { text: "Aa"; font.pixelSize: 11 * sample.grown; font.weight: Font.DemiBold; color: sample.dark ? "white" : "#1d2740"; Accessible.ignored: true }
            Repeater {
                model: [34, 24, 30]
                Rectangle { required property int modelData; width: modelData * sample.grown; height: 2.5 * sample.grown; radius: height / 2; color: sample.dark ? "#66ffffff" : "#66324a78" }
            }
        }
    }
}
