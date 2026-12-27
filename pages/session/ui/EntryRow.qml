/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Something that starts by itself: its icon and name, what it is, one switch. The row opens to its command, how long it
// waits, and the way to take it off the list. A part of the system as it came has nothing more to show, and does not open.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Item {
    id: row
    required property NgPage page
    // see NgSessionPage::entries
    property var its: ({})
    property bool open
    signal opened(bool open)
    signal removed()
    signal restored()

    readonly property string name: its.name ?? ""
    readonly property string problem: its.problem ?? ""
    readonly property bool on: its.on === true
    readonly property bool own: its.own === true
    readonly property bool failed: its.failed === true && on && problem.length === 0
    readonly property bool opens: own || its.changed === true || problem.length > 0 || failed
    readonly property string trouble: {
        switch (problem) {
        case "gone": return page.t("The program is not here any more", "Il programma non c'è più");
        case "elsewhere": return its.detail ? page.t("Only starts in another desktop (%1)", "Parte solo in un altro desktop (%1)").arg(its.detail) : page.t("Does not start in this desktop", "In questo desktop non parte");
        case "nothing": return page.t("It does not say what to start", "Non dice cosa avviare");
        case "permission": return page.t("The script may not run", "Lo script non ha il permesso di avviarsi");
        case "condition": return page.t("Turned off in its own settings", "Spento nelle sue impostazioni");
        case "terminal": return page.t("It needs a terminal: it does not work by itself", "Ha bisogno di un terminale: da solo non funziona");
        }
        return failed ? page.t("It ended with an error", "Si è chiuso con un errore") : "";
    }
    // (what is not an installed program says what it does by its command)
    readonly property string line: its.line || (!own || its.app ? "" : its.script || !its.command || its.command === name ? page.t("Script or command", "Script o comando") : its.command)
    readonly property string hint: trouble.length > 0 ? trouble
        : [its.wait > 0 && on ? page.t("After %1 seconds", "Dopo %1 secondi").arg(its.wait) : "", line].filter(part => part).join(" · ")
    // what is wrong, at length, and what to do about it
    readonly property string advice: {
        const way = own ? page.t("take it off the list", "toglilo dall'elenco") : page.t("put it back as it was at first", "rimettilo com'era in origine");
        switch (problem) {
        case "gone": return own ? page.t("“%1” is not on this computer: nothing starts. If you do not mean to install it again, take it off the list.",
                                         "«%1» non è su questo computer: non parte niente. Se non pensi di reinstallarlo, toglilo dall'elenco.").arg(its.detail ?? "")
                                : page.t("“%1” is not on this computer: nothing starts. You can put it back as it was at first.",
                                         "«%1» non è su questo computer: non parte niente. Puoi rimetterlo com'era in origine.").arg(its.detail ?? "");
        case "elsewhere": return its.detail ? page.t("Here it does not start even when it is on: leave it for %1, or %2.", "Qui non parte nemmeno da acceso: lascialo per %1, oppure %2.").arg(its.detail).arg(way)
                                            : page.t("Here it does not start even when it is on: leave it for the other desktops, or %1.", "Qui non parte nemmeno da acceso: lascialo per gli altri desktop, oppure %1.").arg(way);
        case "nothing": return page.t("There is no command in its file: nothing starts. You can %1.", "Nel suo file non c'è nessun comando: non parte niente. Se non ti serve, %1.").arg(way);
        case "condition": return page.t("It is turned on in the settings of the program, not from here.", "Si accende dalle impostazioni del programma, non da qui.");
        case "terminal": return page.t("When you log in no terminal is opened for it. To have one, add a command that starts your terminal with this program in it.",
                                       "All'accesso nessuno gli apre un terminale. Per averlo, aggiungi un comando che avvia il tuo terminale con dentro questo programma.");
        }
        return failed ? page.t("It started when you last logged in, then ended with an error.", "All'ultimo accesso è partito, poi si è chiuso con un errore.") : "";
    }

    function takeFocus() {
        (opens ? head : control).forceActiveFocus(Qt.TabFocusReason);
    }

    Layout.fillWidth: true
    // (nothing above: what was clicked stays under the pointer)
    Layout.bottomMargin: open ? 6 : 0
    implicitWidth: 200
    implicitHeight: all.implicitHeight

    readonly property var look: row.page.look

    Rectangle {
        visible: row.open && row.opens
        anchors.fill: parent
        anchors.leftMargin: -8
        anchors.rightMargin: -8
        anchors.topMargin: -2
        radius: 10
        color: look.dark ? Qt.rgba(1, 1, 1, 0.05) : Qt.rgba(1, 1, 1, 0.30)
        border.color: look.veil
    }

    ColumnLayout {
        id: all
        anchors.fill: parent
        spacing: 0
        RowLayout {
            Layout.fillWidth: true
            spacing: 12
            QQC2.AbstractButton {
                id: head
                Layout.fillWidth: true
                implicitHeight: Math.max(48, words.implicitHeight + 12)
                leftPadding: 8
                rightPadding: 8
                Layout.leftMargin: -8
                hoverEnabled: true
                focusPolicy: row.opens ? Qt.StrongFocus : Qt.NoFocus
                activeFocusOnTab: row.opens
                text: row.name
                QQC2.ToolTip.text: row.its.command ?? ""
                QQC2.ToolTip.visible: hovered && !row.opens && QQC2.ToolTip.text.length > 0
                QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
                Accessible.role: row.opens ? Accessible.Button : Accessible.StaticText
                Accessible.name: row.name
                Accessible.description: [row.hint, row.its.open ? row.page.t("open now", "aperto adesso") : "", row.its.loss ? row.page.t("without it %1", "senza %1").arg(row.its.loss) : "",
                                         !row.opens ? "" : row.open ? row.page.t("details shown", "dettagli aperti") : row.page.t("details hidden", "dettagli chiusi")].filter(part => part).join(", ")
                Keys.onReturnPressed: click()
                Keys.onEnterPressed: click()
                Keys.onEscapePressed: event => { event.accepted = row.open; if (row.open) row.opened(false); }
                onClicked: if (row.opens) row.opened(!row.open)
                background: Rectangle {
                    radius: 10
                    color: row.opens && (head.hovered || head.down) ? Qt.alpha(look.dark ? "white" : look.accent, 0.08) : "transparent"
                    border.width: head.visualFocus ? 2 : 0
                    border.color: Qt.alpha(look.text, 0.7)
                }
                contentItem: RowLayout {
                    spacing: 12
                    Kirigami.Icon {
                        implicitWidth: 32
                        implicitHeight: 32
                        source: row.its.icon || "application-x-executable"
                        fallback: "application-x-executable"
                        opacity: row.on && row.problem.length === 0 ? 1 : 0.5
                    }
                    ColumnLayout {
                        id: words
                        Layout.fillWidth: true
                        spacing: 1
                        QQC2.Label {
                            Layout.fillWidth: true
                            text: row.name
                            textFormat: Text.PlainText
                            elide: Text.ElideRight
                            maximumLineCount: 1
                            color: look.text
                            QQC2.ToolTip.text: text
                            QQC2.ToolTip.visible: truncated && head.hovered
                            QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
                        }
                        RowLayout {
                            visible: row.hint.length > 0
                            spacing: 6
                            Rectangle { visible: row.trouble.length > 0; implicitWidth: 6; implicitHeight: 6; radius: 3; color: look.warning }
                            Hint { text: row.hint; color: look.hint; wrapMode: Text.NoWrap; elide: Text.ElideRight; maximumLineCount: 1 }
                        }
                        // (a word of warning is read whole)
                        RowLayout {
                            visible: Boolean(row.its.loss)
                            spacing: 6
                            Rectangle { Layout.alignment: Qt.AlignTop; Layout.topMargin: Math.round((smallLetters.height - height) / 2); implicitWidth: 6; implicitHeight: 6; radius: 3; color: look.warning }
                            Hint { color: look.dark ? look.warning : look.text; text: row.page.t("The desktop needs it: without it %1.", "Serve al desktop: senza, %1.").arg(row.its.loss ?? "") }
                            FontMetrics { id: smallLetters; font: Kirigami.Theme.smallFont }
                        }
                    }
                    RowLayout {
                        visible: row.its.open === true && row.width > 420
                        spacing: 6
                        Rectangle { implicitWidth: 7; implicitHeight: 7; radius: 3.5; color: look.good }
                        Hint { Layout.fillWidth: false; color: look.hint; text: row.page.t("Open now", "Aperto ora"); wrapMode: Text.NoWrap }
                    }
                    Kirigami.Icon {
                        implicitWidth: 16
                        implicitHeight: 16
                        source: row.open ? "arrow-up-symbolic" : "arrow-down-symbolic"
                        isMask: true
                        color: look.hint
                        // (its place is kept: the rows stay in line)
                        opacity: !row.opens ? 0 : head.hovered || head.visualFocus || row.open ? 1 : 0.55
                    }
                }
            }
            QQC2.Switch {
                id: control
                checked: row.on
                enabled: row.its.locked !== true
                Accessible.name: row.page.t("%1: starts by itself", "%1: parte da solo").arg(row.name)
                Accessible.description: row.its.loss ? row.page.t("The desktop needs it: without it %1.", "Serve al desktop: senza, %1.").arg(row.its.loss) : row.hint
                Keys.onReturnPressed: { toggle(); toggled(); }
                Keys.onEnterPressed: { toggle(); toggled(); }
                // (it goes back if it could not be written)
                onToggled: {
                    kcm.turn(row.its.id, checked);
                    checked = Qt.binding(() => row.on);
                }
                Rectangle {
                    visible: control.visualFocus
                    anchors.fill: parent
                    anchors.margins: -4
                    radius: height / 2
                    color: "transparent"
                    border.width: 2
                    border.color: Qt.alpha(look.text, 0.7)
                }
            }
        }

        Trouble { page: row.page; place: "entry/" + (row.its.id ?? ""); Layout.topMargin: 4; Layout.bottomMargin: 6 }

        ColumnLayout {
            visible: row.open && row.opens
            Layout.fillWidth: true
            Layout.leftMargin: row.width > 480 ? 44 : 0
            Layout.topMargin: 6
            Layout.bottomMargin: 12
            spacing: 12
            Notice {
                visible: row.problem === "permission"
                icon: "dialog-information-symbolic"
                text: row.page.t("The file %1 may not be run: it would not start.", "Il file %1 non ha il permesso di essere avviato: non partirebbe.").arg(row.its.detail ?? "")
                stacked: row.width < 560
                QQC2.Button {
                    text: row.page.t("Let it run", "Permettilo")
                    Accessible.name: row.page.t("Let %1 run", "Permetti a %1 di avviarsi").arg(row.name)
                    Keys.onReturnPressed: click()
                    Keys.onEnterPressed: click()
                    onClicked: kcm.allow(row.its.id)
                }
            }
            Hint { visible: text.length > 0; font: Kirigami.Theme.defaultFont; text: row.advice }
            Fact {
                visible: value.length > 0
                whole: true
                name: row.page.t("Command", "Comando")
                value: row.its.command ?? ""
                copyText: row.page.t("Copy", "Copia")
                copiedText: row.page.t("Copied", "Copiato")
                onCopied: kcm.copy(row.its.command)
            }
            Chips {
                visible: row.its.waits === true && row.problem.length === 0
                page: row.page
                name: row.page.t("When to start it", "Quando farlo partire")
                note: row.its.wait > 0 ? row.page.t("The desktop is ready sooner, and it comes a little later.", "Il desktop è pronto prima, e lui arriva un po' dopo.") : ""
                options: {
                    const usual = [0, 10, 30, 60];
                    const all = usual.includes(row.its.wait) || !(row.its.wait > 0) ? usual : [...usual, row.its.wait].sort((a, b) => a - b);
                    return all.map(value => ({ value, text: value === 0 ? row.page.t("At once", "Subito") : value === 60 ? row.page.t("After 1 min", "Dopo 1 min") : row.page.t("After %1 s", "Dopo %1 s").arg(value),
                                               spoken: value === 0 ? row.page.t("at once", "subito") : row.page.t("after %1 seconds", "dopo %1 secondi").arg(value) }));
                }
                value: row.its.wait ?? 0
                onPicked: value => kcm.setWait(row.its.id, value)
            }
            QQC2.Button {
                visible: row.own
                icon.name: "edit-delete-remove"
                text: row.page.t("Take it off the list", "Togli dall'elenco")
                Accessible.name: row.page.t("Take %1 off the list", "Togli %1 dall'elenco").arg(row.name)
                Accessible.description: row.page.t("The program stays installed", "Il programma resta installato")
                Keys.onReturnPressed: click()
                Keys.onEnterPressed: click()
                onClicked: row.removed()
            }
            LinkRow {
                visible: row.its.own === false && row.its.changed === true
                hint: row.page.t("Its file is not the system's own.", "Il suo file non è quello del sistema.")
                text: row.page.t("As it was at first", "Com'era in origine")
                spoken: row.name + ": " + text
                onClicked: {
                    // (the row will not open any more: the keyboard goes off it first)
                    control.forceActiveFocus(Qt.OtherFocusReason);
                    row.restored();
                }
            }
        }
    }
}
