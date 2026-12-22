/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A battery in one line: whose it is, and how full

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

RowLayout {
    id: small
    required property NgPage page
    property string icon
    property string name
    property alias text: words.text
    // (below 0: only the level is known, in words)
    property int percent
    property string level
    property color tint
    Layout.fillWidth: true
    spacing: 12
    Accessible.role: Accessible.StaticText
    Accessible.name: name + ", " + amount.text + (text.length > 0 ? ", " + text : "")
    Kirigami.Icon { implicitWidth: 20; implicitHeight: 20; source: small.icon; isMask: true; color: small.page.look.hint }
    ColumnLayout {
        Layout.fillWidth: true
        spacing: 0
        QQC2.Label { Layout.fillWidth: true; text: small.name; textFormat: Text.PlainText; elide: Text.ElideRight }
        Hint { id: words; visible: text.length > 0 }
    }
    ChargeBar {
        visible: small.percent >= 0
        implicitWidth: 90
        thickness: 6
        page: small.page
        percent: small.percent
        tint: small.tint
    }
    QQC2.Label {
        id: amount
        Layout.preferredWidth: small.percent >= 0 ? 44 : -1
        horizontalAlignment: Text.AlignRight
        text: small.percent >= 0 ? small.page.percent(small.percent) : small.level
        color: small.page.look.text
    }
}
