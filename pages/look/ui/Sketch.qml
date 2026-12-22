/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A desktop in small, drawn with a theme's own colours: for the choice of light and dark, and for a theme that brings no
// picture of itself

import QtQuick

Rectangle {
    id: sketch
    property var colours: ({})
    // the colour in use instead of the theme's own, if one was chosen
    property var accent: undefined
    readonly property color main: accent ?? colours.accent ?? "#7f8c9b"
    readonly property color sheet: colours.window ?? "#8a8f98"
    readonly property color ink: colours.text ?? "#ffffff"
    readonly property bool dark: 0.3 * sheet.r + 0.59 * sheet.g + 0.11 * sheet.b < 0.6
    readonly property real unit: height / 60

    radius: 8
    clip: true
    gradient: Gradient {
        orientation: Gradient.Horizontal
        GradientStop { position: 0; color: Qt.tint(sketch.dark ? Qt.darker(sketch.sheet, 1.35) : Qt.darker(sketch.sheet, 1.06), Qt.alpha(sketch.main, 0.42)) }
        GradientStop { position: 1; color: Qt.tint(sketch.dark ? Qt.darker(sketch.sheet, 1.5) : Qt.darker(sketch.sheet, 1.1), Qt.alpha(sketch.main, 0.14)) }
    }

    Rectangle {
        anchors.centerIn: parent
        width: parent.width * 0.74
        height: parent.height * 0.72
        radius: 3.5 * sketch.unit
        color: sketch.sheet
        border.color: Qt.alpha(sketch.ink, 0.16)

        Rectangle {
            id: side
            x: 3 * sketch.unit
            y: x
            width: parent.width * 0.27
            height: parent.height - 2 * y
            radius: 2 * sketch.unit
            color: Qt.alpha(sketch.ink, 0.07)
            Column {
                x: 3 * sketch.unit
                y: 5 * sketch.unit
                width: parent.width - 2 * x
                spacing: 3 * sketch.unit
                Repeater {
                    model: 4
                    Rectangle {
                        required property int index
                        width: parent.width * [1, 0.8, 0.9, 0.6][index]
                        height: 3.4 * sketch.unit
                        radius: height / 2
                        color: index === 0 ? sketch.main : Qt.alpha(sketch.ink, 0.28)
                    }
                }
            }
        }
        Column {
            x: side.width + 8 * sketch.unit
            y: 8 * sketch.unit
            width: parent.width - x - 6 * sketch.unit
            spacing: 4 * sketch.unit
            Rectangle { width: parent.width * 0.5; height: 4 * sketch.unit; radius: height / 2; color: Qt.alpha(sketch.ink, 0.75) }
            Rectangle {
                width: parent.width
                height: 12 * sketch.unit
                radius: 2.5 * sketch.unit
                color: sketch.colours.view ?? sketch.sheet
                border.color: Qt.alpha(sketch.ink, 0.12)
                Rectangle { x: 4 * sketch.unit; anchors.verticalCenter: parent.verticalCenter; width: parent.width * 0.6; height: 3 * sketch.unit; radius: height / 2; color: Qt.alpha(sketch.ink, 0.4) }
            }
            Row {
                anchors.right: parent.right
                spacing: 3 * sketch.unit
                Rectangle { width: 13 * sketch.unit; height: 6.5 * sketch.unit; radius: height / 2; color: sketch.colours.button ?? sketch.sheet; border.color: Qt.alpha(sketch.ink, 0.18) }
                Rectangle { width: 13 * sketch.unit; height: 6.5 * sketch.unit; radius: height / 2; color: sketch.main }
            }
        }
        Row {
            anchors.right: parent.right
            anchors.rightMargin: 4 * sketch.unit
            y: 3.5 * sketch.unit
            spacing: 2 * sketch.unit
            Repeater {
                model: 3
                Rectangle { width: 2.6 * sketch.unit; height: width; radius: width / 2; color: Qt.alpha(sketch.ink, 0.35) }
            }
        }
    }
}
