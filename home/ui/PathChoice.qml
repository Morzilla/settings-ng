/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A choice as a card: the accent's outline when it is the chosen one

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

QQC2.AbstractButton {
    id: choice
    required property var page
    property bool chosen

    Layout.fillWidth: true
    Layout.fillHeight: true
    Layout.preferredWidth: 1
    padding: 14
    hoverEnabled: true
    opacity: enabled ? 1 : 0.8
    Accessible.role: Accessible.RadioButton
    Accessible.name: text
    Accessible.checkable: true
    Accessible.checked: chosen
    background: Rectangle {
        radius: 14
        color: choice.chosen || choice.hovered ? Qt.rgba(1, 1, 1, choice.page?.dark ? 0.12 : 0.5) : choice.page?.cardColor ?? "transparent"
        border.width: choice.chosen ? 2 : 1
        border.color: choice.chosen ? (choice.page?.accent ?? "transparent") : choice.page?.cardEdge ?? "transparent"
        // (where the keyboard is: a thin ring inside, not to be taken for the chosen one)
        Rectangle {
            anchors.fill: parent
            anchors.margins: 4
            visible: choice.visualFocus
            radius: 10
            color: "transparent"
            border.color: choice.page?.accent ?? "transparent"
        }
    }
}
