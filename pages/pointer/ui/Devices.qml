/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The kinds of pointing device that are there, to say which one the card below is about: a tab for each

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

RowLayout {
    id: devices
    required property var page

    Layout.fillWidth: true
    spacing: 8
    Accessible.role: Accessible.PageTabList
    Accessible.name: page.t("Your devices", "I tuoi dispositivi")

    Repeater {
        id: all
        // (always the three of them: made anew at every change they would lose the keyboard)
        model: ["touchpad", "mouse", "stick"]
        delegate: QQC2.AbstractButton {
            id: tab
            required property string modelData
            required property int index
            readonly property var its: kcm[modelData]
            readonly property bool current: devices.page.current === modelData
            readonly property bool on: its.values.enabled ?? true
            readonly property var look: devices.page.look

            // (the focus first: the tab that has it cannot leave the way of the Tab key)
            function pick(reason) {
                forceActiveFocus(reason);
                devices.page.picked = modelData;
            }
            function go(way) {
                for (let i = index + way; i >= 0 && i < all.count; i += way) {
                    if (all.itemAt(i).visible) {
                        all.itemAt(i).pick(Qt.TabFocusReason);
                        return;
                    }
                }
            }

            visible: its.there ?? false
            text: devices.page.kindName(modelData)
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            padding: 10
            hoverEnabled: true
            // (as in any row of tabs: the keyboard stops at the open one, the arrows go to the others)
            activeFocusOnTab: current
            Accessible.role: Accessible.PageTab
            Accessible.name: text
            Accessible.description: state_.text
            Accessible.selected: current
            Keys.onRightPressed: go(1)
            Keys.onLeftPressed: go(-1)
            onClicked: pick(visualFocus ? Qt.TabFocusReason : Qt.MouseFocusReason)

            background: Rectangle {
                radius: 12
                color: tab.current || tab.hovered || tab.down ? Qt.alpha(tab.look.dark ? "white" : tab.look.accent, tab.look.dark ? 0.13 : 0.10) : tab.look.controlColor
                border.width: tab.current ? 2 : 1
                border.color: tab.current ? tab.look.accent : tab.look.veil
                Rectangle {
                    visible: tab.visualFocus
                    anchors.fill: parent
                    anchors.margins: -3
                    radius: parent.radius + 3
                    color: "transparent"
                    border.width: 1
                    border.color: Qt.alpha(tab.look.text, 0.7)
                }
            }
            contentItem: RowLayout {
                spacing: 10
                Tile { icon: devices.page.kindIcon(tab.modelData); tint: devices.page.kindTint(tab.modelData); lit: tab.on }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 1
                    QQC2.Label {
                        Layout.fillWidth: true
                        text: tab.text
                        elide: Text.ElideRight
                        font.weight: tab.current ? Font.DemiBold : Font.Normal
                        QQC2.ToolTip.text: text
                        QQC2.ToolTip.visible: truncated && tab.hovered
                        QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
                    }
                    Hint { id: state_; text: tab.on ? devices.page.t("On", "Acceso") : devices.page.t("Off", "Spento"); wrapMode: Text.NoWrap; elide: Text.ElideRight }
                }
            }
        }
    }
}
