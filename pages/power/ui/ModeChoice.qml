/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// One of the modes: a glyph, a name, a few words; the one in use is marked. The arrows go to the one beside it, and no further.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

QQC2.AbstractButton {
    id: choice
    required property NgPage page
    property string note
    property color tint
    property string glyph
    property bool chosen
    property bool busy
    // it cannot be had now, and "note" says so: not disabled, or it would be too faint to read and the keyboard would skip it
    property bool barred
    readonly property Look look: page.look

    Layout.fillWidth: true
    Layout.fillHeight: true
    Layout.preferredWidth: 1
    padding: 12
    hoverEnabled: true
    Accessible.role: Accessible.RadioButton
    Accessible.name: text
    Accessible.description: note
    Accessible.checkable: true
    Accessible.checked: chosen
    signal stepped(int by)
    Keys.onRightPressed: stepped(1)
    Keys.onLeftPressed: stepped(-1)
    Keys.onReturnPressed: click()
    Keys.onEnterPressed: click()

    background: Rectangle {
        radius: 12
        color: choice.chosen || !choice.barred && (choice.hovered || choice.down) ? Qt.alpha(choice.look.dark ? "white" : choice.look.accent, choice.look.dark ? 0.13 : 0.10) : choice.look.controlColor
        border.width: choice.chosen ? 2 : 1
        border.color: choice.chosen ? choice.look.accent : choice.look.veil
        // (where the keyboard is: a ring around, not to be taken for the edge of the chosen one)
        Rectangle {
            visible: choice.visualFocus
            anchors.fill: parent
            anchors.margins: -3
            radius: parent.radius + 3
            color: "transparent"
            border.width: 1
            border.color: Qt.alpha(choice.look.text, 0.7)
        }
    }
    contentItem: ColumnLayout {
        spacing: 8
        RowLayout {
            spacing: 6
            Tile { size: 32; icon: choice.glyph; tint: choice.tint; lit: !choice.barred }
            Item { Layout.fillWidth: true }
            QQC2.BusyIndicator { visible: choice.busy; running: visible; implicitWidth: 18; implicitHeight: 18 }
            Kirigami.Icon {
                visible: choice.chosen && !choice.busy
                implicitWidth: 18
                implicitHeight: 18
                source: "checkmark-symbolic"
                isMask: true
                color: choice.look.accent
            }
        }
        ColumnLayout {
            spacing: 1
            QQC2.Label {
                Layout.fillWidth: true
                text: choice.text
                elide: Text.ElideRight
                color: choice.barred ? choice.look.hint : choice.look.text
                font.weight: choice.chosen ? Font.DemiBold : Font.Normal
            }
            Hint { text: choice.note; color: choice.look.hint }
        }
        Item { Layout.fillHeight: true }
    }
}
