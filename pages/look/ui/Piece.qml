/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// One part of the look: what it is, the one in use, and the page that changes it

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

QQC2.AbstractButton {
    id: piece
    property string glyph
    property string value
    property color tint
    Layout.fillWidth: true
    Layout.preferredWidth: 1
    implicitHeight: 56
    leftPadding: 10
    rightPadding: 10
    hoverEnabled: true
    Accessible.name: text + ": " + value
    Keys.onReturnPressed: click()
    Keys.onEnterPressed: click()

    Look { id: look; around: piece }

    background: Rectangle {
        radius: 12
        color: piece.hovered || piece.down ? Qt.alpha(look.dark ? "white" : look.accent, look.dark ? 0.13 : 0.10) : look.controlColor
        border.width: piece.visualFocus ? 2 : 1
        border.color: piece.visualFocus ? look.accent : look.veil
    }
    contentItem: RowLayout {
        spacing: 11
        Tile { size: 34; icon: piece.glyph; tint: piece.tint }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            QQC2.Label { Layout.fillWidth: true; text: piece.text; elide: Text.ElideRight }
            Hint { text: piece.value; wrapMode: Text.NoWrap; elide: Text.ElideRight }
        }
        Kirigami.Icon { implicitWidth: 16; implicitHeight: 16; source: "go-next-symbolic"; isMask: true; color: look.hint }
    }
}
