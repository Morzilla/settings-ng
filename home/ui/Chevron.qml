/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The small arrow of what opens another page

import QtQuick
import QtQuick.Shapes

Item {
    id: arrow
    property color color
    property bool back // (from right to left)
    implicitWidth: 14
    implicitHeight: 14
    Shape {
        anchors.centerIn: parent
        width: 16
        height: 16
        scale: arrow.width / 16
        rotation: arrow.back ? 180 : 0
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeColor: arrow.color
            strokeWidth: 1.45
            fillColor: "transparent"
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin
            PathSvg { path: "M6 3.5 10.5 8 6 12.5" }
        }
    }
}
