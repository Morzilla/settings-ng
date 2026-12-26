/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The desk: the screens that show something of their own, as large as they are for the pointer and where it finds them. One
// is taken with the pointer, or moved with Shift and the arrows from one place that is possible to the next.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Item {
    id: desk
    required property var page
    readonly property var shown: kcm.screens.filter(one => one.on && one.copyOf.length === 0)
    // the one that is being moved (the others stay as they are meanwhile), and where it is
    property string carried
    property point spot
    readonly property bool moving: carried.length > 0
    // (it was unplugged)
    onShownChanged: if (moving && !shown.some(one => one.name === carried)) carried = ""
    // some are so small that only their number is on them
    readonly property bool nameless: {
        for (let i = 0; i < all.count; ++i) {
            if (all.itemAt(i)?.nameless) {
                return true;
            }
        }
        return false;
    }
    property rect around: Qt.rect(0, 0, 1, 1)
    readonly property rect bounds: {
        let left = 0, top = 0, right = 1, bottom = 1;
        shown.forEach((one, i) => {
            left = i ? Math.min(left, one.x) : one.x;
            top = i ? Math.min(top, one.y) : one.y;
            right = i ? Math.max(right, one.x + one.width) : one.x + one.width;
            bottom = i ? Math.max(bottom, one.y + one.height) : one.y + one.height;
        });
        return Qt.rect(left, top, right - left, bottom - top);
    }
    onBoundsChanged: if (!moving) around = bounds
    onMovingChanged: if (!moving) around = bounds
    // (some room around, to take one to the other side)
    readonly property real room: shown.length > 1 ? 0.78 : 0.96
    readonly property real tallest: Kirigami.Units.gridUnit * (shown.length > 1 ? 14 : 9)
    readonly property real unit: Math.min(width * room / around.width, tallest * (shown.length > 1 ? 0.8 : 0.96) / around.height)
    readonly property real startX: (width - around.width * unit) / 2 - around.x * unit
    readonly property real startY: (height - around.height * unit) / 2 - around.y * unit

    Layout.fillWidth: true
    implicitHeight: Math.min(tallest, around.height * unit / (shown.length > 1 ? 0.8 : 0.96))
    Accessible.role: Accessible.Grouping
    Accessible.name: page.t("Your screens as they stand", "I tuoi schermi come stanno sulla scrivania")

    // to the next one, from the left to the right
    function go(by) {
        const inTurn = [];
        for (let i = 0; i < all.count; ++i) {
            inTurn.push(all.itemAt(i));
        }
        inTurn.sort((one, other) => one.x - other.x || one.y - other.y);
        inTurn[inTurn.findIndex(one => one.activeFocus) + by]?.forceActiveFocus(Qt.TabFocusReason);
    }
    readonly property bool withKeys: {
        for (let i = 0; i < all.count; ++i) {
            if (all.itemAt(i)?.visualFocus) {
                return true;
            }
        }
        return false;
    }

    Tones { id: look; around: desk.page }

    // where it would go
    Rectangle {
        id: ghost
        property point spot
        property real wide
        property real high
        visible: desk.moving
        x: desk.startX + spot.x * desk.unit
        y: desk.startY + spot.y * desk.unit
        width: wide * desk.unit
        height: high * desk.unit
        radius: 9
        color: Qt.alpha(look.edge, 0.16)
        border.width: 2
        border.color: look.edge
    }

    Repeater {
        id: all
        model: desk.shown.length
        delegate: QQC2.AbstractButton {
            id: screen
            required property int index
            readonly property var its: desk.shown[index] ?? ({ x: 0, y: 0, width: 1, height: 1, copies: [], name: "", number: 0, rotation: 1, sizes: [] })
            readonly property bool chosen: its.name === kcm.chosen
            readonly property bool held: desk.moving && desk.carried === its.name
            readonly property string title: desk.page.titleOf(its)
            readonly property bool numbered: kcm.screens.length > 1
            // (name and number do not both fit)
            readonly property bool nameless: numbered && (height < words.implicitHeight + badge.height + 26 || width < 84)

            z: held ? 3 : chosen ? 2 : 1
            x: held ? desk.spot.x : desk.startX + its.x * desk.unit
            y: held ? desk.spot.y : desk.startY + its.y * desk.unit
            width: its.width * desk.unit
            height: its.height * desk.unit
            opacity: held ? 0.82 : 1
            padding: 0
            hoverEnabled: true
            Behavior on x { enabled: !screen.held && desk.page.settled; NumberAnimation { duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic } }
            Behavior on y { enabled: !screen.held && desk.page.settled; NumberAnimation { duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic } }

            text: title
            Accessible.role: Accessible.RadioButton
            Accessible.name: desk.page.t("Screen %1: %2", "Schermo %1: %2").arg(its.number).arg(title)
            Accessible.description: (its.main ? desk.page.t("The main one. ", "Il principale. ") : "")
                + (desk.shown.length > 1 ? desk.page.t("Shift and the arrows move it beside the others.", "Maiusc e le frecce lo spostano accanto agli altri.") : "")
            Accessible.checkable: true
            Accessible.checked: chosen
            onClicked: kcm.choose(its.name)
            Keys.onReturnPressed: click()
            Keys.onEnterPressed: click()
            Keys.onPressed: event => {
                const way = { [Qt.Key_Left]: [-1, 0], [Qt.Key_Right]: [1, 0], [Qt.Key_Up]: [0, -1], [Qt.Key_Down]: [0, 1] }[event.key];
                if (way && desk.shown.length > 1) {
                    if (event.modifiers & Qt.ShiftModifier) {
                        kcm.choose(its.name);
                        kcm.step(its.name, way[0], way[1]);
                    } else {
                        desk.go(way[0] + way[1]);
                    }
                    event.accepted = true;
                }
            }

            background: ScreenFace {
                dark: look.dark
                panel: screen.its.main ?? false
                Rectangle { anchors.fill: parent; color: "white"; opacity: screen.hovered && !screen.chosen ? 0.08 : 0 }
            }
            // (what is chosen, and where the keyboard is)
            Rectangle {
                visible: screen.chosen && desk.shown.length > 1 || screen.visualFocus
                anchors.fill: parent
                anchors.margins: -2
                radius: 10
                color: "transparent"
                border.width: 3
                border.color: screen.chosen ? look.edge : Qt.alpha(look.text, 0.7)
                Rectangle {
                    visible: screen.visualFocus && screen.chosen
                    anchors.fill: parent
                    anchors.margins: -3
                    radius: parent.radius + 3
                    color: "transparent"
                    border.color: Qt.alpha(look.text, 0.8)
                }
            }
            contentItem: Item {
                Badge {
                    id: badge
                    visible: screen.numbered
                    x: screen.nameless ? (parent.width - width) / 2 : 10
                    y: screen.nameless ? (parent.height - height) / 2 : 10
                    number: screen.its.number
                }
                ColumnLayout {
                    id: words
                    x: 10
                    // (in the middle, if that is clear of the number)
                    y: Math.max((parent.height - height) / 2, screen.numbered ? badge.height + 14 : 0)
                    width: parent.width - 20
                    spacing: 0
                    opacity: screen.nameless ? 0 : 1
                    QQC2.Label {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        text: screen.title
                        textFormat: Text.PlainText
                        font.weight: Font.DemiBold
                        color: look.dark ? "white" : "#1d2740"
                        wrapMode: Text.Wrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                    }
                    QQC2.Label {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        visible: text.length > 0 && screen.height > 110
                        text: screen.its.copies.length > 0 ? desk.page.t("the same on %1", "lo stesso su %1").arg(screen.its.copies.map(name => desk.page.numberOf(name)).join(", "))
                                                           : screen.its.main && kcm.screens.length > 1 ? desk.page.t("main screen", "principale") : ""
                        font: Kirigami.Theme.smallFont
                        color: look.dark ? "#e0ffffff" : "#d91d2740"
                        elide: Text.ElideRight
                    }
                }
            }

            MouseArea {
                anchors.fill: parent
                enabled: desk.shown.length > 1
                preventStealing: true
                cursorShape: screen.held ? Qt.ClosedHandCursor : enabled ? Qt.OpenHandCursor : Qt.ArrowCursor
                property point from
                property string grabbed
                function aim() {
                    // (a line of the others pulls it when it is about ten dots away)
                    ghost.spot = kcm.landing(desk.carried, (desk.spot.x - desk.startX) / desk.unit, (desk.spot.y - desk.startY) / desk.unit, 10 / desk.unit);
                }
                onPressed: mouse => {
                    from = Qt.point(mouse.x, mouse.y);
                    grabbed = screen.its.name;
                    screen.forceActiveFocus(Qt.MouseFocusReason);
                    kcm.choose(screen.its.name);
                }
                onPositionChanged: mouse => {
                    // (it was unplugged, and this may be another one now)
                    if (screen.its.name !== grabbed || !screen.held && Math.abs(mouse.x - from.x) + Math.abs(mouse.y - from.y) < Qt.styleHints.startDragDistance) {
                        return;
                    }
                    const at = mapToItem(desk, mouse.x, mouse.y);
                    desk.spot = Qt.point(at.x - from.x, at.y - from.y);
                    if (!screen.held) {
                        ghost.wide = screen.its.width;
                        ghost.high = screen.its.height;
                        desk.carried = grabbed;
                    }
                    aim();
                }
                onReleased: {
                    if (screen.held) {
                        kcm.place(grabbed, ghost.spot);
                        desk.carried = "";
                    }
                }
                onCanceled: desk.carried = ""
            }
        }
    }
}
