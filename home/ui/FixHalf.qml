/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// What there is to put right: the two things that matter most, each with what can be done about it from here, and how many
// are in order. The same checks as the page "Check-up".

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

ColumnLayout {
    id: half
    required property var page
    required property var words
    required property var bluetooth
    readonly property var look: page.paint
    readonly property var state: kcm.attention
    readonly property var items: state.items
    readonly property var outcome: state.outcome

    function t(en, it) {
        return page.t(en, it);
    }
    // each: its glyph, its colour, what it is, a line about it, what the button does
    function about(item) {
        const f = item.fact;
        switch (item.key) {
        case "disk": return ["drive-harddisk-symbolic", "#8583a8", t("The disk is almost full", "Il disco è quasi pieno"),
                             t("%1 free of %2", "%1 liberi su %2").arg(words.gigabytes(f.free)).arg(words.gigabytes(f.total)), t("Make room", "Fai spazio")];
        case "lock": return f.on ? ["system-lock-screen-symbolic", "#b04848", t("The screen lock asks for no password", "Il blocco dello schermo non chiede la password"), t("Anyone can open it with a click", "Chiunque può riaprirlo con un clic"), ""]
                                 : ["system-lock-screen-symbolic", "#b04848", t("The screen does not lock by itself", "Lo schermo non si blocca da solo"), t("Anyone can use the computer if you walk away", "Chiunque può usare il computer se ti allontani"), t("Turn on", "Attiva")];
        case "updates": return ["system-software-update-symbolic", "#8583a8", t("Updates are ready", "Aggiornamenti pronti"),
                                f.atRestart ? t("They are installed at the next restart", "Si installano al prossimo riavvio") : t("Downloaded already, to be installed", "Già scaricati, da installare"), t("See them", "Vedi")];
        case "firewall": return ["security-high-symbolic", "#b04848", t("The firewall is off", "Il firewall è spento"), t("Turning it on takes the administrator's password", "Per accenderlo serve la password di amministratore"), ""];
        case "backup": return ["document-save-symbolic", "#2f9e6a", t("No backup is set up", "Nessun backup impostato"), t("If the disk breaks, your files go with it", "Se il disco si rompe, i tuoi file vanno persi"), ""];
        case "clock": return ["preferences-system-time-symbolic", "#8583a8", t("The time is not set by itself", "L'ora non si regola da sola"), t("With a wrong time some sites do not open", "Con l'ora sbagliata alcuni siti non si aprono"), ""];
        case "battery": return ["battery-symbolic", "#2f9e6a", t("The battery is wearing", "La batteria si sta consumando"), t("It holds %1% of its first charge", "Tiene il %1% della carica di quando era nuova").arg(f.capacity), ""];
        case "nightLight": return ["weather-clear-night-symbolic", "#6a5ad8", t("Night light is off", "La luce notturna è spenta"), t("Warm colours in the evening tire the eyes less", "Di sera i colori caldi stancano meno gli occhi"), t("Turn on", "Attiva")];
        case "search": return ["search-symbolic", "#3f8fd9", t("The file search is off", "La ricerca dei file è spenta"), t("Files are found slowly, and only by name", "I file si trovano lentamente, e solo per nome"), ""];
        case "bluetooth": return ["network-bluetooth-symbolic", "#4a55c9", t("Bluetooth is off", "Il Bluetooth è spento"), t("Headphones and mice will not connect", "Cuffie e mouse non si collegheranno"), t("Turn on", "Accendi")];
        }
        return ["dialog-warning-symbolic", "#8583a8", item.key, "", ""];
    }
    // in a word or two, where there is no room for more
    function shortName(key) {
        switch (key) {
        case "disk": return t("full disk", "disco pieno");
        case "lock": return t("screen lock", "blocco schermo");
        case "updates": return t("updates", "aggiornamenti");
        case "firewall": return t("firewall", "firewall");
        case "backup": return t("backup", "backup");
        case "clock": return t("time set by hand", "ora a mano");
        case "battery": return t("worn battery", "batteria consumata");
        case "nightLight": return t("night light", "luce notturna");
        case "search": return t("file search", "ricerca dei file");
        case "bluetooth": return "Bluetooth";
        }
        return key;
    }
    function outcomeWords(key) {
        if (key === "bluetooth" && bluetooth.failed) {
            return t("It did not turn on.", "Non si è acceso.");
        }
        if (outcome.key !== key) {
            return "";
        }
        switch (outcome.result) {
        case "unsaved": return t("This could not be saved: the settings may be locked.", "Non è stato possibile salvarlo: forse le impostazioni sono bloccate.");
        case "failed": return key === "disk" || key === "updates" ? t("The program did not start.", "Il programma non è partito.") : t("It could not be changed: the setting may be locked.", "Non è stato possibile cambiarla: forse l'impostazione è bloccata.");
        case "unsure": return t("It is written, but the system does not show it yet: open the page to see.", "L'ho scritto, ma il sistema ancora non lo conferma: controlla nella sua pagina.");
        case "started": return key === "disk" ? t("I have asked Filelight to show what takes space.", "Ho chiesto a Filelight di mostrare cosa occupa spazio.") : t("I have asked Discover to open the updates.", "Ho chiesto a Discover di aprire gli aggiornamenti.");
        }
        return "";
    }
    function act(item) {
        if (item.action === "open" || (outcome.key === item.key && outcome.result === "unsure" && item.page)) {
            kcm.open(item.page);
        } else if (item.action === "bluetooth") {
            bluetooth.turn(true);
        } else {
            state.act(item.key);
        }
    }

    spacing: 0

    RowLayout {
        Layout.fillWidth: true
        Layout.minimumHeight: 26
        Layout.bottomMargin: 3
        spacing: 10
        QQC2.Label { Layout.fillWidth: true; text: half.t("Worth a look", "Da sistemare"); color: half.look.ink; font.weight: Font.DemiBold; font.pointSize: Kirigami.Theme.defaultFont.pointSize * 1.08; elide: Text.ElideRight; Accessible.role: Accessible.Heading }
        Row {
            visible: half.state.ready
            spacing: 3
            Accessible.ignored: true
            Repeater {
                model: half.state.total
                Rectangle { required property int index; width: 9; height: 6; radius: 3; color: index < half.state.good ? half.look.well : half.look.amber }
            }
        }
        QQC2.Label { text: half.state.ready ? half.t("%1 of %2 in order", "%1 su %2 a posto").arg(half.state.good).arg(half.state.total) : half.t("Checking…", "Controllo in corso…"); font: half.look.small; color: half.look.soft }
    }
    Repeater {
        model: 2 // (always the same rows: one made anew would take the keyboard away from its button)
        delegate: SummaryRow {
            id: row
            required property int index
            readonly property var item: half.items[index] ?? null
            readonly property var told: item ? half.about(item) : ["", "transparent", "", "", ""]
            readonly property string result: item ? half.outcomeWords(item.key) : ""
            readonly property bool busy: item !== null && (half.state.acting === item.key || (item.key === "bluetooth" && half.bluetooth.wanted === "on"))
            visible: item !== null
            page: half.page
            glyph: told[0]
            tint: told[1]
            title: told[2]
            text: busy ? half.t("One moment…", "Un momento…") : result || told[3]
            wrong: result.length > 0 && (item.key === "bluetooth" || half.outcome.result !== "started")
            part: item?.key === "disk" && item.fact.total > 0 ? 1 - item.fact.free / item.fact.total : -1
            button.text: !item || !item.action ? "" : item.action === "open" || (half.outcome.key === item.key && half.outcome.result === "unsure" && item.page) ? half.t("Open", "Apri") : told[4] || half.t("Open", "Apri")
            button.go: item !== null && item.action !== "open"
            button.enabled: !busy && half.state.acting.length === 0
            button.objectName: "fix" + index
            button.onClicked: half.act(item)
            other.text: item ? half.t("Ignore", "Ignora") : ""
            other.enabled: !busy && half.state.acting.length === 0
            other.objectName: "ignore" + index
            other.onClicked: {
                const byKeyboard = other.visualFocus; // (the next one takes this row: Enter twice must not ignore that too)
                half.state.ignore(item.key);
                if (byKeyboard && back.visible) {
                    back.forceActiveFocus(Qt.TabFocusReason);
                }
            }
            other.onVisibleChanged: if (!other.visible && other.activeFocus) more.forceActiveFocus(other.focusReason)
            button.onVisibleChanged: if (!button.visible && button.activeFocus) more.forceActiveFocus(button.focusReason)
        }
    }
    SummaryRow {
        visible: half.state.ready && half.items.length === 0
        page: half.page
        glyph: "checkmark-symbolic"
        tint: "#2f9e6a"
        readonly property bool some: half.state.total + half.state.ignored.length > 0
        title: some ? half.t("All in order", "Tutto a posto") : half.t("Nothing could be checked", "Non è stato possibile controllare nulla")
        text: !some ? "" : half.state.ignored.length > 0 ? half.t("Nothing to do, besides what you ignore", "Niente da fare, a parte quello che ignori") : half.t("Nothing to do, of what I can check", "Niente da fare, tra le cose che posso controllare")
    }
    Item { Layout.fillHeight: true }
    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: 6
        spacing: 8
        WordLink {
            id: more
            page: half.page
            text: half.t("See the whole check-up", "Vedi tutto il controllo")
            more: true
            onClicked: kcm.open("kcm_ngcontrol")
        }
        QQC2.Label {
            Layout.fillWidth: true
            visible: half.state.ignored.length > 0 || wrong
            horizontalAlignment: Text.AlignRight
            readonly property bool wrong: half.state.stillIgnored
            text: wrong ? half.t("Could not be saved", "Non è stato salvato") : back.visible || half.state.ignored.length === 1 ? half.t("You ignore: %1", "Ignori: %1").arg(half.shortName(half.state.justIgnored || half.state.ignored[0])) : half.t("You ignore %1 things", "Ignori %1 cose").arg(half.state.ignored.length)
            font: half.look.small
            color: wrong ? half.look.bad : half.look.soft
            elide: Text.ElideRight
            Accessible.role: wrong ? Accessible.AlertMessage : Accessible.StaticText
            Accessible.name: text
        }
        WordLink {
            id: back
            objectName: "takeBack"
            visible: half.state.justIgnored.length > 0
            page: half.page
            text: half.t("Undo", "Annulla")
            Accessible.description: visible ? half.about({ key: half.state.justIgnored, fact: half.state.facts[half.state.justIgnored] ?? {} })[2] : ""
            onClicked: half.state.takeBack()
            onVisibleChanged: if (!visible && activeFocus) more.forceActiveFocus(focusReason)
        }
    }
}
