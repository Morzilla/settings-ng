/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A line that opens what is under it

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

QQC2.AbstractButton {
    id: fold
    required property var page
    property string hint
    property bool open
    // (as the title of a card)
    property bool title
    signal toggledOpen(bool open)

    Layout.fillWidth: true
    Layout.leftMargin: -8
    Layout.rightMargin: -8
    Layout.topMargin: title ? -8 : 0
    Layout.bottomMargin: title && !open ? -8 : 0
    padding: 8
    hoverEnabled: true
    Accessible.role: Accessible.Button
    Accessible.name: text
    Accessible.description: [hint, open ? page.t("Open below", "Aperto qui sotto") : page.t("Closed", "Chiuso")].filter(one => one).join(". ")
    Keys.onReturnPressed: click()
    Keys.onEnterPressed: click()
    onClicked: toggledOpen(!open)

    background: Rectangle {
        radius: 10
        color: fold.hovered || fold.down ? Qt.alpha(fold.page.look.dark ? "white" : fold.page.look.accent, 0.08) : "transparent"
        border.width: fold.visualFocus ? 2 : 0
        border.color: Qt.alpha(fold.page.look.text, 0.7)
    }
    contentItem: RowLayout {
        spacing: 12
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 1
            QQC2.Label { Layout.fillWidth: true; text: fold.text; font.weight: fold.title ? Font.DemiBold : Font.Normal; color: fold.page.look.text; wrapMode: Text.Wrap }
            Hint { visible: text.length > 0; color: fold.page.look.hint; text: fold.hint }
        }
        Kirigami.Icon { implicitWidth: 16; implicitHeight: 16; source: fold.open ? "arrow-up-symbolic" : "arrow-down-symbolic"; isMask: true; color: fold.page.look.hint }
    }
}
