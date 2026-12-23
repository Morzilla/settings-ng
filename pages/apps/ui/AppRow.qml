/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// One of the apps to choose among: its icon, its name, a line about it, the one in use marked

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

QQC2.AbstractButton {
    id: row
    // something never disabled: a disabled item's own colours are too faint to read on a dark card
    required property NgPage page
    property string note
    property string symbol
    property bool chosen
    property bool locked

    implicitHeight: Math.max(50, inner.implicitHeight + 14)
    leftPadding: 12
    rightPadding: 12
    hoverEnabled: true
    enabled: !locked
    Accessible.role: Accessible.RadioButton
    Accessible.name: text
    Accessible.description: note
    Accessible.checkable: true
    Accessible.checked: chosen
    Keys.onReturnPressed: click()
    Keys.onEnterPressed: click()

    Tones { id: look; around: row.page }

    background: Rectangle {
        radius: 10
        color: row.chosen ? Qt.alpha(look.edge, look.dark ? 0.22 : 0.15) : row.hovered || row.down ? Qt.alpha(look.dark ? "white" : look.accent, look.dark ? 0.15 : 0.10) : look.controlColor
        border.width: row.chosen ? 2 : 1
        border.color: row.chosen ? look.edge : look.veil
        opacity: row.locked && !row.chosen ? 0.45 : 1
        // (where the keyboard is: a ring around, not to be taken for the edge of the chosen one)
        Rectangle {
            visible: row.visualFocus
            anchors.fill: parent
            anchors.margins: -3
            radius: parent.radius + 3
            color: "transparent"
            border.width: 1
            border.color: Qt.alpha(look.text, 0.7)
        }
    }
    contentItem: RowLayout {
        id: inner
        spacing: 12
        Kirigami.Icon { implicitWidth: 32; implicitHeight: 32; source: row.symbol; fallback: "application-x-executable" }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            QQC2.Label {
                Layout.fillWidth: true
                text: row.text
                textFormat: Text.PlainText
                elide: Text.ElideRight
                color: row.locked && !row.chosen ? look.hint : look.text
                font.weight: row.chosen ? Font.DemiBold : Font.Normal
                QQC2.ToolTip.text: text
                QQC2.ToolTip.visible: truncated && row.hovered
                QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
            }
            Hint { visible: text.length > 0; text: row.note; color: look.hint }
        }
        Kirigami.Icon { visible: row.chosen; implicitWidth: 18; implicitHeight: 18; source: "checkmark-symbolic"; isMask: true; color: look.edge }
    }
}
