/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// One of the installed apps to pick: one looks for it by name, or by what it does. The arrows go through the list.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

ColumnLayout {
    id: panel
    required property NgPage page
    property string name
    // what is said of an app that is there already, if it is: app => text
    property var there: () => ""
    property int shown: 6
    readonly property var found: visible ? (kcm.entries, kcm.rules, kcm.find(field.text)) : []
    signal picked(string id)
    signal closed()

    function takeFocus() {
        field.forceActiveFocus(Qt.TabFocusReason);
    }
    function start() {
        field.clear();
        shown = 6;
        field.forceActiveFocus(Qt.TabFocusReason);
    }

    Layout.fillWidth: true
    spacing: 8

    readonly property var look: panel.page.look

    RowLayout {
        spacing: 8
        Kirigami.SearchField {
            id: field
            focusSequences: [] // (Ctrl+F belongs to the sidebar's search; an empty focusSequence leaves it)
            placeholderTextColor: look.hint
            Layout.fillWidth: true
            placeholderText: panel.page.t("Name of a program, or what it does: mail, music…", "Nome di un programma, o cosa fa: posta, musica…")
            Accessible.name: panel.name
            onTextChanged: panel.shown = 6
            Keys.onEscapePressed: text.length > 0 ? clear() : panel.closed()
            Keys.onDownPressed: list.itemAt(0)?.forceActiveFocus(Qt.TabFocusReason)
        }
        QQC2.Button {
            text: panel.page.t("Close", "Chiudi")
            Keys.onReturnPressed: click()
            Keys.onEnterPressed: click()
            onClicked: panel.closed()
        }
    }
    Hint {
        visible: panel.found.length === 0
        font: Kirigami.Theme.defaultFont
        text: panel.page.t("No installed program with this name.", "Nessun programma installato con questo nome.")
        Accessible.role: Accessible.AlertMessage
    }
    Repeater {
        id: list
        model: Math.min(panel.shown, panel.found.length)
        delegate: QQC2.AbstractButton {
            id: one
            required property int index
            readonly property var its: panel.found[index] ?? {}
            readonly property string note: panel.there(its)
            function go(by) {
                (index + by < 0 ? field : list.itemAt(index + by))?.forceActiveFocus(Qt.TabFocusReason);
            }
            Layout.fillWidth: true
            implicitHeight: Math.max(46, inner.implicitHeight + 12)
            leftPadding: 12
            rightPadding: 12
            hoverEnabled: true
            text: its.name ?? ""
            Accessible.name: note.length > 0 ? text : panel.page.t("Add %1", "Aggiungi %1").arg(text)
            Accessible.description: [its.line, note].filter(part => part).join(". ")
            Keys.onReturnPressed: click()
            Keys.onEnterPressed: click()
            Keys.onDownPressed: go(1)
            Keys.onUpPressed: go(-1)
            Keys.onEscapePressed: field.forceActiveFocus(Qt.TabFocusReason)
            onClicked: if (note.length === 0) panel.picked(its.id)
            background: Rectangle {
                radius: 10
                color: (one.hovered || one.down) && one.note.length === 0 ? Qt.alpha(look.dark ? "white" : look.accent, look.dark ? 0.15 : 0.10) : look.controlColor
                border.color: look.veil
                Rectangle {
                    visible: one.visualFocus
                    anchors.fill: parent
                    anchors.margins: -3
                    radius: parent.radius + 3
                    color: "transparent"
                    border.color: Qt.alpha(look.text, 0.7)
                }
            }
            contentItem: RowLayout {
                id: inner
                spacing: 12
                Kirigami.Icon { implicitWidth: 28; implicitHeight: 28; source: one.its.icon ?? ""; fallback: "application-x-executable" }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0
                    QQC2.Label { Layout.fillWidth: true; text: one.text; textFormat: Text.PlainText; elide: Text.ElideRight; color: look.text }
                    Hint { visible: text.length > 0; text: one.its.line ?? ""; color: look.hint; wrapMode: Text.NoWrap; elide: Text.ElideRight }
                }
                Hint { Layout.fillWidth: false; visible: one.note.length > 0; text: one.note; color: look.hint; wrapMode: Text.NoWrap }
                Kirigami.Icon { visible: one.note.length === 0; implicitWidth: 16; implicitHeight: 16; source: "list-add-symbolic"; isMask: true; color: look.hint }
            }
        }
    }
    Kirigami.LinkButton {
        visible: panel.found.length > panel.shown
        activeFocusOnTab: true
        text: panel.page.t("Show more (%1)", "Mostra altri (%1)").arg(panel.found.length - panel.shown)
        Accessible.name: text
        onClicked: panel.shown += 12
    }
}
