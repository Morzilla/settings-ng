/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The pointer, drawn: its tip is at the origin. "clicks" rings go out from it

import QtQuick
import QtQuick.Shapes

Item {
    id: arrow
    required property var look
    property int clicks
    property real size: 20
    width: size
    height: size

    Repeater {
        model: arrow.clicks
        Rectangle {
            required property int index
            readonly property real r: arrow.size * (0.42 + 0.34 * index)
            x: -r
            y: -r
            width: r * 2
            height: width
            radius: r
            color: "transparent"
            border.width: 2
            border.color: Qt.alpha(arrow.look.edge, 1 - index * 0.3)
        }
    }
    Shape {
        scale: arrow.size / 20
        transformOrigin: Item.TopLeft
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            fillColor: arrow.look.dark ? "#ffffff" : "#23232c"
            strokeColor: arrow.look.dark ? "#23232c" : "#ffffff"
            strokeWidth: 1.4
            joinStyle: ShapePath.RoundJoin
            PathPolyline { path: [Qt.point(0, 0), Qt.point(0, 17), Qt.point(4.3, 13.2), Qt.point(7.2, 19.6), Qt.point(10.2, 18.2), Qt.point(7.4, 12), Qt.point(13, 11.6), Qt.point(0, 0)] }
        }
    }
}
