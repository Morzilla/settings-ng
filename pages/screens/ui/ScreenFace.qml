/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A screen as one sees it standing there: its frame, a calm picture on it, the panel if it is the main one

import QtQuick
import QtQuick.Shapes

Rectangle {
    id: face
    property bool dark
    property bool off
    property bool panel
    property real frame: 4
    default property alias content: inside.data
    readonly property real unit: Math.min(inside.width, inside.height) / 100

    radius: frame * 2
    color: dark ? "#d9101420" : "#d92f3850"

    Item {
        id: inside
        anchors.fill: parent
        anchors.margins: face.frame
        clip: true
        Rectangle {
            anchors.fill: parent
            radius: face.frame
            gradient: Gradient {
                GradientStop { position: 0; color: face.off ? (face.dark ? "#1b2030" : "#59647e") : face.dark ? "#2b4472" : "#d5e6fa" }
                GradientStop { position: 1; color: face.off ? (face.dark ? "#161a27" : "#4c566e") : face.dark ? "#42549a" : "#bccff1" }
            }
        }
        Shape {
            visible: !face.off
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            component Hill: ShapePath {
                id: hill
                property string shape
                property real strength
                strokeColor: "transparent"
                scale: Qt.size(inside.width / 272, inside.height / 170)
                fillGradient: LinearGradient {
                    x1: 0
                    x2: inside.width
                    GradientStop { position: 0; color: Qt.alpha(face.dark ? "#4f8fdc" : "#8fb4e6", hill.strength) }
                    GradientStop { position: 1; color: Qt.alpha(face.dark ? "#9276d8" : "#a795dc", hill.strength) }
                }
                PathSvg { path: hill.shape }
            }
            Hill { strength: face.dark ? 0.32 : 0.45; shape: "M0 92C60 40 120 130 190 78S262 30 272 34V170H0z" }
            Hill { strength: face.dark ? 0.42 : 0.6; shape: "M0 132C70 88 130 160 200 112S262 82 272 84V170H0z" }
        }
        Rectangle {
            visible: face.panel && !face.off
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 4 * face.unit
            width: parent.width * 0.46
            height: Math.max(3, 7 * face.unit)
            radius: height / 2
            color: face.dark ? "#59ffffff" : "#a6ffffff"
        }
    }
}
