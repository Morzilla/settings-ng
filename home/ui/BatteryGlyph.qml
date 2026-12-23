/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A battery as full as it is

import QtQuick
import QtQuick.Shapes

Row {
    id: glyph
    required property var page
    property int percent
    property bool charging
    readonly property var look: page.paint
    spacing: 2
    Accessible.ignored: true
    Rectangle {
        width: 48
        height: 22
        radius: 7
        color: "transparent"
        border.width: 1.5
        border.color: glyph.look.soft
        Rectangle {
            id: fill
            readonly property color ink: glyph.percent <= 15 && !glyph.charging ? glyph.look.amber : "#2f9e6a"
            x: 4
            y: 4
            width: Math.max(4, Math.round((parent.width - 8) * glyph.percent / 100))
            height: parent.height - 8
            radius: 3.5
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0; color: Qt.darker(fill.ink, 1.06) }
                GradientStop { position: 1; color: Qt.lighter(fill.ink, 1.08) }
            }
        }
        Shape { // (the light bolt: a drawing of its own, to be read on the green and on the glass)
            visible: glyph.charging
            anchors.centerIn: parent
            width: 14
            height: 14
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                fillColor: glyph.look.dark || glyph.percent > 55 ? "#f2fbf6" : "#174f35"
                strokeColor: "transparent"
                scale: Qt.size(0.875, 0.875)
                PathSvg { path: "M9.5 1 3.5 9h4L6.5 15 12.5 7h-4z" }
            }
        }
    }
    Rectangle { anchors.verticalCenter: parent.verticalCenter; width: 3; height: 9; topRightRadius: 2; bottomRightRadius: 2; color: glyph.look.soft }
}
