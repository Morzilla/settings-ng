/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Something to turn on or off that a picture says better: the picture, its name, a switch. All of it can be pressed

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

QQC2.AbstractButton {
    id: tile
    default property alias picture: frame.data
    required property NgPage page
    property string hint
    property bool on
    property bool locked
    // it cannot be done here: why
    property string hindrance
    // the picture beside the words, for where there is little room across
    property bool flat
    // the picture is never higher
    property real most: 150
    readonly property bool lively: hovered || visualFocus
    signal turned(bool on)

    Layout.fillWidth: true
    Layout.fillHeight: true
    Layout.preferredWidth: 1
    padding: 6
    bottomPadding: 0
    hoverEnabled: true
    enabled: !locked && hindrance.length === 0
    Accessible.role: Accessible.CheckBox
    Accessible.name: text
    Accessible.description: note.text
    // (its own, not "Accessible.checked": the button writes over that one when who listens to the page comes in)
    checkable: true
    checked: on
    Keys.onReturnPressed: click()
    Keys.onEnterPressed: click()
    onClicked: {
        turned(!on);
        checked = Qt.binding(() => on);
    }
    readonly property var look: tile.page.look

    background: Rectangle {
        radius: 12
        color: tile.hovered || tile.down ? Qt.alpha(look.dark ? "white" : look.accent, look.dark ? 0.13 : 0.10) : look.controlColor
        border.color: look.veil
        Ring { visible: tile.visualFocus; ink: look.text }
    }
    contentItem: GridLayout {
        columns: tile.flat ? 2 : 1
        columnSpacing: 10
        rowSpacing: 8
        Item {
            id: frame
            Layout.fillWidth: !tile.flat
            Layout.preferredWidth: tile.flat ? 132 : -1
            Layout.bottomMargin: tile.flat ? 6 : 0
            implicitHeight: tile.flat ? 62 : Math.round(Math.min(width * 0.36, tile.most))
            opacity: tile.on ? 1 : 0.55
            // (as one picture: a window is not to be seen through the one in front)
            layer.enabled: !tile.on
        }
        RowLayout {
            Layout.alignment: tile.flat ? Qt.AlignVCenter : Qt.AlignTop
            Layout.leftMargin: tile.flat ? 0 : 4
            Layout.rightMargin: tile.flat ? 6 : 2
            Layout.bottomMargin: tile.flat ? 6 : 0
            spacing: 8
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                QQC2.Label { Layout.fillWidth: true; text: tile.text; color: look.text; wrapMode: Text.Wrap }
                Hint { id: note; visible: text.length > 0; color: look.hint; text: tile.locked ? tile.page.t("Set by who manages this computer", "Fissato da chi gestisce questo computer") : tile.hindrance || tile.hint }
            }
            // (the tile itself is what one presses)
            QQC2.Switch {
                // (beside its name, at the same height on every picture in the row)
                Layout.alignment: tile.flat ? Qt.AlignVCenter : Qt.AlignTop
                checked: tile.on
                enabled: tile.enabled
                focusPolicy: Qt.NoFocus
                activeFocusOnTab: false
                Accessible.ignored: true
                onToggled: {
                    tile.turned(checked);
                    checked = Qt.binding(() => tile.on);
                }
            }
        }
        Item { visible: !tile.flat; Layout.fillHeight: true }
    }
}
