/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A card of the glass: a title, what it is about, and its rows. "corner" is for one control at the right of the title.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Rectangle {
    id: card

    default property alias content: inner.data
    property alias corner: cornerRow.data
    property string title
    property string subtitle
    property alias spacing: inner.spacing

    Layout.fillWidth: true
    implicitWidth: inner.implicitWidth + 32
    implicitHeight: inner.implicitHeight + 32
    radius: 14
    color: look.cardColor
    border.color: look.cardEdge
    Accessible.role: Accessible.Grouping
    Accessible.name: title

    Look { id: look; around: card }

    ColumnLayout {
        id: inner
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12
        RowLayout {
            visible: card.title.length > 0
            spacing: 10
            QQC2.Label { text: card.title; font.weight: Font.DemiBold; textFormat: Text.PlainText }
            Hint { text: card.subtitle; font: Kirigami.Theme.defaultFont; wrapMode: Text.NoWrap; elide: Text.ElideRight }
            RowLayout { id: cornerRow; spacing: 8 }
        }
    }
}
