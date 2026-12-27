/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The desktop just after one has logged in, in small: with the windows of before, with the ones of a set, or with none

import QtQuick

Rectangle {
    id: picture
    // "previous", "saved", "empty"
    property string mode
    required property Item around
    readonly property real unit: height / 60

    radius: 8
    clip: true
    border.color: look.veil
    gradient: Gradient {
        orientation: Gradient.Horizontal
        GradientStop { position: 0; color: Qt.alpha(look.edge, look.dark ? 0.34 : 0.26) }
        GradientStop { position: 1; color: Qt.alpha(look.edge, look.dark ? 0.12 : 0.10) }
    }
    readonly property var look: picture.around.look

    component Pane: Rectangle {
        id: pane
        property color tint
        radius: 3 * picture.unit
        color: look.dark ? "#3a3c49" : "#f3f1fa"
        border.color: Qt.alpha(look.text, 0.22)
        Row {
            x: 3 * picture.unit
            y: 3 * picture.unit
            spacing: 2 * picture.unit
            Rectangle { width: 5 * picture.unit; height: width; radius: width / 2; color: pane.tint }
            Rectangle { anchors.verticalCenter: parent.verticalCenter; width: pane.width * 0.35; height: 2 * picture.unit; radius: height / 2; color: Qt.alpha(look.text, 0.35) }
        }
        Column {
            x: 4 * picture.unit
            y: 13 * picture.unit
            spacing: 3 * picture.unit
            Repeater {
                model: [0.72, 0.5, 0.62]
                Rectangle { required property real modelData; visible: y + parent.y + height < pane.height - 2 * picture.unit; width: pane.width * modelData; height: 2 * picture.unit; radius: height / 2; color: Qt.alpha(look.text, 0.16) }
            }
        }
    }

    // where they were
    Pane { visible: picture.mode === "previous"; x: parent.width * 0.10; y: parent.height * 0.12; width: parent.width * 0.50; height: parent.height * 0.52; tint: "#3f8fd9" }
    Pane { visible: picture.mode === "previous"; x: parent.width * 0.42; y: parent.height * 0.28; width: parent.width * 0.46; height: parent.height * 0.46; tint: "#d9772f" }
    // side by side: always the same
    Pane { visible: picture.mode === "saved"; x: parent.width * 0.09; y: parent.height * 0.16; width: parent.width * 0.38; height: parent.height * 0.54; tint: "#2f9e6a" }
    Pane { visible: picture.mode === "saved"; x: parent.width * 0.53; y: parent.height * 0.16; width: parent.width * 0.38; height: parent.height * 0.54; tint: "#c2509a" }

    // the panel
    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 4 * picture.unit
        width: parent.width * 0.56
        height: 7 * picture.unit
        radius: 3 * picture.unit
        color: Qt.alpha(look.dark ? "#ffffff" : "#5a5570", 0.24)
        Row {
            anchors.centerIn: parent
            spacing: 3 * picture.unit
            Repeater {
                model: 5
                Rectangle { width: 3 * picture.unit; height: width; radius: width / 3; color: Qt.alpha(look.text, 0.45) }
            }
        }
    }
}
