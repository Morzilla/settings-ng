/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A card of the glass, its content in a column

import QtQuick
import QtQuick.Layouts

Rectangle {
    id: card
    required property var page
    default property alias content: column.data

    Layout.fillWidth: true
    implicitHeight: column.implicitHeight + 28
    radius: 14
    color: page?.cardColor ?? "transparent"
    border.color: page?.cardEdge ?? "transparent"
    ColumnLayout {
        id: column
        anchors.fill: parent
        anchors.margins: 14
        spacing: 10
    }
}
