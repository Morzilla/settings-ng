/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A window taken by its title to an edge of the screen, and what becomes of it there. Still, it shows where one is about to
// let go; it moves for a while when "playing"

import QtQuick
import org.kde.kirigami as Kirigami

MiniScreen {
    id: picture
    // to the top, or to a side
    property bool side
    property bool on
    property bool playing
    // 0: taken; 1: at the edge
    property real way: 1
    // it has taken its new place
    property real settled: 0
    readonly property real atX: side ? width * 0.02 : width * 0.31
    readonly property real atY: side ? height * 0.27 : height * 0.03
    readonly property real edge: 2.5 * unit

    SequentialAnimation {
        running: picture.playing && picture.visible && Kirigami.Units.longDuration > 1
        loops: 3
        onRunningChanged: if (!running) { picture.way = 1; picture.settled = 0; }
        PropertyAction { target: picture; property: "settled"; value: 0 }
        PropertyAction { target: picture; property: "way"; value: 0 }
        PauseAnimation { duration: 250 }
        NumberAnimation { target: picture; property: "way"; to: 1; duration: 700; easing.type: Easing.InOutQuad }
        PauseAnimation { duration: 500 }
        NumberAnimation { target: picture; property: "settled"; to: picture.on ? 1 : 0; duration: 220; easing.type: Easing.OutCubic }
        PauseAnimation { duration: 1100 }
    }

    // where it would go
    Rectangle {
        visible: picture.on
        opacity: picture.way >= 1 ? 1 : 0
        x: picture.edge
        y: picture.edge
        width: (picture.side ? parent.width / 2 : parent.width) - 2 * picture.edge
        height: parent.height - 2 * picture.edge
        radius: 4 * picture.unit
        color: Qt.alpha(picture.look.edge, 0.24)
        border.width: 1.5
        border.color: picture.look.edge
        Behavior on opacity { NumberAnimation { duration: 120 } }
    }
    MiniWindow {
        id: pane
        screen: picture
        tint: picture.side ? "#d9772f" : "#3f8fd9"
        function between(from, to) { return from + (to - from) * picture.settled; }
        x: between(picture.width * 0.36 + (picture.atX - picture.width * 0.36) * picture.way, picture.edge)
        y: between(picture.height * 0.34 + (picture.atY - picture.height * 0.34) * picture.way, picture.edge)
        width: between(picture.width * 0.38, (picture.side ? picture.width / 2 : picture.width) - 2 * picture.edge)
        height: between(picture.height * 0.46, picture.height - 2 * picture.edge)
    }
    Arrow {
        look: picture.look
        size: 14 * picture.unit
        opacity: 1 - picture.settled
        x: pane.x + pane.width * (picture.side ? 0.16 : 0.5)
        y: pane.y + 5 * picture.unit
    }
}
