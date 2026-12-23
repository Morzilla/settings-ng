/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Settings NG, Check-up (mock-up of 2026-12-22): how the computer is doing, each thing with one button at most, and
// what changed in the settings, to put back one by one. Only what could really be read is shown; the history is kept
// only when it is switched on here.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.kcmutils as KCM
import org.kde.bluezqt as BluezQt

KCM.SimpleKCM {
    id: root

    readonly property bool italian: Qt.locale().name.startsWith("it")
    function t(en, it) {
        return italian ? it : en;
    }

    readonly property bool dark: Kirigami.ColorUtils.brightnessForColor(Kirigami.Theme.backgroundColor) === Kirigami.ColorUtils.Dark
    readonly property color accent: dark ? Kirigami.Theme.activeTextColor : Kirigami.Theme.highlightColor
    readonly property color cardColor: dark ? Qt.rgba(1, 1, 1, 0.07) : Qt.rgba(1, 1, 1, 0.34)
    readonly property color cardEdge: dark ? Qt.rgba(1, 1, 1, 0.10) : Qt.rgba(1, 1, 1, 0.55)
    // (on a card already: what the two give together is the frost of a control, no more)
    readonly property color rowColor: dark ? Qt.rgba(1, 1, 1, 0.02) : Qt.rgba(1, 1, 1, 0.20)
    // (small text: at least 4.5:1 on the glass, measured; in the dark, where the theme's
    // lights are, that takes a little more white than the theme's own text)
    readonly property color strong: dark ? Kirigami.ColorUtils.linearInterpolation(Kirigami.Theme.textColor, "white", 0.4) : Kirigami.Theme.textColor
    readonly property color hint: dark ? strong : Kirigami.ColorUtils.linearInterpolation(Kirigami.Theme.textColor, Kirigami.Theme.backgroundColor, 0.08)
    readonly property bool wide: width > Kirigami.Units.gridUnit * 48

    topPadding: Kirigami.Units.gridUnit * 1.2
    leftPadding: Kirigami.Units.gridUnit * 1.6
    rightPadding: Kirigami.Units.gridUnit * 1.6
    bottomPadding: Kirigami.Units.gridUnit

    // back on the page: things may have been put right meanwhile
    onVisibleChanged: if (visible) kcm.check()
    Connections {
        target: root.Window.window
        function onActiveChanged() {
            if (root.Window.window.active && root.visible) {
                kcm.check();
            }
        }
        function onActiveFocusItemChanged() {
            follow.restart();
        }
    }

    // The page follows the keyboard: what has the focus is brought into view. (A click is on something seen already,
    // and moving it away from under the pointer would lose the click.)
    Timer {
        id: follow
        interval: 40 // (what has just appeared takes its place first)
        onTriggered: {
            const item = root.Window.window ? root.Window.window.activeFocusItem : null;
            if (item && root.visible && root.isByKeyboard(item)) {
                root.reveal(item);
            }
        }
    }
    function isByKeyboard(item) {
        // (what does not say how it took the focus is a link, which a click does not give it)
        return item.focusReason === undefined || [Qt.TabFocusReason, Qt.BacktabFocusReason, Qt.ShortcutFocusReason].includes(item.focusReason);
    }
    function reveal(item) {
        const content = flickable.contentItem;
        let parent = item.parent;
        while (parent && parent !== content) {
            parent = parent.parent;
        }
        if (!parent) {
            return;
        }
        const margin = Kirigami.Units.gridUnit;
        const top = item.mapToItem(content, 0, 0).y - margin;
        const bottom = top + item.height + margin * 2;
        const first = flickable.originY - flickable.topMargin;
        const last = Math.max(first, flickable.originY + flickable.contentHeight + flickable.bottomMargin - flickable.height);
        if (top < flickable.contentY) {
            flickable.contentY = Math.max(first, top);
        } else if (bottom > flickable.contentY + flickable.height) {
            flickable.contentY = Math.min(last, bottom - flickable.height);
        }
    }
    // a button that goes away once pressed leaves the focus to the one after it, not to the top of the page
    function passFocus(item) {
        if (!root.visible || !item.activeFocus) {
            return;
        }
        const reason = item.focusReason;
        Qt.callLater(() => { // (once everything else that comes or goes with it has done so)
            const now = root.Window.window ? root.Window.window.activeFocusItem : null;
            if (!item || (now && now !== item && now.visible && now.activeFocusOnTab)) {
                return; // (somebody has it already)
            }
            let next = item;
            for (let i = 0; i < 50 && next; ++i) {
                next = next.nextItemInFocusChain(true);
                if (next && next !== item && next.visible && next.enabled && next.activeFocusOnTab) {
                    next.forceActiveFocus(reason);
                    return;
                }
            }
        });
    }

    // The rows of a list by their keys, changed one by one: a list made anew at every change would take the focus away
    // from the button just pressed.
    function dropRows(rows, keys) {
        for (let i = rows.count - 1; i >= 0; --i) {
            if (!keys.includes(rows.get(i).key)) {
                rows.remove(i);
            }
        }
    }
    function placeRows(rows, keys) {
        for (let i = 0; i < keys.length; ++i) {
            let at = i;
            while (at < rows.count && rows.get(at).key !== keys[i]) {
                ++at;
            }
            if (at === rows.count) {
                rows.insert(i, { key: keys[i] });
            } else if (at !== i) {
                rows.move(at, i, 1);
            }
        }
    }

    // (as Plasma's own switch does: an adapter can be off without being blocked)
    function turnOnBluetooth() {
        BluezQt.Manager.bluetoothBlocked = false;
        BluezQt.Manager.adapters.forEach(adapter => { adapter.powered = true; });
    }

    function hasPage(id) {
        return kcm.pages[id] !== undefined;
    }
    // (the time already set, or KDE's own when that was "never": as checks.cpp does)
    function lockLabel(minutes) {
        return minutes === 1 ? t("Lock after 1 minute", "Blocca dopo 1 minuto") : t("Lock after %1 minutes", "Blocca dopo %1 minuti").arg((minutes > 0 ? minutes : 5).toLocaleString(Qt.locale(), "g", 4));
    }
    function gigabytes(bytes) {
        const size = bytes / 1e9;
        return size >= 1000 ? (size / 1000).toLocaleString(Qt.locale(), "f", 1) + " TB" : Math.round(size).toLocaleString(Qt.locale(), "f", 0) + " GB";
    }

    // the first answers have come
    readonly property bool ready: kcm.checkedAt.getTime() > 0
    // the check whose button could not do it
    property string notFixed: ""
    function fix(key) {
        notFixed = kcm.fix(key) ? "" : key;
    }

    // each check: ok or not (checks.cpp says it, the same for the home), in words, and what its button does
    readonly property var checks: {
        const f = kcm.facts;
        const list = [];
        if (!ready) {
            return list;
        }
        const ok = (key, title, text) => list.push({ key: key, ok: true, title: title, text: text, action: "" });
        const look = (key, title, text, action, run) => list.push({ key: key, ok: false, title: title, text: text, action: action, run: run });
        const page = id => hasPage(id) ? () => kcm.openPage(id) : null;

        if (f.updates) {
            look("updates", t("Updates are ready", "Aggiornamenti pronti"),
                 f.updates.atRestart ? t("They will be installed at the next restart.", "Si installano al prossimo riavvio.") : t("They are downloaded already: open them to install them.", "Sono già scaricati: aprili per installarli."),
                 t("See them", "Vedi"), page("kcm_updates"));
        }
        if (f.disk) {
            const text = t("%1 free of %2.", "%1 liberi su %2.").arg(gigabytes(f.disk.free)).arg(gigabytes(f.disk.total));
            if (!f.disk.ok) {
                look("disk", t("The disk is almost full", "Il disco è quasi pieno"), text, t("See what takes space", "Vedi cosa occupa spazio"), kcm.canShowSpace ? () => kcm.showSpace() : null);
            } else {
                ok("disk", t("There is room on the disk", "Il disco ha spazio"), text);
            }
        }
        if (f.battery) {
            const text = t("Full charge: %1% of when it was new.", "Carica massima: %1% di quando era nuova.").arg(f.battery.capacity);
            if (!f.battery.ok) {
                look("battery", t("The battery is wearing", "La batteria si sta consumando"), text, t("Make it last", "Falla durare"), page("kcm_ngpower"));
            } else {
                ok("battery", t("The battery is in good shape", "La batteria tiene"), text);
            }
        }
        if (f.lock) {
            if (!f.lock.on) {
                look("lock", t("The screen does not lock by itself", "Lo schermo non si blocca da solo"), t("If you walk away, anyone can use the computer.", "Se ti allontani, chiunque può usare il computer."),
                     f.lock.locked ? t("Open", "Apri") : lockLabel(f.lock.minutes), f.lock.locked ? page("kcm_nglock") : () => fix("lock"));
            } else if (!f.lock.ok) {
                look("lock", t("The screen lock asks for no password", "Il blocco dello schermo non chiede la password"), t("Anyone can open it with a click.", "Chiunque può riaprirlo con un clic."), t("Open", "Apri"), page("kcm_nglock"));
            } else {
                ok("lock", t("The screen locks when you are away", "Lo schermo si blocca quando ti allontani"),
                   f.lock.minutes === 1 ? t("After 1 minute, with the password.", "Dopo 1 minuto, con la password.")
                                        : t("After %1 minutes, with the password.", "Dopo %1 minuti, con la password.").arg(f.lock.minutes.toLocaleString(Qt.locale(), "g", 4)));
            }
        }
        if (f.firewall) {
            if (f.firewall.ok) {
                ok("firewall", t("The firewall is on", "Il firewall è attivo"), t("It decides what can come in from the network.", "Decide cosa può entrare dalla rete."));
            } else {
                look("firewall", t("The firewall is off", "Il firewall è spento"), t("Turning it on takes the administrator's password.", "Per accenderlo serve la password di amministratore."), t("Open", "Apri"), page("kcm_firewall"));
            }
        }
        if (f.clock) {
            if (f.clock.ok) {
                ok("clock", t("The time is set by itself", "L'ora si regola da sola"), t("The computer checks it over the internet.", "Il computer la controlla su internet."));
            } else {
                look("clock", t("The time is not set by itself", "L'ora non si regola da sola"), t("With a wrong time some sites do not open.", "Con l'ora sbagliata alcuni siti non si aprono."), t("Open", "Apri"), page("kcm_ngclock"));
            }
        }
        if (f.backup) {
            if (f.backup.ok) {
                ok("backup", t("Backups are set up", "Il backup è impostato"), t("With Kup.", "Con Kup."));
            } else {
                look("backup", t("No backup is set up", "Nessun backup impostato"), t("If the disk breaks, your files go with it.", "Se il disco si rompe, i tuoi file vanno persi."), t("Set it up", "Imposta"), page("kcm_kup"));
            }
        }
        if (f.nightLight) {
            if (f.nightLight.ok) {
                ok("nightLight", t("Night light is on", "La luce notturna è attiva"), f.nightLight.always ? t("Warm colours, all day.", "Colori caldi, tutto il giorno.") : t("Warm colours in the evening, by itself.", "Colori caldi la sera, da sola."));
            } else {
                look("nightLight", t("Night light is off", "Luce notturna spenta"), t("Warm colours in the evening tire the eyes less.", "Di sera i colori caldi stancano meno gli occhi."),
                     f.nightLight.always ? t("Turn it on", "Attiva") : t("Turn on for the evening", "Attiva per la sera"), () => fix("nightLight"));
            }
        }
        if (BluezQt.Manager.adapters.length > 0) {
            if (BluezQt.Manager.bluetoothOperational) {
                ok("bluetooth", t("Bluetooth is ready", "Il Bluetooth è pronto"), t("Headphones and mice can connect.", "Cuffie e mouse possono collegarsi."));
            } else {
                look("bluetooth", t("Bluetooth is off", "Bluetooth spento"), t("Headphones and mice will not connect.", "Cuffie e mouse non si collegheranno."), t("Turn it on", "Accendi"), () => turnOnBluetooth());
            }
        }
        if (f.search) {
            if (f.search.ok) {
                ok("search", t("Files can be found at once", "I file si trovano subito"), f.search.contents ? t("The search looks inside documents too.", "La ricerca guarda anche dentro i documenti.") : t("The search looks at the names only.", "La ricerca guarda solo i nomi."));
            } else {
                look("search", t("The file search is off", "La ricerca dei file è spenta"), t("Files are found slowly, and only by name.", "I file si trovano lentamente, e solo per nome."), t("Open", "Apri"), page("kcm_baloofile"));
            }
        }
        for (const check of list) {
            check.ignored = !check.ok && kcm.ignored.includes(check.key);
        }
        // (what is to look at first, what is ignored last, each part in the order above)
        return list.filter(c => !c.ok && !c.ignored).concat(list.filter(c => c.ok), list.filter(c => c.ignored));
    }
    readonly property int good: checks.filter(c => c.ok).length
    readonly property int counted: checks.filter(c => !c.ignored).length // (as the home does)
    readonly property int toLook: counted - good
    // the check that could not be ignored, or taken back
    property string notSaved: ""
    function ignore(key, on) {
        notSaved = kcm.setIgnored(key, on) ? "" : key;
        follow.restart(); // (its row goes elsewhere in the list)
    }

    readonly property var noCheck: ({ key: "", ok: true, ignored: false, title: "", text: "", action: "" })
    property var checkOf: ({})
    ListModel { id: checkRows }
    function placeChecks() {
        const keys = checks.map(c => c.key);
        dropRows(checkRows, keys);
        const all = {};
        for (const check of checks) {
            all[check.key] = check;
        }
        checkOf = all;
        placeRows(checkRows, keys);
    }
    onChecksChanged: placeChecks()

    // the entries, newest first; the first of each day says which day it is
    readonly property var noEntry: ({ id: 0, day: "", time: new Date(0), undoOf: 0, state: "", undoable: false, changes: [{ title: "", to: "", from: "", page: "", technical: "", many: true }] })
    property var entryOf: ({})
    ListModel { id: entryRows }
    function placeEntries() {
        const today = new Date();
        const yesterday = new Date(today.getFullYear(), today.getMonth(), today.getDate() - 1);
        const keys = [];
        const entries = {};
        let last = "";
        for (const entry of kcm.entries) {
            if (entry.changes.length === 0) {
                continue;
            }
            const day = entry.time.toDateString();
            const name = day === last ? "" : day === today.toDateString() ? t("Today", "Oggi") : day === yesterday.toDateString() ? t("Yesterday", "Ieri")
                                           : entry.time.toLocaleDateString(Qt.locale(), italian ? "d MMMM" : "MMMM d");
            last = day;
            keys.push(String(entry.id));
            entries[entry.id] = Object.assign({}, entry, { day: name });
        }
        dropRows(entryRows, keys);
        entryOf = entries;
        placeRows(entryRows, keys);
    }
    Component.onCompleted: {
        placeChecks();
        placeEntries();
    }

    // the answer to the last undo asked for: which entry, and how it went
    property var answer: ({ id: 0, result: "", what: [] })
    property bool askOff: false
    property bool askForget: false
    Connections {
        target: kcm
        function onEntriesChanged() {
            root.placeEntries();
        }
        function onUndone(id, result, what) {
            root.answer = { id: id, result: result, what: what };
            follow.restart(); // (what has come above or below may have pushed it out of sight)
        }
    }

    component Card: Rectangle {
        radius: 14
        color: root.cardColor
        border.color: root.cardEdge
        border.width: 1
    }
    component Hint: QQC2.Label {
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        textFormat: Text.PlainText // (the values come from files: never read as rich text)
        color: root.hint
        font: Kirigami.Theme.smallFont
    }
    // a colour, beside its name
    component Swatch: Rectangle {
        property var colour
        visible: colour !== undefined
        implicitWidth: 14
        implicitHeight: 14
        radius: 7
        color: colour ?? "transparent"
        border.color: Qt.alpha(Kirigami.Theme.textColor, 0.35)
    }
    // a question or an answer inside a card
    component Note: Rectangle {
        default property alias content: noteColumn.data
        property string text
        Layout.fillWidth: true
        implicitHeight: noteColumn.implicitHeight + 20
        radius: 10
        color: Qt.alpha(root.accent, 0.12)
        border.color: Qt.alpha(root.accent, 0.35)
        ColumnLayout {
            id: noteColumn
            anchors.fill: parent
            anchors.margins: 10
            spacing: 8
            QQC2.Label { Layout.fillWidth: true; wrapMode: Text.Wrap; textFormat: Text.PlainText; text: parent.parent.text; color: root.strong }
        }
    }

    GridLayout {
        columns: root.wide ? 2 : 1
        columnSpacing: Kirigami.Units.gridUnit
        rowSpacing: Kirigami.Units.gridUnit

        // how the computer is doing
        Card {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            Layout.alignment: Qt.AlignTop
            implicitHeight: checkColumn.implicitHeight + 32
            ColumnLayout {
                id: checkColumn
                anchors.fill: parent
                anchors.margins: 16
                spacing: 6

                RowLayout {
                    Layout.fillWidth: true
                    Layout.bottomMargin: 6
                    spacing: 14
                    // the part that is in order, as a ring
                    Item {
                        implicitWidth: 60
                        implicitHeight: 60
                        Accessible.role: Accessible.StaticText
                        Accessible.name: root.t("%1 of %2 in order", "%1 su %2 a posto").arg(root.good).arg(root.counted)
                        Canvas {
                            id: ring
                            anchors.fill: parent
                            readonly property real part: root.counted > 0 ? root.good / root.counted : 0
                            readonly property color track: Qt.alpha(Kirigami.Theme.textColor, 0.14)
                            onPartChanged: requestPaint()
                            onTrackChanged: requestPaint()
                            onPaint: {
                                const context = getContext("2d");
                                context.reset();
                                context.lineWidth = 7;
                                context.strokeStyle = track;
                                context.beginPath();
                                context.arc(30, 30, 26, 0, 2 * Math.PI);
                                context.stroke();
                                context.strokeStyle = "#2f9e6a";
                                context.beginPath();
                                context.arc(30, 30, 26, -Math.PI / 2, -Math.PI / 2 + part * 2 * Math.PI);
                                context.stroke();
                            }
                        }
                        QQC2.Label { anchors.centerIn: parent; text: root.ready ? root.good + "/" + root.counted : "…"; font.weight: Font.Bold }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 1
                        Kirigami.Heading {
                            Layout.fillWidth: true
                            level: 3
                            font.weight: Font.DemiBold
                            wrapMode: Text.Wrap
                            text: !root.ready ? root.t("Checking…", "Controllo in corso…") : root.toLook === 0 ? root.t("All in order", "Tutto a posto") : root.toLook <= 2 && root.good > root.toLook ? root.t("Almost all in order", "Quasi tutto a posto") : root.t("A few things to look at", "Qualche cosa da guardare")
                        }
                        Hint {
                            visible: root.ready
                            text: (root.toLook === 0 ? "" : root.toLook === 1 ? root.t("One thing to look at. ", "Una cosa da guardare. ") : root.t("%1 things to look at. ", "%1 cose da guardare. ").arg(root.toLook))
                                  + root.t("Checked at %1.", "Controllato alle %1.").arg(kcm.checkedAt.toLocaleTimeString(Qt.locale(), Locale.ShortFormat))
                        }
                    }
                }

                Repeater {
                    model: checkRows
                    delegate: Rectangle {
                        id: check
                        required property string key
                        readonly property var modelData: root.checkOf[key] ?? root.noCheck
                        Layout.fillWidth: true
                        implicitHeight: checkRow.implicitHeight + 14
                        radius: 12
                        color: modelData.ok || modelData.ignored || root.dark ? "transparent" : Qt.rgba(0.85, 0.47, 0.18, 0.12)
                        border.width: !modelData.ok && !modelData.ignored && root.dark ? 1 : 0
                        border.color: Qt.rgba(0.85, 0.47, 0.18, 0.7)
                        RowLayout {
                            id: checkRow
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 10
                            spacing: 12
                            Rectangle {
                                implicitWidth: 24
                                implicitHeight: 24
                                radius: 12
                                color: check.modelData.ignored ? "#6b7280" : check.modelData.ok ? "#2f7d58" : "#b0561a"
                                Accessible.role: Accessible.StaticText
                                Accessible.name: check.modelData.ignored ? root.t("Ignored", "Ignorato") : check.modelData.ok ? root.t("In order", "A posto") : root.t("To look at", "Da guardare")
                                QQC2.Label { anchors.centerIn: parent; text: check.modelData.ignored ? "–" : check.modelData.ok ? "✓" : "!"; color: "white"; font.weight: Font.Bold }
                            }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 1
                                QQC2.Label { Layout.fillWidth: true; wrapMode: Text.Wrap; text: check.modelData.title; font.weight: Font.Medium; color: root.strong }
                                Hint { text: check.modelData.ignored ? root.t("You ignore this: it is not counted, and Home does not show it.", "La stai ignorando: non viene contata, e la Home non la mostra.") : check.modelData.text }
                                Hint {
                                    visible: root.notSaved === check.key
                                    text: root.t("This could not be saved: the settings may be locked.", "Non è stato possibile salvarlo: forse le impostazioni sono bloccate.")
                                }
                                Hint {
                                    visible: root.notFixed === check.key && !check.modelData.ok
                                    text: root.t("It could not be changed: the setting may be locked.", "Non è stato possibile cambiarla: forse l'impostazione è bloccata.")
                                }
                            }
                            QQC2.Button {
                                visible: !check.modelData.ok
                                onVisibleChanged: if (!visible) root.passFocus(this)
                                flat: !check.modelData.ignored
                                text: check.modelData.ignored ? root.t("Stop ignoring", "Non ignorare più") : root.t("Ignore", "Ignora")
                                onClicked: root.ignore(check.key, !check.modelData.ignored)
                                Accessible.description: check.modelData.title
                            }
                            QQC2.Button {
                                visible: !check.modelData.ignored && check.modelData.action !== "" && Boolean(check.modelData.run)
                                onVisibleChanged: if (!visible) root.passFocus(this)
                                text: check.modelData.action
                                onClicked: check.modelData.run()
                                Accessible.description: check.modelData.title
                            }
                        }
                    }
                }
            }
        }

        // what changed
        Card {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            Layout.alignment: Qt.AlignTop
            implicitHeight: historyColumn.implicitHeight + 32
            ColumnLayout {
                id: historyColumn
                anchors.fill: parent
                anchors.margins: 16
                spacing: 10

                Kirigami.Heading { level: 3; font.weight: Font.DemiBold; text: root.t("What changed", "Cosa è cambiato") }

                RowLayout {
                    visible: kcm.history !== "unavailable"
                    Layout.fillWidth: true
                    spacing: 12
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        QQC2.Label { Layout.fillWidth: true; wrapMode: Text.Wrap; text: root.t("Keep a history of the changes", "Tieni la cronologia delle modifiche"); font.weight: Font.Medium }
                        Hint {
                            text: root.t("It notes which KDE settings change, what they were and when, for 90 days, in a folder of this computer that only you can read (~/.local/state/ng-settings/history).",
                                         "Annota quali impostazioni di KDE cambiano, com'erano prima e quando, per 90 giorni, in una cartella di questo computer che puoi leggere solo tu (~/.local/state/ng-settings/history).")
                        }
                    }
                    QQC2.Switch {
                        id: keep
                        enabled: !root.askOff // (not off while it starts: it would lose the keyboard's focus)
                        checked: kcm.history === "on" || kcm.history === "starting"
                        Accessible.name: root.t("Keep a history of the changes", "Tieni la cronologia delle modifiche")
                        onToggled: {
                            if (kcm.history === "starting") {
                                // (a moment, and it will say how it went)
                            } else if (checked) {
                                kcm.turnHistoryOn();
                            } else if (kcm.entryCount > 0 || kcm.entriesState !== "ready") { // (not read: there may be some)
                                const reason = focusReason; // (gone with the next line, which switches this off)
                                root.askOff = true;
                                leaveOn.forceActiveFocus(reason);
                            } else {
                                kcm.turnHistoryOff(true);
                            }
                            // (it shows how things are, not what was clicked)
                            checked = Qt.binding(() => kcm.history === "on" || kcm.history === "starting");
                        }
                    }
                }

                Note {
                    visible: root.askOff
                    text: root.t("Delete what was noted so far too?", "Cancellare anche quello che è stato annotato finora?")
                    Flow {
                        Layout.fillWidth: true
                        spacing: 8
                        QQC2.Button { text: root.t("Switch off and delete", "Spegni e cancella"); onClicked: { root.askOff = false; keep.forceActiveFocus(focusReason); kcm.turnHistoryOff(true); } }
                        QQC2.Button { text: root.t("Switch off and keep", "Spegni e conserva"); onClicked: { root.askOff = false; keep.forceActiveFocus(focusReason); kcm.turnHistoryOff(false); } }
                        QQC2.Button { id: leaveOn; text: root.t("Leave it on", "Lascia accesa"); flat: true; onClicked: { root.askOff = false; keep.forceActiveFocus(focusReason); } }
                    }
                }
                Note {
                    visible: kcm.historyFailed
                    text: root.t("The history could not be switched on or off: its service did not answer, or stopped at once.", "Non è stato possibile accendere o spegnere la cronologia: il suo servizio non ha risposto, o si è fermato subito.")
                }
                Hint {
                    visible: kcm.history === "unavailable"
                    text: root.t("The history of the changes is not available here: its service is not installed, or this session cannot run it.",
                                 "Qui la cronologia delle modifiche non è disponibile: il suo servizio non è installato, o questa sessione non può avviarlo.")
                }

                Hint {
                    visible: kcm.history === "on" && kcm.entriesState === "ready" && kcm.entries.length === 0
                    text: root.t("There is nothing in the list yet. When you change a setting, it shows up here after a couple of seconds.",
                                 "Non c'è ancora nulla in elenco. Quando cambi un'impostazione, compare qui dopo un paio di secondi.")
                }
                Note {
                    visible: kcm.history === "on" && kcm.entriesState === "failed"
                    text: root.t("The list of the changes could not be read.", "Non è stato possibile leggere l'elenco delle modifiche.")
                    QQC2.Button { text: root.t("Try again", "Riprova"); onClicked: kcm.loadEntries() }
                }
                Hint {
                    visible: kcm.history === "off" && !kcm.historyKept
                    text: root.t("While it is off nothing is noted, and there is nothing to put back.", "Finché è spenta non viene annotato nulla, e non c'è nulla da rimettere com'era.")
                }

                Repeater {
                    model: entryRows
                    delegate: ColumnLayout {
                        id: entryItem
                        required property string key
                        required property int index
                        readonly property var modelData: root.entryOf[key] ?? root.noEntry
                        readonly property var main: modelData.changes[0]
                        readonly property int others: modelData.changes.length - 1
                        property bool open: false // (its changes are all listed)
                        readonly property var page: kcm.pages[main.page]
                        readonly property bool answered: root.answer.id === modelData.id && ["changed", "failed", "immutable", "partly", "unknown", "unanswered"].includes(root.answer.result)
                        onAnsweredChanged: {
                            if (answered && root.answer.result === "changed" && undoButton.activeFocus) {
                                const reason = undoButton.focusReason;
                                Qt.callLater(() => putBack.forceActiveFocus(reason)); // (once it is shown)
                            }
                        }
                        Layout.fillWidth: true
                        Layout.topMargin: modelData.day === "" ? -4 : 0 // (closer to the others of its day)
                        spacing: 6
                        QQC2.Label {
                            visible: text !== ""
                            text: entryItem.modelData.day.toUpperCase()
                            font.weight: Font.DemiBold
                            font.pointSize: Kirigami.Theme.smallFont.pointSize
                            font.letterSpacing: 0.4
                            color: root.hint
                        }
                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: entryColumn.implicitHeight + 18
                            radius: 12
                            color: root.rowColor
                            border.color: Qt.alpha(Kirigami.Theme.textColor, 0.08)
                            ColumnLayout {
                                id: entryColumn
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.verticalCenter: parent.verticalCenter
                                anchors.leftMargin: 12
                                anchors.rightMargin: 10
                                spacing: 6
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 12
                                    Kirigami.Icon {
                                        implicitWidth: 22
                                        implicitHeight: 22
                                        source: entryItem.page ? entryItem.page.icon : "preferences-system"
                                    }
                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 1
                                        RowLayout {
                                            Layout.fillWidth: true
                                            spacing: 6
                                            Swatch { colour: entryItem.main.toColour }
                                            QQC2.Label {
                                                Layout.fillWidth: true
                                                wrapMode: Text.Wrap
                                                textFormat: Text.PlainText
                                                font.weight: Font.Medium
                                                color: root.strong
                                                text: (entryItem.modelData.undoOf > 0 ? root.t("Put back — ", "Rimesso com'era — ") : "") + (entryItem.main.many || entryItem.main.tooLong ? entryItem.main.title : entryItem.main.title + ": " + entryItem.main.to)
                                            }
                                        }
                                        RowLayout {
                                            visible: !entryItem.main.many && !entryItem.main.tooLong
                                            Layout.fillWidth: true
                                            spacing: 6
                                            Swatch { colour: entryItem.main.fromColour }
                                            Hint { text: root.t("it was: ", "prima: ") + entryItem.main.from }
                                        }
                                        Hint {
                                            maximumLineCount: 2 // (a technical name can be endless)
                                            elide: Text.ElideRight
                                            text: (entryItem.page ? entryItem.page.name : entryItem.main.technical) + " · " + entryItem.modelData.time.toLocaleTimeString(Qt.locale(), Locale.ShortFormat)
                                                  + (entryItem.modelData.state === "back" ? root.t(" · back as it was", " · tornato com'era") : entryItem.modelData.state === "changed" ? root.t(" · changed again since", " · poi cambiato ancora") : "")
                                        }
                                    }
                                    QQC2.Button {
                                        id: undoButton
                                        visible: entryItem.modelData.undoable && entryItem.modelData.state !== "back"
                                        onVisibleChanged: if (!visible) root.passFocus(this)
                                        text: root.t("Undo", "Annulla")
                                        onClicked: {
                                            root.answer = { id: 0, result: "", what: [] };
                                            kcm.undo(entryItem.modelData.id, false);
                                        }
                                        Accessible.description: entryItem.main.title
                                    }
                                }
                                Kirigami.LinkButton {
                                    visible: entryItem.others > 0
                                    Layout.leftMargin: 34
                                    font.pointSize: Kirigami.Theme.smallFont.pointSize
                                    font.underline: activeFocus // (reached with the keyboard)
                                    color: root.dark ? Qt.lighter(Kirigami.Theme.linkColor, 1.35) : Kirigami.Theme.linkColor
                                    text: entryItem.open ? root.t("Show less", "Mostra meno") : entryItem.others === 1 ? root.t("and one more setting", "e un'altra impostazione") : root.t("and %1 more settings", "e altre %1 impostazioni").arg(entryItem.others)
                                    onClicked: entryItem.open = !entryItem.open
                                }
                                ColumnLayout {
                                    visible: entryItem.open
                                    Layout.fillWidth: true
                                    Layout.leftMargin: 34
                                    spacing: 4
                                    Repeater {
                                        model: entryItem.open ? entryItem.modelData.changes.slice(1, 41) : []
                                        delegate: Hint {
                                            required property var modelData
                                            text: modelData.title + (modelData.many || modelData.tooLong ? "" : ": " + modelData.to + root.t(" (it was: ", " (prima: ") + modelData.from + ")")
                                        }
                                    }
                                    Hint {
                                        visible: entryItem.others > 40
                                        text: root.t("and %1 more", "e altre %1").arg(entryItem.others - 40)
                                    }
                                }
                                Note {
                                    visible: entryItem.answered
                                    text: {
                                        const what = root.answer.what;
                                        switch (root.answer.result) {
                                        case "changed":
                                            return (what.some(w => !w.key) ? root.t("Changed again since then. ", "Da allora è cambiato ancora. ") : "")
                                                 + what.slice(0, 3).map(w => w.key ? root.t("%1 is now the shortcut of “%2” (%3), which would lose it", "%1 adesso è la scorciatoia di «%2» (%3), che la perderebbe").arg(w.key).arg(w.holder).arg(w.program) : w.many ? w.title : w.title + root.t(": now ", ": adesso ") + w.from + root.t(", it would go back to ", ", tornerebbe ") + w.to).join("; ")
                                                 + (what.length > 3 ? root.t("; and %1 more", "; e altre %1").arg(what.length - 3) : "") + ".";
                                        case "immutable":
                                            return root.t("This setting is locked by who manages the computer: it was left as it is.", "Questa impostazione è bloccata da chi gestisce il computer: è rimasta com'è.");
                                        case "partly":
                                            return root.t("Put back, except for what is locked or could not be written.", "Rimesso com'era, tranne quello che è bloccato o che non si è potuto scrivere.");
                                        case "unanswered":
                                            return root.t("The history's service did not answer: look whether the setting is as you want it.", "Il servizio della cronologia non ha risposto: controlla se l'impostazione è come la vuoi.");
                                        default:
                                            return root.t("It could not be put back: nothing was changed.", "Non è stato possibile rimetterlo com'era: non è cambiato nulla.");
                                        }
                                    }
                                    Flow {
                                        visible: root.answer.result === "changed"
                                        Layout.fillWidth: true
                                        spacing: 8
                                        QQC2.Button {
                                            id: putBack
                                            onVisibleChanged: if (!visible) root.passFocus(this)
                                            text: root.t("Put it back anyway", "Rimetti comunque")
                                            onClicked: kcm.undo(entryItem.modelData.id, true)
                                        }
                                        QQC2.Button {
                                            text: root.t("Leave it as it is now", "Lascia com'è adesso")
                                            flat: true
                                            onClicked: {
                                                undoButton.forceActiveFocus(focusReason);
                                                root.answer = { id: 0, result: "", what: [] };
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    visible: (kcm.entryCount > 0 || kcm.historyKept) && !(root.askForget && kcm.entryCount <= kcm.entries.length && !kcm.historyKept)
                    QQC2.Button {
                        visible: kcm.entriesState === "ready" && kcm.entryCount > kcm.entries.length
                        flat: true
                        text: root.t("Show older ones", "Mostra le precedenti")
                        onClicked: kcm.showMore()
                    }
                    Hint { text: !kcm.historyKept ? "" : (kcm.history === "unavailable" ? root.t("What was noted before is still on this computer. ", "Quello che era stato annotato è ancora su questo computer. ")
                                                                                : root.t("What was noted before is still on this computer: switch the history on to see it. ", "Quello che era stato annotato è ancora su questo computer: per vederlo riaccendi la cronologia. "))
                                                          + root.t("What is older than 90 days is deleted when you open this page.", "Quello che ha più di 90 giorni si cancella quando apri questa pagina.") }
                    QQC2.Button {
                        visible: !root.askForget
                        flat: true
                        text: root.t("Delete the history…", "Cancella la cronologia…")
                        id: forget
                        onClicked: {
                            root.askForget = true;
                            keepIt.forceActiveFocus(focusReason);
                        }
                    }
                }
                Note {
                    visible: root.askForget
                    text: root.t("Delete the whole history? The settings stay as they are now, but can no longer be put back from here.", "Cancellare tutta la cronologia? Le impostazioni restano come sono adesso, ma da qui non si potranno più rimettere com'erano.")
                    Flow {
                        Layout.fillWidth: true
                        spacing: 8
                        QQC2.Button { text: root.t("Delete it", "Cancella"); onClicked: { root.askForget = false; keep.forceActiveFocus(focusReason); kcm.forgetHistory(); } }
                        QQC2.Button { id: keepIt; text: root.t("Keep it", "Conserva"); flat: true; onClicked: { root.askForget = false; forget.forceActiveFocus(focusReason); } }
                    }
                }

                Hint {
                    visible: kcm.history !== "unavailable"
                    text: (kcm.entries.length > 0 ? root.t("Undoing one change puts back only that one. ", "Annullare una modifica rimette solo quella, le altre restano. ") : "")
                          + root.t("Networks, passwords, wallpaper, the layout of the panels, and the size and position of the screens are not part of the history.",
                                   "La cronologia non comprende reti, password, sfondo, disposizione dei pannelli, dimensione e posizione degli schermi.")
                }
            }
        }
    }
}
