/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// What can happen in a corner, all in sight, each with its sign: as the chips of the other pages, in columns. The arrows go
// from one to the other, Space or Enter chooses; Tab goes past them.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

GridLayout {
    id: grid
    required property NgPage page
    property string name
    // as maps: "id", "text", "off" (there, but not to be chosen now)
    property var options: []
    property string value
    property bool locked
    signal picked(string id)
    readonly property int current: options.findIndex(one => one.id === value)
    property Item holder

    Layout.fillWidth: true
    columns: width < page.line * 16.5 ? 1 : 2
    columnSpacing: 6
    rowSpacing: 6
    uniformCellWidths: true
    Accessible.role: Accessible.Grouping
    Accessible.name: name
    Tones { id: look; around: grid.page }

    Repeater {
        id: all
        model: grid.options.length
        delegate: QQC2.AbstractButton {
            id: chip
            required property int index
            readonly property var its: grid.options[index] ?? {}
            readonly property bool chosen: index === grid.current
            readonly property bool faded: !enabled && !chosen
            function go(by) {
                let next = index + by;
                while (grid.options[next]?.off) {
                    next += by;
                }
                all.itemAt(next)?.forceActiveFocus(Qt.TabFocusReason);
            }
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            implicitHeight: Math.max(36, contentItem.implicitHeight + 14)
            leftPadding: 10
            rightPadding: 10
            enabled: !grid.locked && !its.off
            hoverEnabled: true
            text: its.text ?? ""
            activeFocusOnTab: grid.holder ? grid.holder === chip : index === Math.max(0, grid.current)
            onActiveFocusChanged: grid.holder = activeFocus ? chip : grid.holder === chip ? null : grid.holder
            Accessible.role: Accessible.RadioButton
            Accessible.name: grid.name + ": " + text
            // (see PictureSwitch)
            checkable: true
            checked: chosen
            Keys.onRightPressed: go(1)
            Keys.onLeftPressed: go(-1)
            Keys.onDownPressed: go(grid.columns)
            Keys.onUpPressed: go(-grid.columns)
            Keys.onReturnPressed: click()
            Keys.onEnterPressed: click()
            onClicked: {
                checked = Qt.binding(() => chosen);
                if (!chosen) {
                    grid.picked(its.id);
                }
            }

            background: Rectangle {
                radius: 10
                color: chip.chosen ? Qt.alpha(look.edge, look.dark ? 0.26 : 0.18) : chip.hovered || chip.down ? Qt.alpha(look.dark ? "white" : look.accent, look.dark ? 0.15 : 0.10) : look.controlColor
                border.width: chip.chosen ? 2 : 1
                border.color: chip.chosen ? look.edge : look.veil
                opacity: chip.faded ? 0.45 : 1
                Ring { visible: chip.visualFocus; ink: look.text }
            }
            contentItem: RowLayout {
                spacing: 8
                Glyph { action: chip.its.id ?? "none"; color: chip.chosen ? look.text : look.hint; opacity: chip.faded ? 0.6 : 1 }
                QQC2.Label {
                    Layout.fillWidth: true
                    text: chip.text
                    color: chip.faded ? look.hint : look.text
                    opacity: chip.faded && !grid.locked ? 0.75 : 1
                    font.weight: chip.chosen ? Font.DemiBold : Font.Normal
                    wrapMode: Text.Wrap
                }
            }
        }
    }
}
