/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// One of a few things to choose among: a picture, a name, the chosen one marked. The arrows go to the next one.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

QQC2.AbstractButton {
    id: choice
    default property alias picture: frame.data
    property string note
    property bool chosen
    // something never disabled: a disabled item's own colours are too faint to read on a dark card
    required property Item around
    property bool busy
    property bool dimmed
    // what it opens is open below
    property bool open
    // where the arrows go, if not simply to the next one: (1 or -1) => ...
    property var step
    // height for width, of the picture
    property real ratio: 0.5625

    Layout.fillWidth: true
    Layout.fillHeight: true
    Layout.preferredWidth: 1
    padding: 6
    bottomPadding: 3
    hoverEnabled: true
    Accessible.role: Accessible.RadioButton
    Accessible.name: text
    Accessible.description: note
    Accessible.checkable: true
    Accessible.checked: chosen
    Keys.onRightPressed: step ? step(1) : nextItemInFocusChain(true)?.forceActiveFocus(Qt.TabFocusReason)
    Keys.onLeftPressed: step ? step(-1) : nextItemInFocusChain(false)?.forceActiveFocus(Qt.BacktabFocusReason)
    Keys.onReturnPressed: click()
    Keys.onEnterPressed: click()

    Tones { id: look; around: choice.around }

    background: Rectangle {
        radius: 12
        color: choice.chosen || choice.hovered || choice.down || choice.open ? Qt.alpha(look.dark ? "white" : look.accent, look.dark ? 0.13 : 0.10) : look.controlColor
        border.width: choice.chosen || choice.visualFocus || choice.open ? 2 : 1
        border.color: choice.chosen ? look.edge : choice.visualFocus ? Qt.alpha(look.text, 0.7) : choice.open ? Qt.alpha(look.text, 0.38) : look.veil
        // (the keyboard on the chosen one: a ring around its own)
        Rectangle {
            visible: choice.visualFocus && choice.chosen
            anchors.fill: parent
            anchors.margins: -3
            radius: parent.radius + 3
            color: "transparent"
            border.width: 1
            border.color: Qt.alpha(look.text, 0.7)
        }
    }
    contentItem: ColumnLayout {
        spacing: 7
        Item {
            id: frame
            Layout.fillWidth: true
            implicitHeight: Math.round(width * choice.ratio)
            opacity: choice.dimmed ? 0.45 : 1
        }
        RowLayout {
            Layout.leftMargin: 4
            Layout.rightMargin: 4
            spacing: 6
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                QQC2.Label {
                    Layout.fillWidth: true
                    text: choice.text
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    color: look.text
                    font.weight: choice.chosen ? Font.DemiBold : Font.Normal
                    QQC2.ToolTip.text: text
                    QQC2.ToolTip.visible: truncated && choice.hovered
                    QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
                }
                Hint { visible: text.length > 0; text: choice.note; color: look.hint; wrapMode: Text.NoWrap; elide: Text.ElideRight }
            }
            QQC2.BusyIndicator { visible: choice.busy; running: visible; implicitWidth: 18; implicitHeight: 18 }
            Kirigami.Icon {
                visible: choice.chosen && !choice.busy
                implicitWidth: 18
                implicitHeight: 18
                source: "checkmark-symbolic"
                isMask: true
                color: look.edge
            }
        }
        Item { Layout.fillHeight: true }
    }
}
