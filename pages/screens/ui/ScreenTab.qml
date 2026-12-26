/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A screen in the row under the desk, that is there when some are not drawn: they are off, or show another's picture

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

QQC2.AbstractButton {
    id: tab
    required property var page
    property var its: ({})
    readonly property bool chosen: its.name === kcm.chosen
    // (two of the same model are told apart by their plug)
    readonly property string how: [its.twin ? page.apartOf(its) : "", page.stateOf(its)].filter(part => part).join(" · ")

    Layout.fillWidth: true
    Layout.preferredWidth: 1
    padding: 8
    leftPadding: 10
    rightPadding: 10
    hoverEnabled: true
    text: page.titleOf(its)
    Accessible.role: Accessible.RadioButton
    Accessible.name: page.t("Screen %1: %2", "Schermo %1: %2").arg(its.number ?? 0).arg(text)
    Accessible.description: how
    Accessible.checkable: true
    Accessible.checked: chosen
    Keys.onRightPressed: nextItemInFocusChain(true)?.forceActiveFocus(Qt.TabFocusReason)
    Keys.onLeftPressed: nextItemInFocusChain(false)?.forceActiveFocus(Qt.BacktabFocusReason)
    Keys.onReturnPressed: click()
    Keys.onEnterPressed: click()
    onClicked: kcm.choose(its.name)

    Tones { id: look; around: tab.page }
    background: Rectangle {
        radius: 10
        color: tab.chosen ? Qt.alpha(look.edge, look.dark ? 0.26 : 0.18) : tab.hovered || tab.down ? Qt.alpha(look.dark ? "white" : look.accent, look.dark ? 0.15 : 0.10) : look.controlColor
        border.width: tab.chosen ? 2 : 1
        border.color: tab.chosen ? look.edge : look.veil
        Rectangle {
            visible: tab.visualFocus
            anchors.fill: parent
            anchors.margins: -3
            radius: parent.radius + 3
            color: "transparent"
            border.color: Qt.alpha(look.text, 0.7)
        }
    }
    contentItem: RowLayout {
        spacing: 10
        Badge { number: tab.its.number ?? 0; lit: tab.its.on ?? false }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            QQC2.Label {
                Layout.fillWidth: true
                text: tab.page.nameOf(tab.its)
                textFormat: Text.PlainText
                color: look.text
                font.weight: tab.chosen ? Font.DemiBold : Font.Normal
                elide: Text.ElideRight
                QQC2.ToolTip.text: text
                QQC2.ToolTip.visible: truncated && tab.hovered
                QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
            }
            Hint { text: tab.how; color: look.hint; wrapMode: Text.NoWrap; elide: Text.ElideRight }
        }
    }
}
