/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A window in small: its button, its title, some lines

import QtQuick

Rectangle {
    id: pane
    required property MiniScreen screen
    property color tint: "#3f8fd9"
    property bool lines: true
    readonly property real unit: screen.unit

    radius: 3 * unit
    clip: true
    color: screen.look.dark ? "#3a3c49" : "#f3f1fa"
    border.color: Qt.alpha(screen.look.text, 0.22)
    Row {
        x: 3 * pane.unit
        y: 3 * pane.unit
        spacing: 2 * pane.unit
        Rectangle { width: 5 * pane.unit; height: width; radius: width / 2; color: pane.tint }
        Rectangle { anchors.verticalCenter: parent.verticalCenter; width: pane.width * 0.35; height: 2 * pane.unit; radius: height / 2; color: Qt.alpha(pane.screen.look.text, 0.35) }
    }
    Column {
        visible: pane.lines
        x: 4 * pane.unit
        y: 13 * pane.unit
        spacing: 3 * pane.unit
        Repeater {
            model: [0.72, 0.5, 0.62]
            Rectangle { required property real modelData; visible: y + parent.y + height < pane.height - 2 * pane.unit; width: pane.width * modelData; height: 2 * pane.unit; radius: height / 2; color: Qt.alpha(pane.screen.look.text, 0.16) }
        }
    }
}
