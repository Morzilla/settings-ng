/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A screen in small, for the pictures

import QtQuick

Rectangle {
    id: screen
    required property Item around
    readonly property alias look: look
    // a sixtieth of its height
    readonly property real unit: height / 60
    // the panel at the foot
    property bool panel

    radius: 8
    clip: true
    border.color: look.veil
    gradient: Gradient {
        orientation: Gradient.Horizontal
        GradientStop { position: 0; color: Qt.alpha(look.edge, look.dark ? 0.34 : 0.26) }
        GradientStop { position: 1; color: Qt.alpha(look.edge, look.dark ? 0.12 : 0.10) }
    }
    Tones { id: look; around: screen.around }

    Rectangle {
        visible: screen.panel
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 3 * screen.unit
        width: parent.width * 0.5
        height: 6 * screen.unit
        radius: 3 * screen.unit
        color: Qt.alpha(look.dark ? "#ffffff" : "#5a5570", 0.24)
    }
}
