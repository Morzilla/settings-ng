/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A few keys and what they do

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

RowLayout {
    id: line
    required property NgPage page
    property var names: []
    property alias text: words.text
    visible: names.length > 0
    Layout.fillWidth: true
    spacing: 12
    KeyCaps { page: line.page; names: line.names }
    QQC2.Label { id: words; Layout.fillWidth: true; wrapMode: Text.Wrap; textFormat: Text.PlainText }
}
