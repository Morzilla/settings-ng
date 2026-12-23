/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// What is on another page: a few words and the link that goes there

import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

RowLayout {
    id: row
    property alias hint: words.text
    property alias text: link.text
    property alias hintColor: words.color
    // the name for who hears it, if the text alone does not say whose it is
    property string spoken: link.text
    // the link keeps its place when the keyboard is on it, which makes it bold and wider
    property bool steady
    signal clicked()
    Layout.fillWidth: true
    spacing: 12
    Hint { id: words }
    Kirigami.LinkButton {
        id: link
        Layout.minimumWidth: row.steady ? Math.ceil(bold.advanceWidth) + 1 : -1
        horizontalAlignment: row.steady ? Text.AlignRight : undefined
        activeFocusOnTab: true
        Accessible.name: row.spoken
        Accessible.description: words.text
        onClicked: row.clicked()
        TextMetrics { id: bold; text: link.text; font.family: link.font.family; font.pointSize: link.font.pointSize; font.bold: true }
    }
}
