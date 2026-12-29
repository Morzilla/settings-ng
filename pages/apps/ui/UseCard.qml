/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// What one uses an app for, and the app in use for it, large. A click opens what can be chosen, below.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

QQC2.AbstractButton {
    id: card
    required property NgPage page
    // what it is for
    property string purpose
    property string symbol
    property string note
    // the note says that something is not as one may think
    property bool notable
    property bool none
    property bool open
    // (for who does not see the arrow)
    readonly property string whatNext: open ? page.t("Open below", "Aperto qui sotto") : none ? page.t("Get one", "Trovane una") : page.t("Choose another app", "Scegli un'altra app")

    padding: 14
    hoverEnabled: true
    Accessible.role: Accessible.Button
    Accessible.name: purpose + ": " + text
    Accessible.description: (note.length > 0 ? note + ". " : "") + whatNext
    Keys.onReturnPressed: click()
    Keys.onEnterPressed: click()

    readonly property var look: card.page.look

    background: Rectangle {
        radius: 14
        color: card.open || card.hovered || card.down ? Qt.alpha(look.dark ? "white" : look.accent, look.dark ? 0.14 : 0.12) : look.cardColor
        border.width: card.open ? 2 : 1
        border.color: card.open ? look.edge : look.cardEdge
        Rectangle {
            visible: card.visualFocus
            anchors.fill: parent
            anchors.margins: -3
            radius: parent.radius + 3
            color: "transparent"
            border.width: 1
            border.color: Qt.alpha(look.text, 0.7)
        }
    }
    contentItem: ColumnLayout {
        spacing: 0
        RowLayout {
            spacing: 8
            Kirigami.Icon {
                implicitWidth: 48
                implicitHeight: 48
                source: card.symbol
                fallback: "application-x-executable"
                opacity: card.none ? 0.55 : 1
            }
            Item { Layout.fillWidth: true }
            Kirigami.Icon {
                Layout.alignment: Qt.AlignTop
                implicitWidth: 16
                implicitHeight: 16
                source: card.open ? "arrow-up-symbolic" : "arrow-down-symbolic"
                isMask: true
                color: look.hint
            }
        }
        ColumnLayout {
            Layout.topMargin: 10
            spacing: 1
            Hint { text: card.purpose; color: look.hint; wrapMode: Text.NoWrap; elide: Text.ElideRight }
            QQC2.Label {
                Layout.fillWidth: true
                text: card.text
                textFormat: Text.PlainText
                color: look.text
                font.weight: Font.DemiBold
                elide: Text.ElideRight
                QQC2.ToolTip.text: text
                QQC2.ToolTip.visible: truncated && card.hovered
                QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
            }
            RowLayout {
                visible: card.note.length > 0
                spacing: 6
                Rectangle { visible: card.notable; implicitWidth: 6; implicitHeight: 6; radius: 3; color: look.warning }
                Hint { text: card.note; color: look.hint; wrapMode: Text.NoWrap; elide: Text.ElideRight }
            }
        }
        Item { Layout.fillHeight: true }
    }
}
