/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// One value out of a few, all in sight: a chip for each, as many to a row as there is room for. The arrows go from one to
// the other, Space or Enter chooses; Tab goes past them.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

ColumnLayout {
    id: chips
    required property NgPage page
    property string name
    // { value, text, spoken, off (there, but not to be chosen now) }
    property var options: []
    property int value
    property bool locked
    property alias note: words.text
    property alias noteColor: words.color
    // the name in sight, not only for who hears it
    property bool titled: true
    signal picked(int value)

    Layout.fillWidth: true
    spacing: 8

    readonly property int current: options.findIndex(option => option.value === value)
    // (the one the keyboard is on)
    property Item holder
    // with other options the chips are made anew: if the keyboard was on one of them, it goes to the chosen one
    property bool bereft
    property bool ringed
    function giveBack() {
        const heir = bereft ? all.itemAt(Math.max(0, current)) : null;
        bereft = false;
        heir?.forceActiveFocus(ringed ? Qt.TabFocusReason : Qt.OtherFocusReason);
    }

    // (all on one line, in even rows if they do not fit)
    FontMetrics { id: letters; font: Kirigami.Theme.defaultFont }
    readonly property real widest: letters.font, Math.ceil(Math.max(...options.map(option => letters.advanceWidth(option.text)))) + 22
    readonly property int fit: Math.max(1, Math.floor((width + grid.columnSpacing) / (widest + grid.columnSpacing)))
    readonly property int rows: Math.ceil(options.length / fit)

    QQC2.Label { visible: chips.titled; Layout.fillWidth: true; text: chips.name; wrapMode: Text.Wrap }
    GridLayout {
        id: grid
        Layout.fillWidth: true
        columns: Math.ceil(chips.options.length / chips.rows)
        columnSpacing: 6
        rowSpacing: 6
        uniformCellWidths: true
        Accessible.role: Accessible.Grouping
        Accessible.name: chips.name
        Repeater {
            id: all
            model: chips.options.length
            onItemRemoved: (index, item) => {
                if (item.activeFocus) {
                    chips.bereft = true;
                    chips.ringed = item.visualFocus;
                    Qt.callLater(chips.giveBack);
                }
            }
            delegate: QQC2.AbstractButton {
                id: chip
                required property int index
                readonly property var option: chips.options[index] ?? {}
                readonly property bool chosen: index === chips.current
                function go(by) {
                    let next = index + by;
                    while (chips.options[next]?.off) {
                        next += by;
                    }
                    all.itemAt(next)?.forceActiveFocus(Qt.TabFocusReason);
                }
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                implicitHeight: Math.max(34, label.implicitHeight + 14)
                readonly property bool faded: (chips.locked || (option.off ?? false)) && !chosen
                enabled: !chips.locked && !(option.off ?? false)
                activeFocusOnTab: chips.holder ? chips.holder === chip : index === Math.max(0, chips.current)
                hoverEnabled: true
                text: option.text ?? ""
                Accessible.role: Accessible.RadioButton
                Accessible.name: chips.name + ": " + (option.spoken ?? text)
                Accessible.description: chosen ? words.text : ""
                Accessible.checkable: true
                Accessible.checked: chosen
                onActiveFocusChanged: chips.holder = activeFocus ? chip : chips.holder === chip ? null : chips.holder
                Keys.onRightPressed: go(1)
                Keys.onLeftPressed: go(-1)
                Keys.onDownPressed: go(grid.columns)
                Keys.onUpPressed: go(-grid.columns)
                Keys.onReturnPressed: click()
                Keys.onEnterPressed: click()
                onClicked: if (!chosen) chips.picked(option.value)

                background: Rectangle {
                    radius: 10
                    color: chip.chosen ? Qt.alpha(look.edge, look.dark ? 0.26 : 0.18) : chip.hovered || chip.down ? Qt.alpha(look.dark ? "white" : look.accent, look.dark ? 0.15 : 0.10) : look.controlColor
                    border.width: chip.chosen ? 2 : 1
                    border.color: chip.chosen ? look.edge : look.veil
                    opacity: chip.faded ? 0.45 : 1
                    // (where the keyboard is: a ring around, not to be taken for the edge of the chosen one)
                    Rectangle {
                        visible: chip.visualFocus
                        anchors.fill: parent
                        anchors.margins: -3
                        radius: parent.radius + 3
                        color: "transparent"
                        border.width: 1
                        border.color: Qt.alpha(look.text, 0.7)
                    }
                }
                contentItem: QQC2.Label {
                    id: label
                    text: chip.text
                    color: chip.faded ? look.hint : look.text
                    opacity: !chips.locked && chip.faded ? 0.75 : 1
                    font.weight: chip.chosen ? Font.DemiBold : Font.Normal
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }
    }
    Tones { id: look; around: chips.page }
    Hint { id: words; visible: text.length > 0 }
    Hint { visible: chips.locked; text: chips.page.t("Set by who manages this computer", "Fissato da chi gestisce questo computer") }
}
