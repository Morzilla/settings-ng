/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A button of the home: frosted, or, if it is the one that puts something right ("go"), with the program's colours

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

QQC2.AbstractButton {
    id: button
    required property var page
    property bool go
    property string glyph
    readonly property var look: page.paint

    implicitHeight: Math.max(32, words.implicitHeight + 12)
    implicitWidth: row.implicitWidth + 28
    leftPadding: 14
    rightPadding: 14
    hoverEnabled: true
    opacity: enabled ? 1 : 0.55
    Accessible.name: text
    Keys.onReturnPressed: click()
    Keys.onEnterPressed: click()

    background: Item {
        Glow {
            anchors.fill: parent
            visible: button.go
            radius: height / 2
            from: button.look.goFrom
            to: button.look.goTo
            border.color: button.hovered ? button.look.link : button.look.goEdge
        }
        Rectangle {
            anchors.fill: parent
            visible: !button.go
            radius: height / 2
            color: button.look.hover
            border.color: button.hovered ? Qt.alpha(button.look.link, 0.6) : button.look.line
        }
        Rectangle { // (pressed)
            anchors.fill: parent
            visible: button.down
            radius: height / 2
            color: Qt.alpha(button.look.text, 0.08)
        }
        FocusRing { shown: button.visualFocus; around: button.height / 2 }
    }
    contentItem: RowLayout {
        id: row
        spacing: 7
        Kirigami.Icon { visible: button.glyph.length > 0; implicitWidth: 14; implicitHeight: 14; source: button.glyph; isMask: true; color: button.look.ink }
        QQC2.Label {
            id: words
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            text: button.text
            textFormat: Text.PlainText
            color: button.look.ink
            font.weight: button.go ? Font.DemiBold : Font.Normal
            elide: Text.ElideRight
        }
    }
}
