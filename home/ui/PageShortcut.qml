/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A page at hand: its glyph, its name and how it is set now. "framed": with a ground of its own, as an answer of the search

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

QQC2.AbstractButton {
    id: shortcut
    required property var page
    property string name
    property string value
    property string glyph
    property color tint
    property bool framed
    readonly property var look: page.paint

    Layout.fillWidth: true
    Layout.preferredWidth: 1
    implicitHeight: Math.max(framed ? 58 : 48, row.implicitHeight + 10)
    leftPadding: 12
    rightPadding: 14
    hoverEnabled: true
    Accessible.name: name
    Accessible.description: value
    Keys.onReturnPressed: click()
    Keys.onEnterPressed: click()
    background: Rectangle {
        radius: 15
        color: shortcut.hovered || shortcut.down ? shortcut.look.hover : shortcut.framed ? shortcut.look.panel : "transparent"
        border.width: shortcut.framed ? 1 : 0
        border.color: shortcut.hovered ? Qt.alpha(shortcut.look.link, 0.45) : shortcut.look.edge
        FocusRing { shown: shortcut.visualFocus; around: 15; gap: 0 }
    }
    contentItem: RowLayout {
        id: row
        spacing: 12
        HomeTile { size: 34; icon: shortcut.glyph; tint: shortcut.tint }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            QQC2.Label { Layout.fillWidth: true; text: shortcut.name; color: shortcut.look.ink; textFormat: Text.PlainText; font.weight: Font.DemiBold; elide: Text.ElideRight; wrapMode: shortcut.framed ? Text.Wrap : Text.NoWrap; maximumLineCount: 2 }
            QQC2.Label { Layout.fillWidth: true; visible: text.length > 0; text: shortcut.value; textFormat: Text.PlainText; font: shortcut.look.small; color: shortcut.look.soft; elide: Text.ElideRight }
        }
        Chevron { visible: !shortcut.framed; color: shortcut.look.soft; back: shortcut.mirrored }
    }
}
