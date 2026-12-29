/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A language to add: one looks for it by language, country or name, a click shows its keys, a button adds it

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

ColumnLayout {
    id: panel
    required property NgPage page
    property string picked
    property int shown: 6
    readonly property var found: visible ? (kcm.layouts, kcm.find(field.text)) : []
    readonly property bool full: kcm.layouts.length >= kcm.most
    signal added()
    signal closed()

    function start() {
        field.clear();
        picked = "";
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
            placeholderText: panel.page.t("Language, country or name: French, Switzerland, Dvorak…", "Lingua, paese o nome: francese, Svizzera, Dvorak…")
            Accessible.name: panel.page.t("Look for a language to add", "Cerca una lingua da aggiungere")
            onTextChanged: {
                panel.picked = "";
                panel.shown = 6;
            }
            Keys.onEscapePressed: text.length > 0 ? clear() : panel.closed()
            Keys.onDownPressed: list.itemAt(0)?.takeFocus()
        }
        QQC2.Button { text: panel.page.t("Close", "Chiudi"); onClicked: panel.closed() }
    }
    Hint {
        visible: field.text.trim().length === 0 && panel.found.length > 0
        text: panel.page.t("For where you are, and the commonest", "Per dove sei, e le più comuni")
    }
    Hint {
        visible: panel.found.length === 0
        font: Kirigami.Theme.defaultFont
        text: panel.page.t("Nothing with this name. Try the language in English, or the country.", "Niente con questo nome. Prova la lingua in inglese, o il paese.")
        Accessible.role: Accessible.AlertMessage
    }
    Repeater {
        id: list
        model: Math.min(panel.shown, panel.found.length)
        delegate: Rectangle {
            id: one
            required property int index
            readonly property var its: panel.found[index] ?? {}
            readonly property bool open: panel.picked.length > 0 && panel.picked === its.id
            function takeFocus() {
                head.forceActiveFocus(Qt.TabFocusReason);
            }
            Layout.fillWidth: true
            implicitHeight: inside.implicitHeight
            radius: 10
            color: open || head.hovered || head.down ? Qt.alpha(look.dark ? "white" : look.accent, look.dark ? 0.13 : 0.09) : look.controlColor
            border.color: open ? Qt.alpha(look.text, 0.38) : look.veil
            Rectangle {
                visible: head.visualFocus
                anchors.fill: parent
                anchors.margins: -3
                radius: parent.radius + 3
                color: "transparent"
                border.color: Qt.alpha(look.text, 0.7)
            }
            ColumnLayout {
                id: inside
                anchors { left: parent.left; right: parent.right }
                spacing: 0
                QQC2.AbstractButton {
                    id: head
                    Layout.fillWidth: true
                    padding: 9
                    leftPadding: 12
                    rightPadding: 12
                    hoverEnabled: true
                    text: one.its.name ?? ""
                    Accessible.name: text
                    Accessible.description: [one.its.note, one.its.there ? panel.page.t("You have it already", "Ce l'hai già") : ""].filter(part => part).join(". ")
                    // (the button's own, which it writes over "Accessible.checked": see OneOfMany.qml)
                    checkable: true
                    checked: one.open
                    Accessible.onToggleAction: click()
                    Keys.onReturnPressed: click()
                    Keys.onEnterPressed: click()
                    Keys.onEscapePressed: field.forceActiveFocus(Qt.TabFocusReason)
                    Keys.onDownPressed: list.itemAt(one.index + 1)?.takeFocus()
                    Keys.onUpPressed: one.index > 0 ? list.itemAt(one.index - 1).takeFocus() : field.forceActiveFocus(Qt.TabFocusReason)
                    onClicked: { checked = Qt.binding(() => one.open); panel.picked = one.open ? "" : one.its.id; }
                    contentItem: RowLayout {
                        spacing: 12
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 0
                            QQC2.Label { Layout.fillWidth: true; text: head.text; textFormat: Text.PlainText; wrapMode: Text.Wrap; color: look.text; font.weight: one.open ? Font.DemiBold : Font.Normal }
                            Hint { visible: text.length > 0; text: one.its.note ?? "" }
                        }
                        Hint { Layout.fillWidth: false; visible: one.its.there ?? false; text: panel.page.t("You have it", "Ce l'hai") }
                        Kirigami.Icon { implicitWidth: 16; implicitHeight: 16; source: one.open ? "arrow-up" : "arrow-down"; isMask: true; color: look.hint }
                    }
                }
                Loader {
                    active: one.open
                    visible: active
                    Layout.fillWidth: true
                    Layout.leftMargin: 12
                    Layout.rightMargin: 12
                    Layout.bottomMargin: 12
                    sourceComponent: ColumnLayout {
                        spacing: 10
                        KeyPicture { Layout.fillWidth: true; page: panel.page; code: one.its.code ?? ""; variant: one.its.variant ?? ""; name: one.its.name ?? "" }
                        RowLayout {
                            spacing: 12
                            Hint { text: panel.full && !one.its.there ? panel.page.t("There are %1 already, which is the most: remove one first.", "Ce ne sono già %1, che è il massimo: prima togline una.").arg(kcm.layouts.length) : "" }
                            MainButton {
                                around: panel.page
                                visible: !one.its.there
                                enabled: !panel.full
                                text: panel.page.t("Add", "Aggiungi")
                                Accessible.name: panel.page.t("Add %1", "Aggiungi %1").arg(one.its.name ?? "")
                                onClicked: if (kcm.add(one.its.code, one.its.variant)) panel.added()
                            }
                        }
                    }
                }
            }
        }
    }
    Kirigami.LinkButton {
        visible: panel.found.length > panel.shown
        activeFocusOnTab: true
        text: panel.page.t("Show more (%1)", "Mostra altre (%1)").arg(panel.found.length - panel.shown)
        onClicked: panel.shown += 10
    }
}
