/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The number pad as it moves the pointer

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

GridLayout {
    id: pad
    required property var page
    // (an arrow that points up, turned; the 5 clicks)
    readonly property var turns: [-45, 0, 45, -90, NaN, 90, -135, 180, 135]
    Layout.fillWidth: true
    columns: page.narrow ? 1 : 2
    columnSpacing: 18
    rowSpacing: 12

    Grid {
        columns: 3
        spacing: 5
        Accessible.role: Accessible.Graphic
        Accessible.name: pad.page.t("The number pad: the keys around the 5 move the pointer, each in its direction; the 5 clicks", "Il tastierino numerico: i tasti attorno al 5 muovono il puntatore, ognuno nel suo verso; il 5 fa clic")
        Repeater {
            model: 9
            Rectangle {
                id: key
                required property int index
                readonly property bool middle: index === 4
                width: Math.max(38, digit.implicitHeight * 1.9)
                height: width
                radius: 9
                color: middle ? Qt.alpha(look.edge, look.dark ? 0.28 : 0.18) : pad.page.look.controlColor
                border.color: middle ? look.edge : Qt.alpha(look.text, 0.22)
                QQC2.Label {
                    id: digit
                    anchors.centerIn: parent
                    visible: key.middle
                    text: "5"
                    font.weight: Font.DemiBold
                    Accessible.ignored: true
                }
                Kirigami.Icon {
                    anchors.centerIn: parent
                    visible: !key.middle
                    width: Math.round(key.width * 0.5)
                    height: width
                    source: Qt.resolvedUrl("glyphs/arrow.svg")
                    isMask: true
                    color: look.text
                    rotation: key.middle ? 0 : pad.turns[key.index]
                }
            }
        }
    }
    ColumnLayout {
        Layout.fillWidth: true
        spacing: 6
        QQC2.Label { Layout.fillWidth: true; wrapMode: Text.Wrap; text: pad.page.t("The keys around the 5 move the pointer, the 5 clicks.", "I tasti attorno al 5 muovono il puntatore, il 5 fa clic.") }
        Hint { color: pad.page.look.hint; text: pad.page.t("Which button the 5 presses: “/” the left one, “*” the middle one, “-” the right one.", "Quale tasto del mouse preme il 5: «/» il sinistro, «*» il centrale, «-» il destro.") }
        Hint { color: pad.page.look.hint; text: pad.page.t("It takes a keyboard with the number pad.", "Serve una tastiera con il tastierino numerico.") }
    }
    readonly property var look: pad.page.look
}
