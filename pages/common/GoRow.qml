/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Something that is on another page: the whole row goes there

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

QQC2.AbstractButton {
    id: row
    required property var page
    property string hint
    // its picture: one of the page's own (glyphs/…), or one of the icon theme's; without, that of the pages with more to set
    property string glyph
    property string symbol
    property color tint: "#3f8fd9"
    // the name of the page it opens
    property string where

    Layout.fillWidth: true
    // (as the rows above it: the ground of the row goes a little beyond its words)
    Layout.leftMargin: -8
    Layout.rightMargin: -8
    Layout.topMargin: -5
    Layout.bottomMargin: -5
    padding: 8
    topPadding: 5
    bottomPadding: 5
    hoverEnabled: true
    Accessible.role: Accessible.Link
    Accessible.name: text
    Accessible.description: hint
    Keys.onReturnPressed: click()
    Keys.onEnterPressed: click()

    background: Rectangle {
        radius: 10
        color: row.hovered || row.down ? row.page.look.veil : "transparent"
        border.width: row.visualFocus ? 2 : 0
        border.color: Qt.alpha(row.page.look.text, 0.7)
    }
    contentItem: RowLayout {
        spacing: 12
        Tile { icon: row.symbol || Qt.resolvedUrl(row.glyph ? "glyphs/" + row.glyph + ".svg" : "advanced.svg"); tint: row.tint; lit: false }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 1
            QQC2.Label { Layout.fillWidth: true; text: row.text; wrapMode: Text.Wrap; textFormat: Text.PlainText }
            Hint { color: row.page.look.hint; visible: text.length > 0; text: row.hint }
        }
        Hint { color: row.page.look.hint; visible: text.length > 0 && !row.page.narrow; Layout.fillWidth: false; text: row.where; wrapMode: Text.NoWrap }
        Kirigami.Icon { implicitWidth: 18; implicitHeight: 18; source: "go-next-symbolic"; isMask: true; color: row.page.look.hint }
    }
}
