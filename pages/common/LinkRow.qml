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
    signal clicked()
    Layout.fillWidth: true
    spacing: 12
    Hint { id: words }
    Kirigami.LinkButton {
        id: link
        activeFocusOnTab: true
        Accessible.name: text
        Accessible.description: words.text
        onClicked: row.clicked()
    }
}
