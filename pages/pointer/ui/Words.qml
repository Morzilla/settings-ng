/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// What went another way than asked, and the question whether a pointer stays off

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

ColumnLayout {
    id: words
    required property var page
    readonly property bool asking: (kcm.question.until ?? 0) > 0 && !(kcm.question.back ?? false)
    readonly property string trouble: kcm.trouble.why ?? ""
    readonly property string kind: (asking ? kcm.question.kind : kcm.trouble.kind) ?? ""
    readonly property string property: (asking ? kcm.question.property : kcm.trouble.property) ?? ""
    readonly property string device: page.kindName(kind)
    property int seconds
    readonly property string question: {
        const off = property === "disableEventsOnExternalMouse" ? t("The touchpad now rests", "Ora il touchpad riposa") : t("%1: now it is off", "%1: ora è spento").arg(device);
        return off + (kcm.question.mouse ? t(". Does the mouse work?", ". Il mouse funziona?") : t(". Does the other pointer work?", ". L'altro puntatore funziona?"));
    }

    function t(en, it) {
        return page.t(en, it);
    }

    visible: asking || trouble.length > 0
    Layout.fillWidth: true
    spacing: 10

    // (whoever is left with the keyboard alone finds the answer under it)
    onAskingChanged: if (asking) Qt.callLater(() => back.forceActiveFocus(Qt.TabFocusReason))

    Timer {
        running: words.asking
        interval: 250
        repeat: true
        triggeredOnStart: true
        onTriggered: words.seconds = Math.max(0, Math.ceil((kcm.question.until - Date.now()) / 1000))
    }

    Notice {
        visible: words.asking
        icon: "input-mouse-symbolic"
        tint: words.page.look.accent
        text: words.question + " " + words.t("Otherwise it comes back on in %1\u00a0s.", "Altrimenti si riaccende tra %1\u00a0s.").arg(words.seconds)
        // (not the seconds that are left: it would be read out again at each of them)
        spoken: words.question + " " + words.t("Otherwise it comes back on by itself after 15 seconds.", "Altrimenti si riaccende da solo dopo 15 secondi.")
        Keys.onEscapePressed: kcm.takeBack()
        QQC2.Button {
            id: back
            text: words.t("Turn it back on", "Riaccendi")
            onClicked: { words.page.focusHead(words.kind, visualFocus); kcm.takeBack(); }
            Keys.onReturnPressed: click()
            Keys.onEnterPressed: click()
        }
        QQC2.Button {
            text: words.t("It works", "Funziona")
            enabled: words.seconds > 0
            Accessible.description: words.t("Leave this one off", "Lascia spento questo")
            onClicked: { words.page.focusHead(words.kind, visualFocus); kcm.keep(); }
            Keys.onReturnPressed: click()
            Keys.onEnterPressed: click()
        }
    }
    Notice {
        readonly property bool calm: ["time", "gone", "lost"].includes(words.trouble)
        visible: !words.asking && words.trouble.length > 0
        icon: calm ? "dialog-information-symbolic" : "dialog-warning-symbolic"
        tint: calm ? words.page.look.accent : words.page.look.warning
        text: words.trouble === "alone" ? words.t("It stays on: there is no other pointer, and you would be left without one.", "Resta acceso: non c'è un altro puntatore, e resteresti senza.")
            : words.trouble === "time" ? words.t("%1: it is back on, because nobody answered.", "%1: si è riacceso, perché nessuno ha risposto.").arg(words.device)
            : words.trouble === "gone" ? words.t("%1: it is back on, because the other pointer is no longer there.", "%1: si è riacceso, perché l'altro puntatore non c'è più.").arg(words.device)
            : words.trouble === "lost" ? words.t("%1: it was unplugged before you answered. When it returns, it comes back on.", "%1: si è scollegato prima della risposta. Quando torna, si riaccende.").arg(words.device)
            : words.t("“%1” could not be changed. Try again.", "Non si è potuto cambiare «%1». Riprova.").arg(words.page.nameOf(words.property, words.kind))
        QQC2.Button {
            visible: words.trouble === "failed"
            readonly property bool pad: words.kind === "touchpad"
            text: pad ? words.t("Advanced touchpad", "Touchpad avanzato") : words.t("Advanced mouse", "Mouse avanzato")
            onClicked: kcm.openPage(pad ? "kcm_touchpad" : "kcm_mouse")
        }
    }
}
