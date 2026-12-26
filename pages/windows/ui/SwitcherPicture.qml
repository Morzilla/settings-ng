/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// What appears while one holds Alt and presses Tab, for each of KDE's lists; one of somebody else's is only a list

import QtQuick

MiniScreen {
    id: picture
    property string layout
    readonly property var tints: ["#3f8fd9", "#d9772f", "#2f9e6a", "#c2509a", "#8583a8"]
    readonly property color ground: look.dark ? "#2b2d38" : "#f3f1fa"
    readonly property color mark: Qt.alpha(look.edge, look.dark ? 0.42 : 0.30)

    component Board: Rectangle {
        radius: 4 * picture.unit
        color: picture.ground
        border.color: Qt.alpha(picture.look.text, 0.22)
    }
    component Mark: Rectangle {
        radius: 2.5 * picture.unit
        color: picture.mark
        border.color: picture.look.edge
    }

    // small windows, in rows
    Board {
        visible: picture.layout === "thumbnail_grid"
        anchors.centerIn: parent
        width: 72 * picture.unit
        height: 44 * picture.unit
        Repeater {
            model: picture.layout === "thumbnail_grid" ? 6 : 0
            Item {
                required property int index
                x: (3 + (index % 3) * 22.5) * picture.unit
                y: (3 + Math.floor(index / 3) * 19.5) * picture.unit
                width: 21 * picture.unit
                height: 18 * picture.unit
                Mark { visible: parent.index === 1; anchors.fill: parent }
                MiniWindow { screen: picture; lines: false; tint: picture.tints[parent.index % 5]; anchors.fill: parent; anchors.margins: 2.5 * picture.unit }
            }
        }
    }
    // large icons in a row
    Board {
        visible: picture.layout === "big_icons"
        anchors.centerIn: parent
        width: 78 * picture.unit
        height: 29 * picture.unit
        Mark { x: 21.5 * picture.unit; y: 3 * picture.unit; width: 18 * picture.unit; height: width }
        Repeater {
            model: picture.layout === "big_icons" ? 4 : 0
            Rectangle {
                required property int index
                x: (6 + index * 18) * picture.unit
                y: 6 * picture.unit
                width: 12 * picture.unit
                height: width
                radius: 3.5 * picture.unit
                color: picture.tints[index]
            }
        }
        Rectangle { anchors.horizontalCenter: parent.horizontalCenter; y: 23.5 * picture.unit; width: 26 * picture.unit; height: 2.5 * picture.unit; radius: height / 2; color: Qt.alpha(picture.look.text, 0.45) }
    }
    // a list: icon and name
    Board {
        id: list
        readonly property bool shown: !["thumbnail_grid", "big_icons", "sidebar", "coverswitch", "flipswitch"].includes(picture.layout)
        visible: shown
        anchors.centerIn: parent
        width: 58 * picture.unit
        height: 43 * picture.unit
        Mark { x: 2.5 * picture.unit; y: 12.2 * picture.unit; width: parent.width - 5 * picture.unit; height: 9.4 * picture.unit }
        Repeater {
            model: list.shown ? 4 : 0
            Row {
                required property int index
                x: 6 * picture.unit
                y: (4 + index * 9.8) * picture.unit
                spacing: 4 * picture.unit
                Rectangle { width: 6 * picture.unit; height: width; radius: 2 * picture.unit; color: picture.tints[parent.index] }
                Rectangle { anchors.verticalCenter: parent.verticalCenter; width: [28, 34, 22, 30][parent.index] * picture.unit; height: 2.5 * picture.unit; radius: height / 2; color: Qt.alpha(picture.look.text, 0.45) }
            }
        }
    }
    // down the side of the screen
    Board {
        visible: picture.layout === "sidebar"
        radius: 0
        topLeftRadius: picture.radius
        bottomLeftRadius: picture.radius
        width: 30 * picture.unit
        height: parent.height
        Mark { x: 2.5 * picture.unit; y: 21 * picture.unit; width: parent.width - 5 * picture.unit; height: 18 * picture.unit }
        Repeater {
            model: picture.layout === "sidebar" ? 3 : 0
            MiniWindow { required property int index; screen: picture; lines: false; tint: picture.tints[index]; x: 5 * picture.unit; y: (4.5 + index * 19) * picture.unit; width: 20 * picture.unit; height: 13 * picture.unit }
        }
    }
    // one in front, the others turned at its sides
    Item {
        visible: picture.layout === "coverswitch"
        anchors.fill: parent
        Repeater {
            model: picture.layout === "coverswitch" ? [-2, 2, -1, 1, 0] : []
            MiniWindow {
                id: cover
                required property int modelData
                screen: picture
                lines: modelData === 0
                tint: picture.tints[modelData + 2]
                width: 36 * picture.unit
                height: 28 * picture.unit
                x: (picture.width - width) / 2 + modelData * 19 * picture.unit
                y: (15 - (modelData === 0 ? 1 : 0)) * picture.unit
                border.width: modelData === 0 ? 1.5 : 1
                border.color: modelData === 0 ? picture.look.edge : Qt.alpha(picture.look.text, 0.22)
                transform: Rotation { origin.x: cover.width / 2; origin.y: cover.height / 2; axis { x: 0; y: 1; z: 0 } angle: cover.modelData === 0 ? 0 : cover.modelData < 0 ? 58 : -58 }
            }
        }
    }
    // one behind the other
    Item {
        visible: picture.layout === "flipswitch"
        anchors.fill: parent
        Repeater {
            model: picture.layout === "flipswitch" ? 4 : 0
            MiniWindow {
                required property int index
                screen: picture
                lines: index === 3
                tint: picture.tints[3 - index]
                width: (34 + index * 3) * picture.unit
                height: (25 + index * 2.5) * picture.unit
                x: picture.width / 2 + (-34 + index * 11) * picture.unit
                y: (6 + index * 5) * picture.unit
                border.width: index === 3 ? 1.5 : 1
                border.color: index === 3 ? picture.look.edge : Qt.alpha(picture.look.text, 0.22)
            }
        }
    }
}
