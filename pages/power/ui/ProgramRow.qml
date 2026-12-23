/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A program, its own icon, and what it is doing

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

RowLayout {
    id: row
    property string icon
    property string name
    property alias text: words.text
    Layout.fillWidth: true
    spacing: 12
    Kirigami.Icon {
        implicitWidth: 26
        implicitHeight: 26
        source: row.icon || "application-x-executable"
        fallback: "application-x-executable"
    }
    ColumnLayout {
        Layout.fillWidth: true
        spacing: 1
        QQC2.Label { Layout.fillWidth: true; text: row.name; textFormat: Text.PlainText; elide: Text.ElideRight }
        Hint { id: words; visible: text.length > 0; maximumLineCount: 2; elide: Text.ElideRight }
    }
}
