/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The computer one is at, drawn: a laptop, or a screen on its stand. What it shows follows how things are: light, dark or
// half and half, as bright as the screen is, warm when the night light is

import QtQuick
import QtQuick.Shapes
import org.kde.kirigami as Kirigami

Item {
    id: computer
    property bool laptop
    property string mode: "light" // "light", "dark" or "auto"
    property int brightness: -1 // (per cent; below zero: not known, and drawn as full)
    property bool warm
    readonly property real dim: brightness < 0 ? 0 : 100 - brightness

    implicitWidth: 328
    implicitHeight: laptop ? 213 : 232
    Accessible.role: Accessible.Graphic

    Item {
        id: lid
        anchors.horizontalCenter: parent.horizontalCenter
        width: 316
        height: 202

        Item {
            x: 8
            y: 8
            width: 300
            height: 188
            clip: true
            MiniDesktop { }
            Item { // (the dark one comes in from the right)
                anchors.right: parent.right
                width: computer.mode === "light" ? 0 : computer.mode === "dark" ? 300 : 150
                height: 188
                clip: true
                Behavior on width { NumberAnimation { duration: Kirigami.Units.longDuration * 2; easing.type: Easing.InOutQuad } }
                MiniDesktop { anchors.right: parent.right; dark: true }
            }
            Rectangle {
                anchors.fill: parent
                color: "#ff9d3c"
                opacity: computer.warm ? 0.14 : 0
                Behavior on opacity { NumberAnimation { duration: Kirigami.Units.longDuration * 2 } }
            }
            Rectangle {
                anchors.fill: parent
                color: computer.mode === "light" ? "#3f5f9c" : "#070d1d"
                opacity: computer.dim * (computer.mode === "light" ? 0.0040 : 0.0045)
                Behavior on opacity { NumberAnimation { duration: Kirigami.Units.shortDuration } }
            }
        }
        // the frame, over the corners of what it shows
        Shape {
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: Qt.rgba(0.75, 0.82, 0.94, 0.38)
                strokeWidth: 1
                fillColor: "#0c111b"
                fillRule: ShapePath.OddEvenFill
                PathRectangle { x: 0.5; y: 0.5; width: 315; height: 201; topLeftRadius: 15; topRightRadius: 15; bottomLeftRadius: computer.laptop ? 4 : 15; bottomRightRadius: computer.laptop ? 4 : 15 }
                PathRectangle { x: 8; y: 8; width: 300; height: 187; topLeftRadius: 9; topRightRadius: 9; bottomLeftRadius: computer.laptop ? 3 : 9; bottomRightRadius: computer.laptop ? 3 : 9 }
            }
        }
    }

    // the laptop's body
    component Metal: Gradient {
        GradientStop { position: 0; color: "#b9c6da" }
        GradientStop { position: 0.45; color: "#75849e" }
        GradientStop { position: 1; color: "#4d5a72" }
    }
    Rectangle {
        visible: computer.laptop
        y: 202
        width: 328
        height: 11
        topLeftRadius: 3
        topRightRadius: 3
        bottomLeftRadius: 11
        bottomRightRadius: 11
        gradient: Metal { }
        Rectangle { x: 136; width: 56; height: 4; bottomLeftRadius: 4; bottomRightRadius: 4; color: Qt.rgba(0.1, 0.14, 0.215, 0.55) }
    }
    // the screen's stand
    Rectangle {
        visible: !computer.laptop
        anchors.horizontalCenter: parent.horizontalCenter
        y: 202
        width: 52
        height: 22
        gradient: Gradient {
            GradientStop { position: 0; color: "#4d5a72" }
            GradientStop { position: 1; color: "#8593ab" }
        }
    }
    Rectangle {
        visible: !computer.laptop
        anchors.horizontalCenter: parent.horizontalCenter
        y: 223
        width: 128
        height: 9
        topLeftRadius: 5
        topRightRadius: 5
        bottomLeftRadius: 3
        bottomRightRadius: 3
        gradient: Metal { }
    }
}
