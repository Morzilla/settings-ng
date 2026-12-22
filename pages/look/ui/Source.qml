/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Where the colour comes from, when it is not one's own: a dot of that colour, a name, a line about it

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

QQC2.AbstractButton {
    id: source
    property string note
    property color colour
    property bool chosen
    // it cannot be chosen (not only for the moment)
    property bool faded
    // something never disabled: a disabled item's own colours are too faint to read on a dark card
    required property Item around
    Layout.fillWidth: true
    Layout.preferredWidth: 1
    implicitHeight: 56
    leftPadding: 14
    rightPadding: 12
    hoverEnabled: true
    opacity: faded ? 0.65 : 1
    Accessible.role: Accessible.RadioButton
    Accessible.name: text
    Accessible.description: note
    Accessible.checkable: true
    Accessible.checked: chosen
    Keys.onRightPressed: nextItemInFocusChain(true)?.forceActiveFocus(Qt.TabFocusReason)
    Keys.onLeftPressed: nextItemInFocusChain(false)?.forceActiveFocus(Qt.BacktabFocusReason)
    Keys.onReturnPressed: click()
    Keys.onEnterPressed: click()

    Tones { id: look; around: source.around }

    background: Rectangle {
        radius: 12
        color: source.chosen || source.hovered || source.down ? Qt.alpha(look.dark ? "white" : look.accent, look.dark ? 0.13 : 0.10) : look.controlColor
        border.width: source.chosen || source.visualFocus ? 2 : 1
        border.color: source.chosen ? look.edge : source.visualFocus ? Qt.alpha(look.text, 0.7) : look.veil
    }
    contentItem: RowLayout {
        spacing: 12
        Rectangle { implicitWidth: 24; implicitHeight: 24; radius: 12; color: source.colour; border.color: Qt.alpha(look.text, 0.18) }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            QQC2.Label { Layout.fillWidth: true; text: source.text; elide: Text.ElideRight; color: look.text; font.weight: source.chosen ? Font.DemiBold : Font.Normal }
            Hint { text: source.note; color: look.hint; wrapMode: Text.NoWrap; elide: Text.ElideRight }
        }
        Kirigami.Icon { visible: source.chosen; implicitWidth: 18; implicitHeight: 18; source: "checkmark-symbolic"; isMask: true; color: look.edge }
    }
}
