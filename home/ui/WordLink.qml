/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Words that go somewhere; "more": with the arrow of what goes on elsewhere

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

QQC2.AbstractButton {
    id: link
    required property var page
    property bool more
    readonly property var look: page.paint

    padding: 2
    leftPadding: 0
    rightPadding: 0
    hoverEnabled: true
    Accessible.role: Accessible.Link
    Accessible.name: text
    Accessible.onPressAction: click()
    Keys.onReturnPressed: click()
    Keys.onEnterPressed: click()
    HoverHandler { cursorShape: Qt.PointingHandCursor }

    background: Item { FocusRing { shown: link.visualFocus; around: 5; gap: 1 } }
    contentItem: RowLayout {
        spacing: 5
        QQC2.Label {
            Layout.fillWidth: true
            text: link.text
            textFormat: Text.PlainText
            color: link.look.link
            font.underline: link.hovered
            elide: Text.ElideRight
        }
        Chevron { visible: link.more; implicitWidth: 12; implicitHeight: 12; color: link.look.link; back: link.mirrored }
    }
}
