/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The screen in small, with the six places where a notification can show up: one clicks the place. The panel is drawn where
// it is, with the notifications' icon in it. The arrows go from one place to the next.

import QtQuick
import QtQuick.Controls as QQC2

Rectangle {
    id: screen
    required property NgPage page
    // see NotifySettings::Place
    property int value
    property var panel: ({})
    property bool locked
    signal picked(int value)

    readonly property bool bar: panel.edge !== undefined
    readonly property bool upright: panel.edge === "left" || panel.edge === "right"
    // where "near the icon" is: as Plasma places it
    readonly property int near: !bar ? 6 : upright ? (panel.edge === "left" ? (panel.end ? 4 : 1) : (panel.end ? 6 : 3))
                                           : (panel.edge === "top" ? (panel.end ? 3 : 1) : (panel.end ? 6 : 4))
    readonly property int shown: value > 0 ? value : near
    readonly property var names: [page.t("Near the icon", "Vicino all'icona"), page.t("At the top left", "In alto a sinistra"), page.t("At the top", "In alto al centro"), page.t("At the top right", "In alto a destra"),
                                  page.t("At the bottom left", "In basso a sinistra"), page.t("At the bottom", "In basso al centro"), page.t("At the bottom right", "In basso a destra")]
    property Item holder

    implicitWidth: 264
    implicitHeight: 160
    radius: 12
    color: look.dark ? Qt.rgba(1, 1, 1, 0.06) : Qt.rgba(1, 1, 1, 0.30)
    border.width: 2
    border.color: Qt.alpha(look.text, look.dark ? 0.30 : 0.26)
    Accessible.role: Accessible.Grouping
    Accessible.name: page.t("Where they show up", "Dove compaiono")

    Tones { id: look; around: screen.page }

    // the panel, and in it the icon
    Rectangle {
        id: strip
        visible: screen.bar
        readonly property int thick: 10
        x: screen.panel.edge === "right" ? parent.width - thick - 6 : 6
        y: screen.panel.edge === "bottom" ? parent.height - thick - 6 : 6
        width: screen.upright ? thick : parent.width - 12
        height: screen.upright ? parent.height - 12 : thick
        radius: 5
        color: look.veil
        Rectangle {
            readonly property real along: screen.panel.end ? 0.86 : 0.14
            x: screen.upright ? 2 : Math.round((parent.width - width) * along)
            y: screen.upright ? Math.round((parent.height - height) * along) : 2
            width: 6
            height: 6
            radius: 3
            color: screen.value === 0 ? look.edge : Qt.alpha(look.text, 0.45)
        }
    }

    Item {
        id: free
        anchors.fill: parent
        anchors.margins: 12
        anchors.topMargin: screen.panel.edge === "top" ? 24 : 12
        anchors.bottomMargin: screen.panel.edge === "bottom" ? 24 : 12
        anchors.leftMargin: screen.panel.edge === "left" ? 24 : 12
        anchors.rightMargin: screen.panel.edge === "right" ? 24 : 12
        Repeater {
            id: places
            model: 6
            delegate: QQC2.AbstractButton {
                id: place
                required property int index
                readonly property int its: index + 1
                readonly property bool chosen: screen.value === its
                readonly property bool lit: screen.shown === its
                // (where "near the icon" leads, which is not a choice of this place)
                readonly property bool led: lit && !chosen
                function go(by) {
                    places.itemAt(index + by)?.forceActiveFocus(Qt.TabFocusReason);
                }
                width: Math.floor((free.width - 16) / 3)
                height: 36
                x: (index % 3) * (width + 8)
                y: index < 3 ? 0 : free.height - height
                enabled: !screen.locked
                hoverEnabled: true
                activeFocusOnTab: screen.holder ? screen.holder === place : index === screen.shown - 1
                text: screen.names[its]
                Accessible.role: Accessible.RadioButton
                Accessible.checkable: true
                Accessible.checked: chosen
                Accessible.name: text
                Accessible.description: led ? screen.page.t("They show up here now, near the icon", "Compaiono qui adesso, vicino all'icona") : ""
                onActiveFocusChanged: screen.holder = activeFocus ? place : screen.holder === place ? null : screen.holder
                Keys.onRightPressed: go(1)
                Keys.onLeftPressed: go(-1)
                Keys.onDownPressed: go(3)
                Keys.onUpPressed: go(-3)
                Keys.onReturnPressed: click()
                Keys.onEnterPressed: click()
                onClicked: if (!chosen) screen.picked(its)
                QQC2.ToolTip.text: text
                QQC2.ToolTip.visible: hovered
                QQC2.ToolTip.delay: 600

                background: Rectangle {
                    radius: 7
                    color: place.chosen ? Qt.alpha(look.edge, look.dark ? 0.34 : 0.24) : place.hovered || place.down ? Qt.alpha(look.dark ? "white" : look.accent, look.dark ? 0.16 : 0.12) : look.controlColor
                    border.width: place.chosen ? 2 : 1
                    border.color: place.chosen ? look.edge : Qt.alpha(look.text, 0.20)
                    opacity: screen.locked && !place.lit ? 0.45 : 1
                    Rectangle {
                        visible: place.visualFocus
                        anchors.fill: parent
                        anchors.margins: -3
                        radius: parent.radius + 3
                        color: "transparent"
                        border.width: 1
                        border.color: Qt.alpha(look.text, 0.7)
                    }
                }
                // a notification: its icon and two lines
                contentItem: Item {
                    opacity: place.lit ? 1 : screen.locked ? 0.16 : 0.35
                    Rectangle { x: 6; anchors.verticalCenter: parent.verticalCenter; width: 12; height: 12; radius: 4; color: place.lit ? look.edge : look.text }
                    Rectangle { x: 24; y: parent.height / 2 - 6; width: parent.width - 32; height: 4; radius: 2; color: look.text }
                    Rectangle { x: 24; y: parent.height / 2 + 2; width: (parent.width - 32) * 0.6; height: 4; radius: 2; color: Qt.alpha(look.text, 0.55) }
                }
            }
        }
    }
}
