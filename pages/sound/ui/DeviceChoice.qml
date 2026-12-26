/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A device to choose: its tile, its name in full, the plug it uses. The only one there is, is chosen already.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

QQC2.AbstractButton {
    id: device
    required property var model
    required property var page
    property string fallbackIcon
    property color tint: "#d9772f"
    property bool alone
    readonly property bool chosen: device.model.Default ?? false
    readonly property string plug: {
        const pulse = device.model.PulseObject;
        const port = pulse && pulse.ports && pulse.activePortIndex >= 0 ? pulse.ports[pulse.activePortIndex] : null;
        return port && port.description !== text ? port.description : "";
    }

    text: device.model.Description ?? ""
    Layout.fillWidth: true
    Layout.fillHeight: true
    Layout.preferredWidth: 1
    padding: alone ? 0 : 12
    hoverEnabled: !alone
    activeFocusOnTab: !alone
    Accessible.role: alone ? Accessible.StaticText : Accessible.RadioButton
    Accessible.name: text
    Accessible.description: plug
    Accessible.checkable: !alone
    Accessible.checked: chosen
    Keys.onRightPressed: nextItemInFocusChain(true)?.forceActiveFocus(Qt.TabFocusReason)
    Keys.onLeftPressed: nextItemInFocusChain(false)?.forceActiveFocus(Qt.BacktabFocusReason)
    Keys.onReturnPressed: click()
    Keys.onEnterPressed: click()
    onClicked: if (!chosen) device.model.Default = true

    Tones { id: look; around: device.page }
    background: Rectangle {
        visible: !device.alone
        radius: 12
        color: device.chosen ? Qt.alpha(look.edge, look.dark ? 0.26 : 0.18) : device.hovered || device.down ? Qt.alpha(look.dark ? "white" : look.accent, look.dark ? 0.15 : 0.10) : look.controlColor
        border.width: device.chosen ? 2 : 1
        border.color: device.chosen ? look.edge : look.veil
        Rectangle {
            visible: device.visualFocus
            anchors.fill: parent
            anchors.margins: -3
            radius: parent.radius + 3
            color: "transparent"
            border.color: Qt.alpha(look.text, 0.7)
        }
    }
    contentItem: RowLayout {
        spacing: 12
        Tile { icon: device.model.IconName || device.fallbackIcon; tint: device.tint; lit: device.chosen || device.alone }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 1
            QQC2.Label {
                Layout.fillWidth: true
                text: device.text
                textFormat: Text.PlainText
                color: look.text
                font.weight: device.chosen && !device.alone ? Font.DemiBold : Font.Normal
                wrapMode: Text.Wrap
                maximumLineCount: 2
                elide: Text.ElideRight
                QQC2.ToolTip.text: text
                QQC2.ToolTip.visible: truncated && device.hovered
                QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
            }
            Hint { visible: text.length > 0; text: device.plug; color: look.hint; wrapMode: Text.NoWrap; elide: Text.ElideRight }
        }
        Kirigami.Icon { visible: device.chosen && !device.alone; implicitWidth: 18; implicitHeight: 18; source: "checkmark-symbolic"; isMask: true; color: look.edge }
    }
}
