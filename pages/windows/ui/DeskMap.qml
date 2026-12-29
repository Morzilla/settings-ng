/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The desktops as small screens, in the rows KWin has them in. One picks one, to change its name or take it away; the
// arrows go from one to the next.

import QtQuick
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami

Item {
    id: map
    required property NgPage page
    property var desktops: []
    property int rows: 1
    // the id of the one that is picked
    property string picked
    property bool locked
    signal asked(string id)

    readonly property int columns: Math.max(1, Math.ceil(desktops.length / Math.max(1, rows)))
    // (KWin may have more rows than it can fill)
    readonly property int filled: Math.ceil(desktops.length / columns)
    readonly property int gap: columns > 8 ? 5 : 10
    readonly property real tile: Math.max(20, Math.min(150, Math.floor((width - (columns - 1) * gap) / columns)))
    // (too narrow for a name: it is told over it, and below when it is picked)
    readonly property bool named: tile >= 72
    // (and a word on the one in use, or only a mark)
    readonly property bool spoken: tile >= 118
    readonly property real step: tile * 0.5625 + (named ? letters.height + 8 : 0) + gap
    // the one the keyboard is on
    property Item holder

    implicitWidth: columns * tile + (columns - 1) * gap
    implicitHeight: filled * step - gap
    Accessible.role: Accessible.Grouping
    Accessible.name: page.t("Desktops", "Scrivanie")

    function takeFocus(id) {
        const at = desktops.findIndex(one => one.id === id);
        all.itemAt(at < 0 ? 0 : at)?.forceActiveFocus(Qt.TabFocusReason);
    }

    FontMetrics { id: letters; font: Kirigami.Theme.defaultFont }
    readonly property var look: map.page.look

    Repeater {
        id: all
        model: map.desktops.length
        delegate: QQC2.AbstractButton {
            id: desk
            required property int index
            readonly property var its: map.desktops[index] ?? {}
            readonly property bool chosen: map.picked.length > 0 && map.picked === its.id
            function go(by) {
                all.itemAt(index + by)?.forceActiveFocus(Qt.TabFocusReason);
            }
            x: (index % map.columns) * (map.tile + map.gap)
            y: Math.floor(index / map.columns) * map.step
            width: map.tile
            height: map.step - map.gap
            padding: 0
            enabled: !map.locked
            hoverEnabled: true
            text: its.name ?? ""
            activeFocusOnTab: map.holder ? map.holder === desk : index === 0
            onActiveFocusChanged: map.holder = activeFocus ? desk : map.holder === desk ? null : map.holder
            Accessible.role: Accessible.Button
            Accessible.name: map.page.t("Desktop %1: %2", "Scrivania %1: %2").arg(index + 1).arg(text)
            Accessible.description: (its.here ? map.page.t("You are here. ", "Sei qui. ") : "") + (chosen ? map.page.t("Open below", "Aperta qui sotto") : map.page.t("Change its name or remove it", "Cambia il nome o toglila"))
            Keys.onRightPressed: go(1)
            Keys.onLeftPressed: go(-1)
            Keys.onDownPressed: go(map.columns)
            Keys.onUpPressed: go(-map.columns)
            Keys.onReturnPressed: click()
            Keys.onEnterPressed: click()
            onClicked: map.asked(chosen ? "" : its.id)
            QQC2.ToolTip.text: text
            QQC2.ToolTip.visible: hovered && (!map.named || label.truncated)
            QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay

            contentItem: Item {
                MiniScreen {
                    id: little
                    around: map.page
                    width: parent.width
                    height: Math.round(width * 0.5625)
                    radius: map.tile < 72 ? 5 : 8
                    opacity: map.locked ? 0.6 : 1
                    border.width: desk.chosen ? 2 : 1
                    border.color: desk.chosen ? look.edge : desk.hovered ? Qt.alpha(look.text, 0.45) : look.veil
                    QQC2.Label {
                        anchors.centerIn: parent
                        anchors.verticalCenterOffset: desk.its.here !== true ? 0 : map.spoken ? -little.height * 0.08 : map.named ? -3 : -2
                        text: desk.index + 1
                        color: Qt.alpha(look.text, 0.8)
                        font.pixelSize: Math.max(11, Math.min(26, little.height * 0.36))
                        font.weight: Font.DemiBold
                    }
                    // where one is
                    Rectangle {
                        visible: desk.its.here === true
                        anchors.horizontalCenter: parent.horizontalCenter
                        anchors.bottom: parent.bottom
                        anchors.bottomMargin: map.spoken ? 6 : map.named ? 4 : 2
                        width: map.spoken ? here.implicitWidth + 14 : Math.min(18, map.tile * 0.4)
                        height: map.spoken ? here.implicitHeight + 3 : map.named ? 4 : 2
                        radius: height / 2
                        color: map.spoken ? Qt.alpha(look.edge, look.dark ? 0.32 : 0.22) : look.edge
                        QQC2.Label { id: here; visible: map.spoken; anchors.centerIn: parent; text: map.page.t("You are here", "Sei qui"); font: Kirigami.Theme.smallFont; color: look.text }
                    }
                }
                Ring { visible: desk.visualFocus; ink: look.text; anchors.fill: little; radius: little.radius + 3 }
                QQC2.Label {
                    id: label
                    visible: map.named
                    anchors.top: little.bottom
                    anchors.topMargin: 6
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: desk.text
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    color: look.text
                    font.weight: desk.chosen ? Font.DemiBold : Font.Normal
                }
            }
        }
    }
}
