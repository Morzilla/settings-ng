/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Settings NG, Start & session: what starts by itself, what opens again at login, what is asked before leaving. What is
// chosen is written at once and counts from the next login; nothing is started or closed from here. The rest is on KDE's
// two pages, one click away.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

NgPage {
    id: root

    // the entry that is open; "": none
    property string opened
    property bool partsOpen
    // "", "app", "command": what is being added
    property string adding
    readonly property var mine: kcm.entries.filter(one => one.own)
    readonly property var parts: kcm.entries.filter(one => !one.own)
    readonly property int partsOff: parts.filter(one => !one.on).length
    readonly property var rules: kcm.rules
    // the part that opens the programs again: without it the choice below does nothing
    readonly property var restorer: parts.find(one => one.id === "org.kde.plasma-fallback-session-restore")
    readonly property bool restoresNothing: rules.mode !== "empty" && restorer !== undefined && !(restorer.on && !restorer.problem)

    function listOf(names, most) {
        const some = names.length > most + 1 ? [...names.slice(0, most), t("%1 more", "altri %1").arg(names.length - most)] : names;
        return some.length > 1 ? some.slice(0, -1).join(", ") + t(" and ", " e ") + some[some.length - 1] : some.join("");
    }
    // where the keyboard goes when what it was on is gone
    function goBack(item) {
        Qt.callLater(() => item.forceActiveFocus(Qt.TabFocusReason));
    }
    // (not from the row or the pill itself, which goes away before it is done)
    function takeOff(id) {
        calm.restart();
        opened = "";
        kcm.remove(id);
        goBack(addButton);
    }
    function openAgain(app) {
        kcm.setNever(app, false);
        goBack(exceptButton);
    }
    // the keyboard goes to what a change was made with; see "place" in NgSessionPage
    function giveBack(place) {
        const id = place.startsWith("entry/") ? place.slice(6) : "";
        Qt.callLater(() => {
            const own = mine.findIndex(one => one.id === id);
            const part = parts.findIndex(one => one.id === id);
            const mode = modes.itemAt(modes.model.findIndex(one => one.id === rules.mode));
            const to = own >= 0 ? rows.itemAt(own) : part >= 0 && partsOpen ? partRows.itemAt(part) : part >= 0 ? fold
                : place === "mode" && mode?.enabled ? mode : place === "never" && exceptButton.visible && exceptButton.enabled ? exceptButton : place === "ask" ? askRow
                : adding === "app" ? search : adding === "command" ? form : addButton;
            to.takeFocus ? to.takeFocus() : to.forceActiveFocus(Qt.TabFocusReason);
        });
    }
    // (the page may get shorter: what is under the pointer keeps its place, with some room left below until one goes up)
    function holdStill() {
        if (flickable) {
            slack.room = flickable.height;
            settling.restart();
        }
    }
    function trim() {
        const spare = flickable.contentHeight + flickable.bottomMargin - flickable.contentY - flickable.height;
        if (slack.room > 0 && spare > 0 && !settling.running) {
            slack.room = Math.max(0, slack.room - spare);
        }
    }
    Timer { id: settling; interval: 80; onTriggered: root.trim() }
    Connections {
        target: root.flickable
        function onContentYChanged() { root.trim(); }
    }
    function show(id) {
        opened = "";
        const at = mine.findIndex(one => one.id === id);
        if (at >= 0) {
            Qt.callLater(() => rows.itemAt(at)?.takeFocus());
        }
    }

    Component.onCompleted: kcm.watch(true)
    onVisibleChanged: kcm.watch(visible)

    footer: UndoBar { page: root; onLeaving: place => root.giveBack(place) }

    ColumnLayout {
        spacing: Kirigami.Units.largeSpacing

        RowLayout {
            Layout.leftMargin: 4
            spacing: 8
            Kirigami.Icon { implicitWidth: 16; implicitHeight: 16; source: "dialog-information-symbolic"; isMask: true; color: root.look.hint }
            Hint { font: Kirigami.Theme.defaultFont; text: root.t("What you change here counts from your next login: nothing opens or closes now.", "Quello che cambi qui vale dal prossimo accesso: adesso non si apre e non si chiude niente.") }
        }

        Card {
            id: own
            title: root.t("Starting by themselves", "Partono da soli")
            subtitle: root.t("As soon as you log in", "Appena accedi")
            spacing: 6

            Empty {
                visible: root.mine.length === 0 && root.adding.length === 0
                icon: "system-run-symbolic"
                text: root.t("You have not added any program", "Non hai aggiunto nessun programma")
                hint: root.t("The ones you always open can be ready when you arrive.", "Quelli che apri sempre possono essere già pronti quando arrivi.")
            }
            Repeater {
                id: rows
                model: root.mine.length
                delegate: EntryRow {
                    required property int index
                    page: root
                    its: root.mine[index] ?? {}
                    open: root.opened.length > 0 && root.opened === its.id
                    onOpened: open => root.opened = open ? its.id : ""
                    onRemoved: root.takeOff(its.id)
                }
            }
            GridLayout {
                visible: root.adding.length === 0
                Layout.topMargin: 6
                // (one above the other with large letters)
                Layout.fillWidth: true
                columns: addButton.implicitWidth + commandLink.implicitWidth + 24 > own.width - 32 ? 1 : 3
                columnSpacing: 12
                rowSpacing: 12
                MainButton {
                    id: addButton
                    around: root
                    text: root.t("Add a program", "Aggiungi un programma")
                    onClicked: { root.opened = ""; root.adding = "app"; search.start(); }
                }
                Item { visible: parent.columns > 1; Layout.fillWidth: true }
                Kirigami.LinkButton {
                    id: commandLink
                    activeFocusOnTab: true
                    text: root.t("A script or command…", "Uno script o un comando…")
                    Accessible.name: text
                    onClicked: { root.opened = ""; root.adding = "command"; form.start(); }
                }
            }
            AppSearch {
                id: search
                visible: root.adding === "app"
                Layout.topMargin: 6
                page: root
                name: root.t("Look for a program to start by itself", "Cerca un programma da far partire da solo")
                there: app => app.starts ? root.t("Starts already", "Parte già") : app.terminal ? root.t("Needs a terminal: it cannot start by itself", "Vuole un terminale: da solo non parte") : ""
                onPicked: id => {
                    const added = kcm.addApp(id);
                    if (added.length > 0) {
                        root.adding = "";
                        root.show(added);
                    }
                }
                onClosed: { root.adding = ""; root.goBack(addButton); }
            }
            CommandForm {
                id: form
                visible: root.adding === "command"
                Layout.topMargin: 6
                page: root
                onAdded: id => { root.adding = ""; root.show(id); }
                onClosed: { root.adding = ""; root.goBack(commandLink); }
            }
            Trouble { page: root; place: "add" }

            Divider { visible: more.visible; Layout.topMargin: 6; Layout.bottomMargin: 4 }
            LinkRow {
                id: more
                readonly property int before: kcm.scripts.before ?? 0
                readonly property int after: kcm.scripts.after ?? 0
                readonly property int old: kcm.scripts.old ?? 0
                visible: before + after + old > 0
                steady: true
                hint: root.t("Scripts at other moments: ", "Script in altri momenti: ") + [
                    before > 0 ? root.t("%1 before the desktop", "%1 prima del desktop").arg(before) : "",
                    after > 0 ? root.t("%1 when you leave", "%1 quando esci").arg(after) : "",
                    old > 0 ? root.t("%1 that Plasma puts in this list at the next login", "%1 che Plasma metterà in questo elenco al prossimo accesso").arg(old) : ""].filter(part => part).join(", ")
                text: root.t("See them", "Vedili")
                spoken: root.t("See the scripts at other moments", "Vedi gli script in altri momenti")
                onClicked: kcm.openPage("kcm_autostart")
            }

            // (a second click by mistake, just after something went away, lands on nothing)
            MouseArea {
                parent: own
                anchors.fill: parent
                visible: calm.running
                Timer { id: calm; interval: 500 }
            }
        }

        Card {
            id: system
            visible: root.parts.length > 0
            spacing: 6
            QQC2.AbstractButton {
                id: fold
                Layout.fillWidth: true
                Layout.margins: -8
                Layout.bottomMargin: root.partsOpen ? 0 : -8
                padding: 8
                hoverEnabled: true
                text: root.t("Parts of the system", "Parti del sistema")
                Accessible.role: Accessible.Button
                Accessible.name: text
                Accessible.description: foldWords.text + ". " + (root.partsOpen ? root.t("Open below", "Aperto qui sotto") : root.t("Closed", "Chiuso"))
                Keys.onReturnPressed: click()
                Keys.onEnterPressed: click()
                onClicked: root.partsOpen = !root.partsOpen
                background: Rectangle {
                    radius: 10
                    color: fold.hovered || fold.down ? Qt.alpha(root.look.dark ? "white" : root.look.accent, 0.08) : "transparent"
                    border.width: fold.visualFocus ? 2 : 0
                    border.color: Qt.alpha(root.look.text, 0.7)
                }
                contentItem: RowLayout {
                    spacing: 12
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 1
                        QQC2.Label { Layout.fillWidth: true; text: fold.text; font.weight: Font.DemiBold; color: root.look.text; elide: Text.ElideRight }
                        Hint {
                            id: foldWords
                            color: root.look.hint
                            text: (root.parts.length === 1 ? root.t("One, which came with the computer", "Una, arrivata con il computer") : root.t("%1, which came with the computer", "%1, arrivate con il computer").arg(root.parts.length))
                                  + (root.partsOff > 0 ? root.t(" · %1 off", root.partsOff === 1 ? " · 1 spenta" : " · %1 spente").replace("%1", root.partsOff) : "")
                        }
                    }
                    Kirigami.Icon { implicitWidth: 16; implicitHeight: 16; source: root.partsOpen ? "arrow-up-symbolic" : "arrow-down-symbolic"; isMask: true; color: root.look.hint }
                }
            }
            Hint {
                visible: root.partsOpen
                Layout.bottomMargin: 4
                text: root.t("They can be turned off, not removed. If you do not know what one is for, leave it on.", "Si possono spegnere, non togliere. Se non sai a cosa serve una, lasciala accesa.")
                      // (listed only where Plasma does not start them by other ways)
                      + (root.parts.some(one => one.id === "org.kde.plasmashell") ? "" : root.t(" The panel, the battery and the saved passwords are not here: the desktop always starts them.", " Il pannello, la batteria e le password salvate non sono qui: il desktop li avvia sempre."))
            }
            Repeater {
                id: partRows
                model: root.partsOpen ? root.parts.length : 0
                delegate: EntryRow {
                    required property int index
                    page: root
                    its: root.parts[index] ?? {}
                    open: root.opened.length > 0 && root.opened === its.id
                    onOpened: open => root.opened = open ? its.id : ""
                    onRestored: {
                        const id = its.id;
                        root.opened = "";
                        kcm.restore(id);
                        root.giveBack("entry/" + id);
                    }
                }
            }
        }

        Card {
            title: root.t("When you log in", "Quando accedi")
            subtitle: root.t("What you find open", "Cosa trovi aperto")
            GridLayout {
                id: ways
                Layout.fillWidth: true
                // (the one the keyboard is on: Tab goes on from there)
                property Item holder
                columns: widest.advanceWidth + 40 > (width - 20) / 3 ? 2 : 3
                columnSpacing: 10
                rowSpacing: 10
                uniformCellWidths: true
                Accessible.role: Accessible.Grouping
                Accessible.name: root.t("When you log in", "Quando accedi")
                TextMetrics { id: widest; font.family: Kirigami.Theme.defaultFont.family; font.pointSize: Kirigami.Theme.defaultFont.pointSize; font.bold: true; text: root.t("Always the same", "Come l'hai lasciato") }
                Repeater {
                    id: modes
                    model: [{ id: "previous", text: root.t("As you left it", "Come l'hai lasciato") }, { id: "saved", text: root.t("Always the same", "Sempre gli stessi") }, { id: "empty", text: root.t("Nothing", "Niente") }]
                    delegate: Choice {
                        id: way
                        required property var modelData
                        required property int index
                        around: root
                        text: modelData.text
                        chosen: root.rules.mode === modelData.id
                        enabled: !root.rules.modeLocked
                        dimmed: root.rules.modeLocked === true && !chosen
                        activeFocusOnTab: ways.holder ? ways.holder === way : chosen
                        onActiveFocusChanged: ways.holder = activeFocus ? way : ways.holder === way ? null : ways.holder
                        step: by => modes.itemAt(index + by)?.forceActiveFocus(Qt.TabFocusReason)
                        onClicked: { root.holdStill(); kcm.setMode(modelData.id); }
                        SessionPicture { anchors.fill: parent; mode: way.modelData.id; around: root }
                    }
                }
            }
            Trouble { page: root; place: "mode" }
            Hint { visible: root.rules.modeLocked === true; text: root.t("Set by who manages this computer", "Fissato da chi gestisce questo computer") }
            Notice {
                visible: root.restoresNothing
                stacked: width < 560
                text: root.restorer?.problem ? root.t("“Programs open again”, among the parts of the system, does not start: nothing opens again.", "«Programmi riaperti», tra le parti del sistema, non parte: non si riapre niente.")
                                             : root.t("“Programs open again” is off, among the parts of the system: nothing opens again.", "«Programmi riaperti» è spento, tra le parti del sistema: non si riapre niente.")
                QQC2.Button {
                    visible: !root.restorer?.problem && root.restorer?.locked !== true
                    text: root.t("Turn it on again", "Riaccendi")
                    Accessible.name: root.t("Turn “Programs open again” on again", "Riaccendi «Programmi riaperti»")
                    Keys.onReturnPressed: click()
                    Keys.onEnterPressed: click()
                    onClicked: {
                        kcm.turn(root.restorer.id, true);
                        if (!root.restoresNothing) {
                            root.giveBack("mode");
                        }
                    }
                }
            }
            Trouble { page: root; place: root.partsOpen ? "" : "entry/org.kde.plasma-fallback-session-restore" }
            Hint {
                visible: !root.restoresNothing
                font: Kirigami.Theme.defaultFont
                text: root.rules.mode === "previous" ? root.t("Each program that was open starts again, with one window. Documents, tabs and the place on the screen only come back in the programs that remember them by themselves, as browsers do.",
                                                              "Ogni programma che era aperto riparte, con una sola finestra. Documenti, schede e posto sullo schermo tornano solo nei programmi che se li ricordano da soli, come i browser.")
                    : root.rules.mode === "saved" ? root.t("The programs you saved start, with one window each. To save them, open what you want to find and choose “Save Session” in the menu with the programs, among the buttons to leave: it is there from when you choose this.",
                                                           "Partono i programmi che hai salvato, con una finestra ciascuno. Per salvarli apri quello che vuoi ritrovare e scegli «Salva sessione» nel menu dei programmi, tra i pulsanti per uscire: c'è da quando scegli questo.")
                                                  : root.t("You find a clear desktop. Only what is in the list above starts.", "Trovi la scrivania libera. Parte solo quello che è nell'elenco qui sopra.")
            }
            // (Plasma leaves out whatever has a file in the list, on or off)
            Hint {
                readonly property var kept: kcm.saved.kept ?? []
                visible: root.rules.mode !== "empty" && !root.restoresNothing && kept.length > 0
                text: kept.length === 1 ? root.t("%1 is off in the list above, so it does not open again this way either. To let it, take it off the list.", "%1 è spento nell'elenco qui sopra, quindi non si riapre nemmeno così. Per farlo riaprire, toglilo dall'elenco.").arg(kept[0])
                                        : root.t("%1 are off in the list above, so they do not open again this way either. To let them, take them off the list.", "%1 sono spenti nell'elenco qui sopra, quindi non si riaprono nemmeno così. Per farli riaprire, toglili dall'elenco.").arg(root.listOf(kept, 4))
            }
            RowLayout {
                visible: root.rules.mode === "saved" && !root.restoresNothing
                spacing: 10
                Repeater {
                    model: (kcm.saved.apps ?? []).slice(0, 5)
                    Kirigami.Icon { required property var modelData; implicitWidth: 24; implicitHeight: 24; source: modelData.icon; fallback: "application-x-executable" }
                }
                Hint {
                    text: (kcm.saved.apps ?? []).length > 0 ? root.t("Now it would open %1 (list of %2).", "Ora aprirebbe %1 (elenco del %2).").arg(root.listOf(kcm.saved.apps.map(app => app.name), 4)).arg(kcm.saved.when)
                                                            : root.t("Nothing is saved yet: until then you find a clear desktop.", "Non c'è ancora niente di salvato: fino ad allora trovi la scrivania libera.")
                }
            }

            Divider { visible: except.visible }
            ColumnLayout {
                id: except
                visible: root.rules.mode !== "empty"
                Layout.fillWidth: true
                spacing: 10
                property bool adding
                RowLayout {
                    spacing: 12
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 1
                        QQC2.Label { Layout.fillWidth: true; wrapMode: Text.Wrap; text: root.t("Never open again", "Da non riaprire mai") }
                        Hint {
                            text: root.rules.neverLocked ? root.t("Set by who manages this computer", "Fissato da chi gestisce questo computer")
                                : root.rules.mode === "saved" ? root.t("These are left out the next time you save", "Restano fuori la prossima volta che salvi") : root.t("Even if they were open", "Anche se erano aperti")
                        }
                    }
                    QQC2.Button {
                        id: exceptButton
                        visible: !except.adding
                        enabled: root.rules.neverLocked !== true
                        icon.name: "list-add-symbolic"
                        text: root.t("Choose…", "Scegli…")
                        Accessible.name: root.t("Choose programs never to open again", "Scegli i programmi da non riaprire mai")
                        Keys.onReturnPressed: click()
                        Keys.onEnterPressed: click()
                        onClicked: { except.adding = true; exceptSearch.start(); }
                    }
                }
                Flow {
                    visible: (root.rules.never ?? []).length > 0
                    Layout.fillWidth: true
                    spacing: 8
                    Repeater {
                        id: pills
                        model: root.rules.never ?? []
                        delegate: QQC2.AbstractButton {
                            id: pill
                            required property var modelData
                            text: modelData.name
                            enabled: root.rules.neverLocked !== true
                            width: Math.min(implicitWidth, parent.width)
                            leftPadding: 10
                            rightPadding: 10
                            implicitHeight: Math.max(34, contentItem.implicitHeight + 10)
                            hoverEnabled: true
                            Accessible.name: root.t("Let %1 open again", "Lascia che %1 si riapra").arg(text)
                            QQC2.ToolTip.text: Accessible.name
                            QQC2.ToolTip.visible: hovered
                            QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
                            Keys.onReturnPressed: click()
                            Keys.onEnterPressed: click()
                            onClicked: root.openAgain(modelData.id)
                            background: Rectangle {
                                radius: height / 2
                                color: pill.hovered || pill.down ? Qt.alpha(root.look.dark ? "white" : root.look.accent, 0.15) : root.look.controlColor
                                border.width: pill.visualFocus ? 2 : 1
                                border.color: pill.visualFocus ? Qt.alpha(root.look.text, 0.7) : root.look.veil
                            }
                            contentItem: RowLayout {
                                spacing: 8
                                Kirigami.Icon { implicitWidth: 20; implicitHeight: 20; source: pill.modelData.icon; fallback: "application-x-executable" }
                                QQC2.Label { Layout.fillWidth: true; text: pill.text; textFormat: Text.PlainText; elide: Text.ElideRight; color: root.look.text }
                                Kirigami.Icon { visible: pill.enabled; implicitWidth: 14; implicitHeight: 14; source: "window-close-symbolic"; isMask: true; color: root.look.hint }
                            }
                        }
                    }
                }
                AppSearch {
                    id: exceptSearch
                    visible: except.adding
                    page: root
                    name: root.t("Look for a program never to open again", "Cerca un programma da non riaprire mai")
                    there: app => app.never ? root.t("Not opened again already", "Già non si riapre") : ""
                    onPicked: id => { except.adding = false; kcm.setNever(id, true); root.goBack(exceptButton); }
                    onClosed: { except.adding = false; root.goBack(exceptButton); }
                }
                Trouble { page: root; place: "never" }
            }
        }

        Card {
            title: root.t("When you leave", "Quando esci")
            SwitchRow {
                id: askRow
                ring: true
                text: root.t("Ask before leaving", "Chiedi prima di uscire")
                hint: root.rules.askLocked ? root.t("Set by who manages this computer", "Fissato da chi gestisce questo computer")
                    : root.rules.ask ? root.t("Before logging out, restarting or shutting down you can change your mind", "Prima di uscire, riavviare o spegnere puoi ripensarci")
                                     : root.t("Logging out, restarting and shutting down begin at once", "Uscita, riavvio e spegnimento cominciano subito")
                on: root.rules.ask === true
                switchEnabled: root.rules.askLocked !== true
                onToggled: on => { kcm.setAsk(on); settle(); }
            }
            Trouble { page: root; place: "ask" }
        }

        Card {
            LinkRow {
                steady: true
                hint: root.t("Scripts at log-out, the messages of each program", "Script all'uscita, i messaggi di ogni programma")
                text: root.t("Advanced autostart", "Avvio avanzato")
                onClicked: kcm.openPage("kcm_autostart")
            }
            Divider {}
            LinkRow {
                steady: true
                hint: root.t("Restart into the settings of the firmware (BIOS)", "Riavvio nelle impostazioni del firmware (BIOS)")
                text: root.t("Advanced session", "Sessione avanzata")
                onClicked: kcm.openPage("kcm_smserver")
            }
            Divider {}
            LinkRow {
                steady: true
                hint: root.t("The small helpers of the desktop, one by one", "I piccoli aiutanti del desktop, uno per uno")
                text: root.t("Background services", "Servizi in background")
                onClicked: kcm.openPage("kcm_kded")
            }
        }
        Item { id: slack; property real room; visible: room > 0; implicitHeight: room }
    }
}
