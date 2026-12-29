/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A few keys and what they do; more than one set of them, one below the other

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

RowLayout {
    id: line
    required property NgPage page
    property var names: []
    property var sets: names.length > 0 ? [names] : []
    property alias text: words.text
    visible: sets.length > 0
    Layout.fillWidth: true
    spacing: 12
    ColumnLayout {
        spacing: 6
        Repeater {
            model: line.sets
            delegate: KeyCaps { required property var modelData; page: line.page; names: modelData }
        }
    }
    QQC2.Label { id: words; Layout.fillWidth: true; wrapMode: Text.Wrap; textFormat: Text.PlainText }
}
