/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// What the hand does (on the left) and what the page does (on the right)

import QtQuick
import QtQuick.Shapes
import org.kde.kirigami as Kirigami

Item {
    id: picture
    required property var look
    property string kind
    property bool natural
    property bool lit
    property bool moving
    // how far the hand has gone, from 0 to 1
    property real way: 0.5
    readonly property color line: Qt.alpha(look.text, 0.34)
    readonly property color mark: lit ? look.accent : look.hint

    SequentialAnimation {
        running: picture.moving && picture.visible && Kirigami.Units.longDuration > 1
        loops: Animation.Infinite
        onRunningChanged: if (!running) picture.way = 0.5
        PropertyAction { target: picture; property: "way"; value: 0 }
        PauseAnimation { duration: 250 }
        NumberAnimation { target: picture; property: "way"; to: 1; duration: 800; easing.type: Easing.InOutQuad }
        PauseAnimation { duration: 450 }
    }

    // (drawn: an icon this size is a hair's breadth, too faint to say which way)
    component Arrow: Shape {
        property bool up
        width: 14
        height: 22
        rotation: up ? 180 : 0
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeColor: picture.mark
            strokeWidth: 2.4
            fillColor: "transparent"
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin
            PathPolyline { path: [Qt.point(7, 2), Qt.point(7, 20)] }
        }
        ShapePath {
            strokeColor: picture.mark
            strokeWidth: 2.4
            fillColor: "transparent"
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin
            PathPolyline { path: [Qt.point(1.5, 14.5), Qt.point(7, 20), Qt.point(12.5, 14.5)] }
        }
    }

    Row {
        anchors.centerIn: parent
        height: Math.min(60, parent.height - 6)
        spacing: Math.min(26, picture.width / 9)

        Row {
            height: parent.height
            spacing: 5
            // the touchpad, the mouse or the stick
            Rectangle {
                height: parent.height
                width: picture.kind === "touchpad" ? height * 1.2 : picture.kind === "mouse" ? height * 0.62 : height * 0.9
                radius: picture.kind === "mouse" ? width / 2 : 8
                color: "transparent"
                border.color: picture.line
                border.width: 1.5
                Repeater {
                    model: picture.kind === "touchpad" ? 2 : 0
                    delegate: Rectangle {
                        required property int index
                        width: 11
                        height: 14
                        radius: 5.5
                        color: picture.mark
                        x: parent.width / 2 + (index === 0 ? -13 : 2)
                        y: parent.height * (0.18 + 0.42 * picture.way) + (index === 0 ? 3 : 0)
                    }
                }
                Rectangle {
                    visible: picture.kind === "mouse"
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: parent.height * 0.16
                    width: 9
                    height: parent.height * 0.36
                    radius: 4.5
                    color: Qt.alpha(picture.mark, 0.30)
                    Rectangle {
                        width: 9
                        height: 7
                        radius: 3.5
                        color: picture.mark
                        y: (parent.height - height) * picture.way
                    }
                }
                Rectangle {
                    visible: picture.kind === "stick"
                    width: 18
                    height: 18
                    radius: 9
                    color: picture.mark
                    x: (parent.width - width) / 2
                    y: (parent.height - height) / 2 + 12 * (picture.way - 0.5)
                }
            }
            Arrow { anchors.verticalCenter: parent.verticalCenter }
        }

        Row {
            height: parent.height
            spacing: 5
            // the page, longer than what is seen of it
            Rectangle {
                height: parent.height
                width: height * 0.86
                radius: 6
                color: Qt.alpha(picture.look.text, 0.06)
                border.color: picture.line
                border.width: 1.5
                Item {
                    anchors.fill: parent
                    anchors.margins: 3
                    clip: true
                    Column {
                        x: 5
                        y: -18 + (picture.natural ? 1 : -1) * 22 * (picture.way - 0.5)
                        spacing: 6
                        Repeater {
                            model: [0.7, 0.9, 0.5, 0.85, 0.65, 0.9, 0.45, 0.8, 0.7]
                            delegate: Rectangle {
                                required property real modelData
                                required property int index
                                width: modelData * 40
                                height: 5
                                radius: 2.5
                                color: index === 4 ? picture.mark : picture.line
                            }
                        }
                    }
                }
            }
            Arrow { up: !picture.natural; anchors.verticalCenter: parent.verticalCenter }
        }
    }
}
