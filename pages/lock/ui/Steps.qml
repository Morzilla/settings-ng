/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// What happens to who leaves the computer, one thing after the other: a glyph, what it is, when

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

RowLayout {
    id: steps
    required property NgPage page
    // { glyph, tint, text, when }
    property var list: []
    Layout.fillWidth: true
    spacing: 0
    uniformCellSizes: true
    // (only the box: its labels are read)
    Accessible.ignored: true

    Repeater {
        model: steps.list.length
        delegate: Item {
            id: step
            required property int index
            readonly property var its: steps.list[index] ?? {}
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignTop
            implicitHeight: inside.implicitHeight
            // the line from the one before
            Rectangle {
                visible: step.index > 0
                x: -step.width / 2 + tile.width / 2 + 10
                width: step.width - tile.width - 20
                y: tile.height / 2 - 1
                height: 2
                radius: 1
                color: steps.page.look.veil
            }
            ColumnLayout {
                id: inside
                width: parent.width
                spacing: 1
                Tile {
                    id: tile
                    Layout.alignment: Qt.AlignHCenter
                    Layout.bottomMargin: 5
                    size: 36
                    icon: Qt.resolvedUrl("glyphs/" + (step.its.glyph ?? "lock") + ".svg")
                    tint: step.its.tint ?? "transparent"
                    lit: step.its.tint !== undefined
                }
                QQC2.Label {
                    Layout.fillWidth: true
                    Layout.leftMargin: 4
                    Layout.rightMargin: 4
                    horizontalAlignment: Text.AlignHCenter
                    text: step.its.text ?? ""
                    wrapMode: Text.Wrap
                }
                Hint { Layout.leftMargin: 4; Layout.rightMargin: 4; horizontalAlignment: Text.AlignHCenter; text: step.its.when ?? "" }
            }
        }
    }
}
