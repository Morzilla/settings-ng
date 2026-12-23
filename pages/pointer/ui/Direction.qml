/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Which way the page goes when one scrolls: two pictures to choose between, that move under the pointer

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

ColumnLayout {
    id: direction
    required property var page
    required property string kind
    readonly property var its: kcm[kind]
    readonly property bool natural: its.values.naturalScroll ?? false
    readonly property bool mixed: its.mixed.naturalScroll ?? false

    visible: its.can.naturalScroll ?? false
    Layout.fillWidth: true
    spacing: 8
    Accessible.role: Accessible.Grouping
    Accessible.name: title.text

    QQC2.Label { id: title; text: direction.page.nameOf("naturalScroll") + (direction.mixed ? direction.page.t(" (different)", " (diverso)") : "") }
    RowLayout {
        Layout.fillWidth: true
        spacing: 10
        Repeater {
            id: both
            model: [true, false]
            delegate: Choice {
                id: choice
                required property bool modelData
                required property int index
                around: direction.page
                // (as high in a wide window as in a narrow one)
                ratio: 64 / Math.max(64, width - leftPadding - rightPadding)
                text: modelData ? direction.page.t("Like on a phone", "Come sul telefono") : direction.page.t("Classic", "Classico")
                note: {
                    const t = direction.page.t;
                    if (!modelData) {
                        return t("The page goes the other way", "La pagina va al contrario");
                    }
                    return direction.kind === "mouse" ? t("The page follows the wheel", "La pagina segue la rotella")
                         : direction.kind === "stick" ? t("The page follows your push", "La pagina segue la spinta") : t("The page follows your fingers", "La pagina segue le dita");
                }
                // (of two, the arrows go to the other one, and no further)
                step: way => both.itemAt(index + way)?.forceActiveFocus(Qt.TabFocusReason)
                chosen: !direction.mixed && direction.natural === modelData
                Accessible.description: title.text + ": " + note
                onClicked: if (!chosen) kcm.set(direction.kind, "naturalScroll", modelData)
                ScrollPicture {
                    anchors.fill: parent
                    look: direction.page.look
                    kind: direction.kind
                    natural: choice.modelData
                    lit: choice.chosen
                    moving: choice.hovered || choice.visualFocus
                }
            }
        }
    }
}
