/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A quiet clock face, for the eye alone: the figures beside it say the same

import QtQuick

Item {
    id: dial
    required property NgPage page
    readonly property var now: kcm.now
    readonly property color ink: page.look.text
    implicitWidth: 132
    implicitHeight: 132
    Accessible.ignored: true

    readonly property var tones: dial.page.look

    Rectangle {
        anchors.fill: parent
        radius: width / 2
        color: dial.page.look.controlColor
        border.color: dial.page.look.veil
        border.width: 1
    }
    Repeater {
        model: 12
        Item {
            required property int index
            anchors.fill: parent
            rotation: index * 30
            Rectangle {
                anchors.horizontalCenter: parent.horizontalCenter
                y: 9
                width: parent.index % 3 === 0 ? 3 : 2
                height: parent.index % 3 === 0 ? 9 : 5
                radius: width / 2
                antialiasing: true
                color: Qt.alpha(dial.ink, parent.index % 3 === 0 ? 0.65 : 0.35)
            }
        }
    }
    component Hand: Rectangle {
        property real tail: 0
        antialiasing: true
        radius: width / 2
        x: (dial.width - width) / 2
        y: dial.height / 2 - height + tail
    }
    Hand { id: hours; width: 5; height: 36; color: dial.ink; transform: Rotation { origin.x: hours.width / 2; origin.y: hours.height; angle: (dial.now.hour % 12) * 30 + dial.now.minute / 2 } }
    Hand { id: minutes; width: 4; height: 50; color: dial.ink; transform: Rotation { origin.x: minutes.width / 2; origin.y: minutes.height; angle: dial.now.minute * 6 } }
    Hand { id: seconds; width: 2; height: 64; tail: 12; color: tones.edge; transform: Rotation { origin.x: seconds.width / 2; origin.y: seconds.height - seconds.tail; angle: dial.now.second * 6 } }
    Rectangle { anchors.centerIn: parent; width: 9; height: 9; radius: 4.5; color: tones.edge }
}
