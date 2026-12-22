/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Nothing to show, and why: a glyph, a sentence, a line more, and (optional) the button that helps

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

ColumnLayout {
    id: empty
    default property alias actions: buttons.data
    property string icon
    property string text
    property string hint
    property bool busy
    Layout.fillWidth: true
    Layout.topMargin: 14
    Layout.bottomMargin: 14
    spacing: 8

    Look { id: look; around: empty }
    Rectangle {
        Layout.alignment: Qt.AlignHCenter
        implicitWidth: 54
        implicitHeight: 54
        radius: 27
        color: look.veil
        Kirigami.Icon {
            visible: !empty.busy
            anchors.centerIn: parent
            width: 26
            height: 26
            source: empty.icon
            isMask: true
            color: look.hint
        }
        QQC2.BusyIndicator { anchors.centerIn: parent; width: 32; height: 32; visible: empty.busy; running: visible }
    }
    QQC2.Label {
        Layout.fillWidth: true
        horizontalAlignment: Text.AlignHCenter
        text: empty.text
        font.weight: Font.DemiBold
        wrapMode: Text.Wrap
    }
    Hint {
        visible: text.length > 0
        horizontalAlignment: Text.AlignHCenter
        text: empty.hint
        font: Kirigami.Theme.defaultFont
    }
    RowLayout {
        id: buttons
        visible: children.length > 0
        Layout.alignment: Qt.AlignHCenter
        Layout.topMargin: 4
        spacing: 8
    }
}
