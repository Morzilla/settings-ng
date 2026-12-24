/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// For who needs it: a script, or a command as one would type it in a terminal. It is looked at while one writes, and never run.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Dialogs
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

ColumnLayout {
    id: form
    required property NgPage page
    // (a file may go while the form is open: "Add" looks again)
    property int looks
    readonly property var checked: (looks, kcm.entries, kcm.check(command.text))
    readonly property string problem: checked.problem ?? ""
    readonly property bool good: problem.length === 0 || problem === "permission"
    signal added(string id)
    signal closed()

    function takeFocus() {
        command.forceActiveFocus(Qt.TabFocusReason);
    }
    function start() {
        command.clear();
        title.clear();
        command.forceActiveFocus(Qt.TabFocusReason);
    }
    function add() {
        if (good) {
            const id = kcm.addCommand(title.text, command.text);
            if (id.length > 0) {
                added(id);
            } else {
                ++looks;
                takeFocus();
            }
        }
    }

    Layout.fillWidth: true
    spacing: 8

    QQC2.Label { id: commandWords; Layout.fillWidth: true; wrapMode: Text.Wrap; text: form.page.t("Script or command", "Script o comando") }
    GridLayout {
        Layout.fillWidth: true
        columns: form.width > 480 ? 2 : 1
        columnSpacing: 8
        rowSpacing: 8
        QQC2.TextField {
            id: command
            Layout.fillWidth: true
            placeholderTextColor: form.page.look.hint
            placeholderText: form.page.t("As you would type it in a terminal", "Come lo scriveresti nel terminale")
            Accessible.name: commandWords.text
            Accessible.description: words.text
            inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
            onAccepted: form.add()
            Keys.onEscapePressed: form.closed()
        }
        QQC2.Button {
            icon.name: "document-open-symbolic"
            text: form.page.t("Choose a file…", "Scegli un file…")
            Keys.onReturnPressed: click()
            Keys.onEnterPressed: click()
            onClicked: dialog.open()
        }
    }
    Hint {
        id: words
        color: ["empty", "", "permission"].includes(form.problem) ? form.page.look.hint : form.page.look.dark ? form.page.look.warning : form.page.look.text
        text: {
            switch (form.problem) {
            case "empty": return form.page.t("It is started once, each time you log in, with no window of its own.", "Viene avviato una volta a ogni accesso, senza una finestra sua.");
            case "quotes": return form.page.t("A quote is open and never closed.", "C'è una virgoletta aperta e mai chiusa.");
            case "missing": return form.page.t("“%1” is not on this computer. For a file, write its whole path.", "«%1» non è su questo computer. Se è un file, scrivi il percorso intero.").arg(form.checked.program);
            case "not": return form.page.t("“%1” is not a program nor a script: it cannot be started.", "«%1» non è un programma né uno script: non si può avviare.").arg(form.checked.program);
            case "dollar": return form.page.t("Commands with “$” or “`” are not understood at login: put them in a script, and choose its file.", "All'accesso i comandi con «$» o «`» non vengono capiti: mettili in uno script e scegli il suo file.");
            case "there": return form.page.t("It is in the list already.", "È già nell'elenco.");
            case "permission": return form.page.t("This file may not be run yet: adding it gives it the permission.", "Questo file non ha ancora il permesso di essere avviato: aggiungendolo glielo dai.");
            }
            if (form.checked.shell) {
                return form.page.t("More than one command: they are started together, but whether they work cannot be seen from here.", "Sono più comandi insieme: verranno avviati, ma da qui non si può vedere se funzionano.");
            }
            return form.page.t("All right, it can be started.", "Va bene, si può avviare.");
        }
    }
    QQC2.Label { id: titleWords; Layout.fillWidth: true; Layout.topMargin: 4; wrapMode: Text.Wrap; text: form.page.t("Name, to recognise it", "Nome, per riconoscerlo") }
    QQC2.TextField {
        id: title
        Layout.fillWidth: true
        placeholderTextColor: form.page.look.hint
        placeholderText: form.good ? form.checked.name ?? "" : ""
        Accessible.name: titleWords.text
        onAccepted: form.add()
        Keys.onEscapePressed: form.closed()
    }
    RowLayout {
        Layout.topMargin: 4
        spacing: 8
        MainButton {
            around: form.page
            enabled: form.good
            text: form.page.t("Add", "Aggiungi")
            onClicked: form.add()
        }
        QQC2.Button {
            text: form.page.t("Cancel", "Lascia stare")
            Keys.onReturnPressed: click()
            Keys.onEnterPressed: click()
            onClicked: form.closed()
        }
    }
    FileDialog {
        id: dialog
        title: form.page.t("Choose a script or a program", "Scegli uno script o un programma")
        onAccepted: command.text = kcm.typed(selectedFile)
    }
}
