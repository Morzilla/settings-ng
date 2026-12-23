/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// One of the languages of the keyboard: a click uses it; at its right, what moves it and what takes it away

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Item {
    id: row
    required property NgPage page
    required property int index
    property var its: ({})
    property int count
    property bool locked
    readonly property bool chosen: index === kcm.current
    readonly property bool usable: !its.broken && !its.spare
    // the hand that moves it: how far it has gone
    readonly property alias dragging: hand.active
    readonly property real travel: hand.active ? hand.activeTranslation.y : 0
    // the arrows, from one language to another
    signal stepped(int by)
    signal moved(int by)
    signal dropped()
    // "at": where the pointer was, in the window
    signal removed(bool byKeys, point at)

    function takeFocus() {
        use.forceActiveFocus(Qt.TabFocusReason);
    }
    function takeHandle() {
        handle.forceActiveFocus(Qt.TabFocusReason);
    }

    implicitHeight: Math.max(54, inner.implicitHeight + 14)

    Tones { id: look; around: row.page }

    component Small: QQC2.ToolButton {
        id: small
        implicitWidth: 34
        implicitHeight: 34
        icon.width: 18
        icon.height: 18
        QQC2.ToolTip.text: Accessible.name
        QQC2.ToolTip.visible: hovered && enabled
        QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
        Rectangle {
            visible: small.visualFocus
            anchors.fill: parent
            radius: 8
            color: "transparent"
            border.color: Qt.alpha(look.text, 0.7)
        }
    }

    QQC2.AbstractButton {
        id: use
        anchors.fill: parent
        leftPadding: 10
        rightPadding: 10 + (tools.visible ? tools.width : 0)
        hoverEnabled: true
        enabled: row.usable && kcm.state === "here" && kcm.instead.length === 0
        text: row.its.name ?? ""
        Accessible.role: Accessible.RadioButton
        Accessible.name: text
        Accessible.description: note.text
        Accessible.checkable: true
        Accessible.checked: row.chosen
        Keys.onReturnPressed: click()
        Keys.onEnterPressed: click()
        // (not to the next thing that takes the keyboard: that is the handle, where the arrows move the language)
        Keys.onDownPressed: row.stepped(1)
        Keys.onUpPressed: row.stepped(-1)
        onClicked: kcm.use(row.index)

        background: Rectangle {
            radius: 10
            color: row.chosen ? Qt.alpha(look.edge, look.dark ? 0.22 : 0.15) : use.hovered || use.down || row.dragging ? Qt.alpha(look.dark ? "white" : look.accent, look.dark ? 0.15 : 0.10) : look.controlColor
            border.width: row.chosen ? 2 : 1
            border.color: row.chosen ? look.edge : row.dragging ? Qt.alpha(look.text, 0.5) : look.veil
            // (where the keyboard is: a ring around, not to be taken for the edge of the chosen one)
            Rectangle {
                visible: use.visualFocus
                anchors.fill: parent
                anchors.margins: -3
                radius: parent.radius + 3
                color: "transparent"
                border.width: 1
                border.color: Qt.alpha(look.text, 0.7)
            }
        }
        contentItem: RowLayout {
            id: inner
            spacing: 12
            // the letters on the panel's button
            Rectangle {
                implicitWidth: Math.max(40, letters.implicitWidth + 14)
                implicitHeight: 30
                radius: 8
                color: row.usable ? (row.chosen ? Qt.alpha(look.edge, look.dark ? 0.40 : 0.28) : look.veil) : "transparent"
                border.color: row.usable ? "transparent" : look.veil
                QQC2.Label {
                    id: letters
                    anchors.centerIn: parent
                    text: row.its.label ?? ""
                    textFormat: Text.PlainText
                    font.weight: Font.DemiBold
                    color: row.usable ? look.text : look.hint
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                QQC2.Label {
                    Layout.fillWidth: true
                    text: row.its.name ?? ""
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                    color: row.usable ? look.text : look.hint
                    font.weight: row.chosen ? Font.DemiBold : Font.Normal
                }
                Hint {
                    id: note
                    visible: text.length > 0
                    color: row.its.broken ? look.bad : look.hint
                    text: row.its.broken ? row.page.t("The computer does not know it any more", "Il computer non la conosce più")
                        : row.its.spare ? row.page.t("Kept aside: only the first %1 can be used", "Messa da parte: si possono usare solo le prime %1").arg(kcm.most)
                        : row.chosen ? [row.page.t("In use now", "In uso adesso"), row.its.note].filter(words => words).join(" · ") : row.its.note ?? ""
                }
            }
            Kirigami.Icon { visible: row.chosen; implicitWidth: 18; implicitHeight: 18; source: "checkmark-symbolic"; isMask: true; color: look.edge }
        }
    }
    RowLayout {
        id: tools
        visible: row.count > 1 && !row.locked
        anchors { right: parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter }
        spacing: 2
        Small {
            id: handle
            icon.name: "handle-sort"
            Accessible.name: row.page.t("Move %1", "Sposta %1").arg(row.its.name ?? "")
            Accessible.description: row.page.t("With the arrows up and down", "Con le frecce su e giù")
            QQC2.ToolTip.text: row.page.t("Drag it, or use the arrows up and down", "Trascinala, o usa le frecce su e giù")
            Keys.onUpPressed: row.moved(-1)
            Keys.onDownPressed: row.moved(1)
            HoverHandler { cursorShape: hand.active ? Qt.ClosedHandCursor : Qt.OpenHandCursor }
            DragHandler {
                id: hand
                target: null
                xAxis.enabled: false
                cursorShape: Qt.ClosedHandCursor
                onActiveChanged: if (!active) row.dropped()
            }
        }
        Small {
            id: bin
            icon.name: "edit-delete-remove-symbolic"
            Accessible.name: row.page.t("Remove %1", "Togli %1").arg(row.its.name ?? "")
            onClicked: row.removed(visualFocus, mapToItem(null, pressX, pressY))
        }
    }
}
