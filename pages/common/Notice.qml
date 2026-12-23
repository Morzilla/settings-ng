/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Something to know, inside a card: a tinted strip with a glyph, the words and (optional) what to do about it

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Rectangle {
    id: notice
    default property alias actions: buttons.data
    property string text
    // the same for who hears it, if the text changes by itself (a countdown)
    property string spoken: text
    property string icon: "dialog-warning-symbolic"
    property color tint: look.warning
    // what to do about it goes under the words
    property bool stacked
    Layout.fillWidth: true
    implicitHeight: row.implicitHeight + 20
    radius: 10
    color: Qt.alpha(tint, look.dark ? 0.16 : 0.12)
    border.color: Qt.alpha(tint, 0.35)
    Accessible.role: Accessible.AlertMessage
    Accessible.name: spoken

    Look { id: look; around: notice }
    GridLayout {
        id: row
        columns: notice.stacked ? 2 : 3
        anchors.fill: parent
        anchors.topMargin: 10
        anchors.bottomMargin: 10
        anchors.leftMargin: 12
        anchors.rightMargin: 10
        columnSpacing: 10
        rowSpacing: 10
        Kirigami.Icon { implicitWidth: 18; implicitHeight: 18; source: notice.icon; isMask: true; color: notice.tint }
        QQC2.Label { Layout.fillWidth: true; text: notice.text; wrapMode: Text.Wrap; textFormat: Text.PlainText }
        RowLayout { id: buttons; Layout.row: notice.stacked ? 1 : 0; Layout.column: notice.stacked ? 1 : 2; spacing: 8 }
    }
}
