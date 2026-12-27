/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The button that does what one came for: tinted and edged with the accent, its words as easy to read as the rest

import QtQuick
import QtQuick.Controls as QQC2

QQC2.Button {
    id: button
    // something never disabled: see Choice
    required property Item around
    leftPadding: 16
    rightPadding: 16
    topPadding: 8
    bottomPadding: 8
    opacity: enabled ? 1 : 0.55
    Keys.onReturnPressed: click()
    Keys.onEnterPressed: click()

    readonly property var tones: button.around.look

    background: Rectangle {
        radius: 9
        color: Qt.alpha(tones.edge, (button.down ? 0.42 : button.hovered ? 0.34 : 0.26) - (tones.dark ? 0 : 0.06))
        border.color: tones.edge
        border.width: button.visualFocus ? 2 : 1
        Rectangle {
            visible: button.visualFocus
            anchors.fill: parent
            anchors.margins: -3
            radius: parent.radius + 3
            color: "transparent"
            border.color: Qt.alpha(tones.text, 0.7)
        }
    }
    contentItem: QQC2.Label {
        text: button.text
        color: tones.text
        font.weight: Font.DemiBold
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }
}
