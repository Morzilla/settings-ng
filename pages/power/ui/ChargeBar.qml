/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// How full a battery is, as a bar, with a mark where charging stops

import QtQuick

Item {
    id: bar
    required property NgPage page
    property int percent
    property color tint
    // (0: no mark)
    property int mark: 0
    property int thickness: 10
    implicitHeight: thickness
    Accessible.ignored: true

    Rectangle {
        id: ground
        anchors.verticalCenter: parent.verticalCenter
        width: parent.width
        height: bar.thickness
        radius: height / 2
        color: bar.page.look.veil
        Rectangle {
            width: bar.percent > 0 ? Math.max(height, Math.round(parent.width * bar.percent / 100)) : 0
            height: parent.height
            radius: height / 2
            color: bar.tint
            Behavior on width { NumberAnimation { duration: 250; easing.type: Easing.OutCubic } }
        }
    }
    Rectangle {
        visible: bar.mark > 0 && bar.mark < 100
        x: Math.round(parent.width * bar.mark / 100) - 1
        anchors.verticalCenter: parent.verticalCenter
        width: 3
        height: parent.height + 6
        radius: 1.5
        color: bar.page.look.text
    }
}
