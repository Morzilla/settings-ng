/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The little desktop on the drawn computer: a wallpaper, the panel's islands, two windows; light or dark

import QtQuick
import QtQuick.Shapes

Item {
    id: desk
    property bool dark
    readonly property color bar: dark ? Qt.rgba(0.055, 0.078, 0.14, 0.66) : Qt.rgba(1, 1, 1, 0.62)
    readonly property color edge: dark ? Qt.rgba(0.80, 0.87, 1, 0.30) : Qt.rgba(1, 1, 1, 0.85)
    readonly property color ground: dark ? Qt.rgba(0.13, 0.16, 0.243, 0.93) : Qt.rgba(0.925, 0.953, 0.988, 0.90)
    readonly property color mark: dark ? Qt.rgba(1, 1, 1, 0.26) : Qt.rgba(0.196, 0.333, 0.53, 0.26)
    readonly property color block: dark ? Qt.rgba(1, 1, 1, 0.10) : Qt.rgba(0.353, 0.53, 0.784, 0.20)
    readonly property color hillFrom: dark ? "#4f8fdc" : "#8fb4e6"
    readonly property color hillTo: dark ? "#9276d8" : "#a795dc"

    implicitWidth: 300
    implicitHeight: 188

    component Hill: ShapePath {
        id: hill
        property string shape
        property real strength
        strokeColor: "transparent"
        scale: Qt.size(300 / 272, 188 / 170)
        fillGradient: LinearGradient {
            x1: 0
            x2: 300
            GradientStop { position: 0; color: Qt.alpha(desk.hillFrom, hill.strength) }
            GradientStop { position: 1; color: Qt.alpha(desk.hillTo, hill.strength) }
        }
        PathSvg { path: hill.shape }
    }
    component Pane: Rectangle {
        id: pane
        radius: 7
        color: desk.ground
        border.color: desk.edge
        Rectangle { // (its shadow, as much of it as is seen)
            z: -1
            anchors.fill: parent
            anchors.topMargin: 3
            anchors.margins: -2
            anchors.bottomMargin: -5
            radius: 10
            color: Qt.rgba(0.03, 0.06, 0.16, 0.16)
        }
        Row {
            anchors.right: parent.right
            anchors.rightMargin: 7
            y: 5
            spacing: 3
            Repeater {
                model: [desk.mark, desk.mark, "#e0705c"]
                Rectangle { required property color modelData; width: 4; height: 4; radius: 2; color: modelData }
            }
        }
    }

    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0; color: desk.dark ? "#263d67" : "#d8e8fa" }
            GradientStop { position: 1; color: desk.dark ? "#3a4d89" : "#bdd0f1" }
        }
    }
    Shape {
        anchors.fill: parent
        preferredRendererType: Shape.CurveRenderer
        Hill { strength: 0.5; shape: "M0 92C60 40 120 130 190 78S262 30 272 34V170H0z" }
        Hill { strength: 0.75; shape: "M0 132C70 88 130 160 200 112S262 82 272 84V170H0z" }
    }
    Rectangle { x: 8; y: 6; width: 42; height: 9; radius: 4.5; color: desk.bar }
    Rectangle { x: 126; y: 6; width: 48; height: 9; radius: 4.5; color: desk.bar }
    Rectangle { x: 258; y: 6; width: 34; height: 9; radius: 4.5; color: desk.bar }

    Pane { // files
        x: 20; y: 26; width: 126; height: 92
        Grid {
            x: 12
            y: 24
            columns: 4
            columnSpacing: 10
            rowSpacing: 13
            Repeater {
                model: 8
                Item {
                    width: 18
                    height: 20
                    Rectangle { y: -3; width: 8; height: 3; topLeftRadius: 2; topRightRadius: 2; color: "#6ba4e0"; opacity: 0.72 }
                    Rectangle {
                        width: 18
                        height: 13
                        radius: 3
                        topLeftRadius: 1
                        opacity: 0.72
                        gradient: Gradient {
                            GradientStop { position: 0; color: "#6ba4e0" }
                            GradientStop { position: 1; color: "#7f8bd6" }
                        }
                    }
                    Rectangle { x: 2; y: 17; width: 14; height: 3; radius: 1.5; color: desk.mark }
                }
            }
        }
    }
    Pane { // this very program
        x: 113; y: 70; width: 165; height: 102
        Column {
            x: 10
            y: 17
            spacing: 6
            Glow { width: 34; height: 6; radius: 3; from: "#5b9ade"; to: "#8c78cf" }
            Repeater {
                model: [27, 30, 23, 28]
                Rectangle { required property int modelData; width: modelData; height: 4; radius: 2; color: desk.mark }
            }
        }
        Rectangle { x: 52; y: 14; width: 103; height: 38; radius: 5; color: desk.block }
        Rectangle { x: 52; y: 58; width: 48.5; height: 25; radius: 5; color: desk.block }
        Rectangle { x: 106.5; y: 58; width: 48.5; height: 25; radius: 5; color: desk.block }
    }
}
