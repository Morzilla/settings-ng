/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The screen in small, with its corners and its edges: one picks one to say what happens there. The arrows go round it.

import QtQuick
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami

MiniScreen {
    id: map
    required property NgPage page
    // for each place, as KWin counts them: from the top, clockwise
    property var corners: []
    property var names: []
    property var words: action => action
    property int picked
    signal asked(int place)

    // (round the screen from the top left)
    readonly property var order: [7, 0, 1, 2, 3, 4, 5, 6]
    property Item holder

    around: page
    implicitWidth: 264
    implicitHeight: 158
    radius: 12
    border.width: 2
    border.color: Qt.alpha(look.text, look.dark ? 0.30 : 0.26)
    Accessible.role: Accessible.Grouping
    Accessible.name: page.t("The screen, with its corners and edges", "Lo schermo, con gli angoli e i bordi")

    Repeater {
        id: all
        model: 8
        delegate: QQC2.AbstractButton {
            id: spot
            required property int index
            readonly property int place: map.order[index]
            readonly property var its: map.corners[place] ?? {}
            readonly property bool used: (its.action ?? "none") !== "none"
            readonly property bool chosen: map.picked === place
            readonly property bool corner: place % 2 === 1
            readonly property bool upright: place === 2 || place === 6
            function go(by) {
                all.itemAt((index + by + 8) % 8)?.forceActiveFocus(Qt.TabFocusReason);
            }
            width: corner ? 46 : upright ? 26 : 64
            height: corner ? 40 : upright ? 46 : 26
            x: place === 0 || place === 4 ? (map.width - width) / 2 : place >= 5 ? 6 : map.width - width - 6
            y: upright ? (map.height - height) / 2 : place === 7 || place <= 1 ? 6 : map.height - height - 6
            padding: 0
            hoverEnabled: true
            text: map.names[place] ?? ""
            activeFocusOnTab: map.holder ? map.holder === spot : chosen
            onActiveFocusChanged: map.holder = activeFocus ? spot : map.holder === spot ? null : map.holder
            Accessible.role: Accessible.RadioButton
            // (see PictureSwitch)
            checkable: true
            checked: chosen
            Accessible.name: text
            Accessible.description: map.words(its.action ?? "none")
            Keys.onRightPressed: go(1)
            Keys.onDownPressed: go(1)
            Keys.onLeftPressed: go(-1)
            Keys.onUpPressed: go(-1)
            Keys.onReturnPressed: click()
            Keys.onEnterPressed: click()
            onClicked: {
                map.asked(place);
                checked = Qt.binding(() => chosen);
            }
            QQC2.ToolTip.text: text + ": " + map.words(its.action ?? "none")
            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.delay: 600

            background: Rectangle {
                radius: 8
                color: spot.used ? Qt.alpha(map.look.edge, map.look.dark ? 0.34 : 0.24) : spot.hovered || spot.down ? Qt.alpha(map.look.dark ? "white" : map.look.accent, map.look.dark ? 0.18 : 0.14) : map.look.controlColor
                border.width: spot.chosen ? 2 : 1
                border.color: spot.chosen ? map.look.edge : Qt.alpha(map.look.text, 0.20)
                Ring { visible: spot.visualFocus; ink: map.look.text }
            }
            contentItem: Item {
                Glyph { visible: spot.used; anchors.centerIn: parent; width: spot.corner ? 20 : 16; height: width; action: spot.its.action ?? "none"; color: map.look.text }
            }
        }
    }
}
