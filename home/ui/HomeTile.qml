/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The coloured square of a thing, with a little light from above; "round": a circle

import QtQuick

Tile {
    property bool round
    radius: round ? size / 2 : Math.round(size * 0.28)
    Rectangle {
        anchors.fill: parent
        visible: parent.lit
        radius: parent.radius
        gradient: Gradient {
            GradientStop { position: 0; color: Qt.rgba(1, 1, 1, 0.16) }
            GradientStop { position: 0.6; color: Qt.rgba(1, 1, 1, 0) }
        }
    }
}
