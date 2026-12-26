/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Settings NG, Bluetooth: your devices, adding one, how this computer shows itself. Everything else (files, what to do
// at login, several adapters, a phone's internet) stays on KDE's own page, one click away.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.bluezqt as BluezQt
import org.kde.plasma.networkmanagement as PlasmaNM
import "headphones.mjs" as Audio
import "kinds.mjs" as Kinds

NgPage {
    id: root

    readonly property bool airplane: PlasmaNM.Configuration.airplaneModeEnabled && !kcm.on
    // (without its adapter too: some computers take it away altogether)
    readonly property bool off: kcm.running && !kcm.on && (kcm.adapters > 0 || BluezQt.Manager.bluetoothBlocked)
    readonly property bool none: kcm.running && !kcm.on && !off
    // the ground of a row that is open (in a dark scheme a control's is too pale for small text)
    readonly property color openColor: look.dark ? Qt.rgba(1, 1, 1, 0.05) : look.controlColor
    // the device whose row is open
    property string opened
    // the device that could not be paired, and why
    property string failed
    property string failedName
    property string failure
    // what BlueZ did not let one change
    property string refused
    // one asked to turn it off with this in use
    property bool cutting

    function isAudio(deviceClass, icon, uuids) {
        return Audio.isAudio(deviceClass, icon, uuids);
    }
    function kindOf(audio, deviceClass, icon, appearance) {
        return Kinds.kindOf(audio, deviceClass, icon, appearance);
    }
    function failureWords(reason) {
        return ({
            silent: t("It does not answer: is it on, near and charged? It may also be connected to another device.", "Non risponde: è acceso, vicino e carico? Forse è collegato a un altro apparecchio."),
            refused: t("The device said no. It may be waiting for a yes on its own screen.", "Il dispositivo ha detto di no. Forse aspetta un sì sul suo schermo."),
            still: t("It has not disconnected. Try again.", "Non si è scollegato. Riprova."),
            unpaired: t("It could not be paired. Make it visible again, as when it is new, then try once more.", "Non si è riusciti ad associarlo. Rendilo di nuovo visibile, come quando è nuovo, poi riprova."),
            code: t("The code does not match, or time ran out. Try again.", "Il codice non corrisponde, o è passato troppo tempo. Riprova."),
            busy: t("It is busy with another request: wait a few seconds and try again.", "È occupato con un'altra richiesta: aspetta qualche secondo e riprova."),
            keys: t("It no longer remembers this computer: forget it, then add it again.", "Non si ricorda più di questo computer: dimenticalo e aggiungilo di nuovo."),
            service: t("It answers, but offers nothing that this computer can use now.", "Risponde, ma non offre nulla che questo computer possa usare adesso."),
            off: t("Bluetooth went off meanwhile.", "Nel frattempo il Bluetooth si è spento."),
            gone: t("It is no longer near: make it visible again, then search.", "Non è più a portata: rendilo di nuovo visibile, poi cerca.")
        })[reason] ?? t("It did not work. Turn the device off and on again, then try once more.", "Non ha funzionato. Spegni e riaccendi il dispositivo, poi riprova.");
    }
    // which mice and keyboards are about to stop
    function cutWords(names) {
        return (names.length > 1 ? t("%1 will stop working at once. Do you have another mouse or keyboard at hand?", "%1 smetteranno subito di funzionare. Hai un altro mouse o un'altra tastiera a portata di mano?")
                                 : t("%1 will stop working at once. Do you have another mouse or keyboard at hand?", "%1 smetterà subito di funzionare. Hai un altro mouse o un'altra tastiera a portata di mano?"))
            .arg(names.map(name => t("“%1”", "«%1»").arg(name)).join(t(" and ", " e ")));
    }
    // (as Plasma's own switch does: also the block of the radio, that lasts when the computer is restarted)
    function turnOn() {
        BluezQt.Manager.bluetoothBlocked = false;
        kcm.turn(true);
    }
    function turnOff() {
        cutting = false;
        kcm.turn(false);
        BluezQt.Manager.bluetoothBlocked = true;
    }
    function askToTurnOff(keyboard) {
        cutting = true;
        if (keyboard) {
            keepOn.forceActiveFocus(Qt.TabFocusReason);
        }
    }
    function search() {
        failed = "";
        helping = false;
        kcm.search();
        lead.follow = true;
        lead.restart();
    }
    function takeSearch() {
        searchButton.forceActiveFocus(Qt.TabFocusReason);
    }
    // the search brings its card up, and goes on doing so while the first devices come, until one scrolls elsewhere
    property bool helping
    Timer {
        id: lead
        property bool follow
        property real place
        interval: 60
        onTriggered: {
            const view = root.flickable;
            const last = Math.max(0, view.contentHeight + view.bottomMargin - view.height);
            const top = add.mapToItem(view.contentItem, 0, 0).y - Kirigami.Units.largeSpacing;
            view.contentY = Math.max(view.contentY, Math.min(top, last));
            place = view.contentY;
        }
    }
    function hasRow(rows, path) {
        for (let i = 0; i < rows.count; ++i) {
            if (rows.itemAt(i)?.path === path) {
                return true;
            }
        }
        return false;
    }

    // what has just opened or gone wrong in a row is brought where one can read it
    function reveal(row) {
        reveals.row = row;
        reveals.restart();
    }
    Timer {
        id: reveals
        property Item row
        // (it takes a moment to be laid out)
        interval: 60
        onTriggered: {
            const view = root.flickable;
            if (!row || !row.visible) {
                return;
            }
            const top = row.mapToItem(view.contentItem, 0, 0).y - Kirigami.Units.largeSpacing;
            const bottom = top + row.height + Kirigami.Units.largeSpacing * 2;
            if (top < view.contentY) {
                view.contentY = Math.max(0, top);
            } else if (bottom > view.contentY + view.height) {
                view.contentY = Math.min(top, bottom - view.height);
            }
        }
    }

    // what the page was telling is old by the time one comes back to it
    onVisibleChanged: {
        if (visible) {
            kcm.refresh();
            return;
        }
        opened = failed = refused = "";
        cutting = false;
        kcm.leave();
    }
    // (nothing says when the computer's own switch moves)
    Timer {
        running: root.visible && kcm.running && !kcm.on
        interval: 1500
        repeat: true
        onTriggered: kcm.refresh()
    }

    Connections {
        target: kcm
        function onPaired(path, name, failure) {
            if (failure.length > 0 && failure !== "half" && failure !== "later") {
                root.failed = path;
                root.failedName = name;
                root.failure = failure;
            }
        }
        function onRefused(what) {
            root.refused = what;
        }
        function onChanged() {
            if (root.cutting && (!kcm.on || kcm.inputsInUse.length === 0)) {
                root.cutting = false;
            }
            if (root.opened.length > 0 && !(root.opened in kcm.knownNow)) {
                root.opened = "";
            }
        }
    }
    Connections {
        target: BluezQt.Manager
        function onBluetoothBlockedChanged() {
            kcm.refresh();
        }
    }

    ColumnLayout {
        spacing: Kirigami.Units.largeSpacing

        Card {
            visible: kcm.waiting.length > 0 && !slowly.running
            // (most times it is there before one could read it)
            Timer { id: slowly; interval: 500; running: true }
            Empty {
                busy: true
                text: kcm.waiting === "start" ? root.t("Starting the Bluetooth service…", "Avvio il servizio Bluetooth…")
                    : kcm.waiting === "silent" ? root.t("The Bluetooth service does not answer", "Il servizio Bluetooth non risponde") : root.t("Looking for Bluetooth…", "Cerco il Bluetooth…")
                hint: kcm.waiting === "silent" ? root.t("I keep trying. If it goes on like this, restart the computer.", "Continuo a provare. Se va avanti così, riavvia il computer.") : ""
            }
        }
        Card {
            visible: kcm.ready && !kcm.running && kcm.waiting.length === 0
            Empty {
                icon: "network-bluetooth-inactive-symbolic"
                text: root.t("The Bluetooth service is not running", "Il servizio Bluetooth non è in funzione")
                hint: root.refused === "service" ? root.t("It did not start. Restarting the computer often helps; if this computer has no Bluetooth, this is how it should be.",
                                                         "Non è partito. Spesso basta riavviare il computer; se questo computer non ha il Bluetooth, è normale che sia così.")
                                                : root.t("Without it no device can connect. Usually it starts by itself with the computer.",
                                                         "Senza, nessun dispositivo può collegarsi. Di solito parte da solo col computer.")
                QQC2.Button { text: root.t("Start it", "Avvialo"); onClicked: { root.refused = ""; kcm.startService(); } }
            }
        }
        Card {
            visible: root.none
            Empty {
                icon: "network-bluetooth-inactive-symbolic"
                text: root.t("I cannot find Bluetooth on this computer", "Non trovo il Bluetooth su questo computer")
                hint: root.t("If it has one, it may be turned off by a key or in the settings that open while the computer starts (BIOS). A small USB Bluetooth adapter works as well.",
                             "Se ce l'ha, può essere spento con un tasto o nelle impostazioni che si aprono all'accensione del computer (BIOS). Va bene anche un piccolo adattatore Bluetooth USB.")
            }
        }

        // on or off
        Card {
            visible: kcm.running && !root.none
            SwitchRow {
                id: main
                text: "Bluetooth"
                title: true
                hint: kcm.turning === "on" ? root.t("Turning on…", "Si accende…") : kcm.turning === "off" ? root.t("Turning off…", "Si spegne…")
                    : kcm.on ? (kcm.connectedCount === 0 ? root.t("On, nothing connected", "Acceso, nessun dispositivo collegato")
                              : kcm.connectedCount === 1 ? root.t("On, one device connected", "Acceso, un dispositivo collegato")
                                                         : root.t("On, %1 devices connected", "Acceso, %1 dispositivi collegati").arg(kcm.connectedCount))
                    : kcm.blocked ? root.t("Kept off by a switch or a key of the computer", "Tenuto spento da un interruttore o un tasto del computer")
                    : root.airplane ? root.t("Off, in airplane mode", "Spento, in modalità aereo") : root.t("Off", "Spento")
                on: kcm.turning === "on" || (kcm.on && kcm.turning !== "off")
                busy: kcm.turning.length > 0
                switchEnabled: kcm.turning.length === 0 && (!kcm.blocked || kcm.on)
                onToggled: on => {
                    if (on) {
                        root.turnOn();
                    } else if (kcm.inputsInUse.length > 0) {
                        settle();
                        root.askToTurnOff(true);
                    } else {
                        root.turnOff();
                    }
                }
            }
            Notice {
                visible: root.cutting
                icon: "input-mouse-symbolic"
                text: root.cutWords(kcm.inputsInUse)
                Keys.onEscapePressed: { root.cutting = false; main.takeFocus(); }
                QQC2.Button { id: keepOn; text: root.t("Leave it on", "Lascialo acceso"); onClicked: { if (visualFocus) main.takeFocus(); root.cutting = false; } }
                QQC2.Button { text: root.t("Turn off", "Spegni"); onClicked: { if (visualFocus) main.takeFocus(); root.turnOff(); } }
            }
            Notice {
                visible: kcm.turnFailed === "off" && !root.cutting
                text: root.t("Bluetooth has not turned off. Try again in a moment; if it goes on like this, restart the computer.", "Il Bluetooth non si è spento. Riprova tra un momento; se va avanti così, riavvia il computer.")
            }
        }

        Card {
            visible: root.off
            Empty {
                busy: kcm.turning === "on"
                icon: root.airplane ? "network-flightmode-on-symbolic" : "network-bluetooth-inactive-symbolic"
                text: busy ? root.t("Turning Bluetooth on…", "Accendo il Bluetooth…") : root.t("Bluetooth is off", "Il Bluetooth è spento")
                hint: busy ? "" : kcm.blocked ? root.t("A switch or a key of the computer keeps it off: look for the one with the antenna or the airplane.",
                                                       "Lo tiene spento un interruttore o un tasto del computer: cerca quello con l'antenna o l'aereo.")
                    : kcm.turnFailed === "on" ? kcm.parts.battery ? root.t("It did not turn on. Many laptops have a key for it, often with an airplane or an antenna on it: press it and try again.",
                                                                                    "Non si è acceso. Molti portatili hanno un tasto apposta, spesso con un aereo o un'antenna: premilo e riprova.")
                                                                           : root.t("It did not turn on. If Bluetooth comes from a small USB adapter, unplug it and plug it in again; or else restart the computer.",
                                                                                    "Non si è acceso. Se il Bluetooth viene da un piccolo adattatore USB, staccalo e riattaccalo; se no, riavvia il computer.")
                    : root.airplane ? root.t("Airplane mode is on. You can turn on Bluetooth alone.", "La modalità aereo è attiva. Puoi accendere solo il Bluetooth.")
                                    : root.t("Turn it on to use headphones, mice, keyboards and phones without a cable.", "Accendilo per usare cuffie, mouse, tastiere e telefoni senza cavo.")
                QQC2.Button {
                    visible: !kcm.blocked && kcm.turning.length === 0
                    text: kcm.turnFailed === "on" ? root.t("Try again", "Riprova") : root.t("Turn Bluetooth on", "Accendi il Bluetooth")
                    onClicked: root.turnOn()
                }
            }
        }

        // the ones this computer knows
        Card {
            visible: kcm.on
            title: root.t("Your devices", "I tuoi dispositivi")
            // (the card where one adds them may be out of sight, below a long list)
            corner: QQC2.Button {
                visible: kcm.known.count > 0
                enabled: Object.keys(kcm.pairing).length === 0
                icon.name: "list-add-symbolic"
                text: root.t("Add", "Aggiungi")
                Accessible.description: root.t("Looks for the devices near", "Cerca i dispositivi vicini")
                onClicked: {
                    if (visualFocus) {
                        root.takeSearch();
                    }
                    root.search();
                }
            }
            ColumnLayout {
                id: mine
                // the row where the keyboard is
                property string keyed
                visible: kcm.known.count > 0
                Layout.fillWidth: true
                Layout.leftMargin: -8
                Layout.rightMargin: -8
                spacing: 2

                HoverHandler { id: overMine }
                Binding { target: kcm.known; property: "held"; value: overMine.hovered || root.opened.length > 0 || mine.keyed.length > 0 }

                Repeater {
                    id: mineRows
                    model: kcm.known
                    delegate: DeviceRow {
                        page: root
                        onKeyedChanged: {
                            if (keyed) {
                                mine.keyed = path;
                            } else if (mine.keyed === path) {
                                mine.keyed = "";
                            }
                        }
                        onForgotten: { main.takeFocus(); kcm.forget(path); }
                        Component.onDestruction: {
                            // (or the list would stay held for a row that is not there)
                            if (mine.keyed === path) {
                                mine.keyed = "";
                            }
                        }
                    }
                }
            }
            Empty {
                visible: kcm.known.count === 0
                icon: "network-bluetooth-symbolic"
                text: root.t("No devices yet", "Ancora nessun dispositivo")
                hint: root.t("Headphones, mice, keyboards, phones: add the first one below.", "Cuffie, mouse, tastiere, telefoni: aggiungi il primo qui sotto.")
            }
            Notice {
                visible: root.refused === "trusted" || root.refused === "name" || root.refused === "forget"
                text: root.refused === "forget" ? root.t("It could not be forgotten. Try again in a moment.", "Non si è potuto dimenticare. Riprova tra un momento.")
                                                : root.t("It could not be changed. Try again in a moment.", "Non si è potuto cambiare. Riprova tra un momento.")
                QQC2.Button { text: root.t("Close", "Chiudi"); onClicked: root.refused = "" }
            }
        }

        // a new one
        Card {
            id: add
            visible: kcm.on
            title: root.t("Add a device", "Aggiungi un dispositivo")
            corner: [
                QQC2.BusyIndicator {
                    visible: kcm.searching
                    implicitWidth: 20
                    implicitHeight: 20
                    Accessible.name: root.t("Searching", "Ricerca in corso")
                },
                QQC2.Button {
                    id: searchButton
                    enabled: Object.keys(kcm.pairing).length === 0
                    icon.name: kcm.searching ? "process-stop-symbolic" : "search-symbolic"
                    text: kcm.searching ? root.t("Stop", "Smetti") : kcm.searchEnd.length > 0 ? root.t("Search again", "Cerca di nuovo") : root.t("Search", "Cerca")
                    Accessible.description: root.t("Looks for the devices near", "Cerca i dispositivi vicini")
                    onClicked: kcm.searching ? kcm.stopSearch() : root.search()
                }
            ]
            // (it stays once it is there, so that the rows below do not move when the search ends)
            readonly property bool begun: kcm.searching || kcm.searchEnd.length > 0 || kcm.nearby.count > 0

            Notice {
                id: lostOne
                onVisibleChanged: if (visible) root.reveal(lostOne)
                visible: root.failed.length > 0 && kcm.nearby.count >= 0 && !root.hasRow(nearRows, root.failed)
                tint: root.look.bad
                text: root.t("“%1”", "«%1»").arg(root.failedName) + ": " + root.failureWords(root.failure)
                QQC2.Button { text: root.t("Close", "Chiudi"); onClicked: root.failed = "" }
            }

            Hint {
                visible: !add.begun
                font: Kirigami.Theme.defaultFont
                text: root.t("Turn it on, keep it near, then search.", "Accendilo, tienilo vicino, poi cerca.")
            }
            // (once there are devices, their rows take its place: what it says is one click away, below them)
            Tips { id: tips; page: root; visible: add.begun && kcm.nearby.count === 0 }
            Divider { visible: tips.visible }

            ColumnLayout {
                id: near
                property string keyed
                readonly property bool asking: Object.keys(kcm.pairing).length > 0
                visible: kcm.nearby.count > 0 || kcm.nameless > 0
                Layout.fillWidth: true
                Layout.leftMargin: -8
                Layout.rightMargin: -8
                spacing: 2

                HoverHandler { id: overNear }
                // (a device just added makes the cards above taller: the rows stay under the pointer all the same)
                readonly property real place: add.y + y
                property real placeBefore
                onPlaceChanged: {
                    if (overNear.hovered) {
                        root.flickable.contentY = Math.max(0, root.flickable.contentY + place - placeBefore);
                        lead.follow = false;
                    }
                    placeBefore = place;
                }
                Binding { target: kcm.nearby; property: "held"; value: overNear.hovered || near.keyed.length > 0 || near.asking || root.failed.length > 0 }

                Connections {
                    target: kcm.nearby
                    function onCountChanged() {
                        lead.follow = lead.follow && kcm.searching && Math.abs(root.flickable.contentY - lead.place) < 1;
                        if (lead.follow && !overNear.hovered) {
                            lead.restart();
                        }
                    }
                }

                Repeater {
                    id: nearRows
                    model: kcm.nearby
                    delegate: NearRow {
                        page: root
                        onKeyedChanged: {
                            if (keyed) {
                                near.keyed = path;
                            } else if (near.keyed === path) {
                                near.keyed = "";
                            }
                        }
                        Component.onDestruction: if (near.keyed === path) near.keyed = "";
                    }
                }
                QQC2.Button {
                    visible: kcm.nameless > 0
                    Layout.alignment: Qt.AlignHCenter
                    Layout.topMargin: 4
                    flat: true
                    icon.name: kcm.showNameless ? "arrow-up-symbolic" : "arrow-down-symbolic"
                    text: kcm.showNameless ? root.t("Hide the ones without a name", "Nascondi quelli senza nome")
                        : kcm.nameless === 1 ? root.t("Show one without a name", "Mostrane uno senza nome") : root.t("Show %1 without a name", "Mostrane %1 senza nome").arg(kcm.nameless)
                    onClicked: kcm.showNameless = !kcm.showNameless
                }
            }
            Kirigami.LinkButton {
                id: help
                visible: kcm.nearby.count > 0 && !root.helping
                activeFocusOnTab: true
                Layout.alignment: Qt.AlignHCenter
                text: root.t("Not there? How to make it visible", "Non lo vedi? Come renderlo visibile")
                onClicked: { root.helping = true; root.reveal(moreTips); }
            }
            Tips { id: moreTips; page: root; visible: kcm.nearby.count > 0 && root.helping }
            Hint {
                id: nothing
                visible: add.begun && !near.visible
                font: Kirigami.Theme.defaultFont
                horizontalAlignment: Text.AlignHCenter
                Layout.topMargin: 6
                Layout.bottomMargin: 6
                text: kcm.searching ? root.t("Searching: they can take half a minute to appear.", "Cerco: possono metterci mezzo minuto a comparire.")
                    : kcm.searchEnd === "failed" ? root.t("The search did not start: turn Bluetooth off and on again, then try again.", "La ricerca non è partita: spegni e riaccendi il Bluetooth, poi riprova.")
                                                 : root.t("Nothing new nearby. Check that the device can be seen, then search again.", "Niente di nuovo qui vicino. Controlla che il dispositivo sia visibile, poi cerca di nuovo.")
            }
        }

        // how the others see this computer
        Card {
            visible: kcm.on
            title: root.t("This computer", "Questo computer")
            NameRow {
                page: root
                hint: root.t("The name that the others see", "Il nome che vedono gli altri")
                name: kcm.computerName
                onSaved: name => { root.refused = ""; kcm.setComputerName(name); }
            }
            SwitchRow {
                id: visibility
                property int remaining
                text: root.t("Visible to others", "Visibile agli altri")
                hint: kcm.visible && remaining > 0 ? root.t("For another %1", "Ancora per %1").arg(Math.floor(remaining / 60) + ":" + String(remaining % 60).padStart(2, "0"))
                    : kcm.visible ? root.t("Whoever is near can find it", "Chi è vicino può trovarlo")
                                  : root.t("For three minutes, when it is the phone that searches for the computer", "Per tre minuti, quando è il telefono a cercare il computer")
                on: kcm.visible
                onToggled: on => { root.refused = ""; kcm.setVisible(on); }
                Timer {
                    running: kcm.visible && kcm.visibleUntil > 0 && root.visible
                    interval: 1000
                    repeat: true
                    triggeredOnStart: true
                    onRunningChanged: if (!running) visibility.remaining = 0
                    onTriggered: visibility.remaining = Math.max(0, Math.round((kcm.visibleUntil - Date.now()) / 1000))
                }
            }
            Notice {
                visible: root.refused === "computer" || root.refused === "visible"
                onVisibleChanged: if (visible) visibility.settle()
                text: root.t("It could not be changed. Try again in a moment.", "Non si è potuto cambiare. Riprova tra un momento.")
                QQC2.Button { text: root.t("Close", "Chiudi"); onClicked: root.refused = "" }
            }
        }

        Card {
            visible: kcm.ready
            GoRow {
                page: root
                hint: (kcm.adapters > 1 ? root.t("This computer has %1 adapters: here you see the one in use. ", "Questo computer ha %1 adattatori: qui vedi quello in uso. ").arg(kcm.adapters) : "")
                    + root.t("Received files, what to do at login, other adapters, a phone's internet", "File ricevuti, cosa fare all'accesso, altri adattatori, internet dal telefono")
                text: root.t("Advanced Bluetooth", "Bluetooth avanzato")
                onClicked: kcm.openPage("kcm_bluetooth")
            }
        }
    }
}
