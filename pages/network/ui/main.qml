/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Settings NG, Wi-Fi & networks: what you are connected to, the networks near you, the cable, the VPNs, the hotspot.
// Everything else (fixed addresses, hidden and company networks, new VPNs) stays on KDE's own page, one click away.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.networkmanagement as PlasmaNM

NgPage {
    id: root
    // (the sidebar's name for it)
    title: kcm.parts.wifi ? t("Wi‑Fi & networks", "Wi‑Fi e reti") : t("Network", "Rete")

    readonly property bool airplane: PlasmaNM.Configuration.airplaneModeEnabled && !kcm.wifiOn
    readonly property alias handler: nmHandler
    // the row that is open in the list, by name, and what went wrong with it
    property string opened
    property string failed
    property string failure
    // the network whose attempt could not be undone
    property string stuck
    // the network whose old password could not be read, and so is not back
    property var unread: [] // (the names of the networks)
    // the active connection that a code to share has been asked for
    property string sharing
    // what NetworkManager did not let one do: a port's device, or the active connection that stays on
    property string refused
    // where the keyboard goes as soon as it is there: a network's name, or a port's device
    property string refocus
    readonly property color cableTint: "#17877f"
    // what is tried from the list is followed there, in its row; the rest is here, at the top
    readonly property var attempt: kcm.links.find(link => link.state === "connecting" && link.name === kcm.trying) ?? null
    readonly property var links: kcm.links.filter(link => link.path !== attempt?.path)
    property int seconds
    readonly property string attemptWords: stepWords(attempt, seconds)

    function stepWords(link, seconds) {
        const step = link?.step === "password" ? t("Checking the password", "Controllo la password")
                   : link?.step === "address" ? t("Asking for an address", "Chiedo un indirizzo") : t("Connecting", "Mi collego");
        return step + "…" + (link && seconds > 1 ? " " + seconds + " s" : "") + (link && seconds > 20 ? t(" (longer than usual)", " (più del solito)") : "");
    }
    function failureWords(reason, known) {
        return ({
            password: known ? t("The password you had is no longer accepted: it may have been changed.", "La password che avevi non è più accettata: forse è stata cambiata.")
                            : t("Wrong password. Check capitals and numbers, then try again.", "Password sbagliata. Controlla maiuscole e numeri e riprova."),
            timeout: t("The network did not answer: it may be too far, or the password is wrong.", "La rete non ha risposto: forse è lontana, o la password è sbagliata."),
            address: t("The password is right, but the router gave no address. Restarting it often helps.", "La password è giusta, ma il router non ha dato un indirizzo. Spesso basta riavviarlo."),
            gone: t("The network is no longer in reach.", "La rete non è più a portata."),
            start: t("The connection could not start. Try again in a moment.", "Il collegamento non è partito. Riprova tra un momento.")
        })[reason] ?? t("It did not connect. Try again.", "Non si è collegato. Riprova.");
    }
    function rowOf(name) {
        for (let i = 0; i < rows.count; ++i) {
            if (rows.itemAt(i)?.networkName === name) {
                return rows.itemAt(i);
            }
        }
        return null;
    }
    // (what the keyboard was on is about to go away)
    function focusOn(what) {
        refocus = what;
        rowOf(what)?.takeFocus();
        lost.restart();
    }
    // 0 to 4, as Nearby::bars gives it
    function signalWords(bars) {
        return [t("signal very weak", "segnale debolissimo"), t("signal weak", "segnale debole"), t("signal fair", "segnale discreto"),
                t("signal good", "segnale buono"), t("signal excellent", "segnale ottimo")][bars] ?? "";
    }
    function signalIcon(bars) {
        return "network-wireless-connected-" + ["00", "25", "50", "75", "100"][bars ?? 0] + "-symbolic";
    }
    function advanced(uuid) {
        kcm.openPage("kcm_networkmanagement", uuid ?? "");
    }
    function flightOff() {
        PlasmaNM.Configuration.airplaneModeEnabled = false;
        nmHandler.enableWireless(true);
    }

    function join(network, password) {
        failed = "";
        failure = "";
        stuck = "";
        unread = unread.filter(name => name !== network.name);
        if (network.known) {
            kcm.joinSaved(network.name, network.connection, network.device, network.accessPoint, password);
        } else {
            kcm.follow(network.name, network.device);
            nmHandler.addAndActivateConnection(network.device, network.accessPoint, password);
        }
    }

    PlasmaNM.Handler { id: nmHandler }

    Connections {
        target: kcm
        function onJoined(name) {
            root.unread = root.unread.filter(other => other !== name);
            if (root.opened === name) {
                root.opened = "";
            }
        }
        function onJoinFailed(name, reason) {
            root.failed = name;
            root.failure = reason;
            // (without a row the list says it, above its rows)
            if (root.rowOf(name)) {
                root.opened = name;
            }
        }
        function onNotUndone(name) {
            root.stuck = name;
        }
        function onNotPutBack(name) {
            root.unread = root.unread.filter(other => other !== name).concat([name]);
        }
        function onRefused(what) {
            root.refused = what;
        }
    }

    Timer {
        // (as often as Plasma's own applet, and like it only while one looks at it; a hotspot's card cannot scan)
        interval: 15000
        running: root.visible && Qt.application.state === Qt.ApplicationActive && kcm.running && kcm.wifiOn && kcm.trying.length === 0
                 && !kcm.hotspot.on && !kcm.hotspot.starting
        repeat: true
        triggeredOnStart: true
        onTriggered: nmHandler.requestScan()
    }

    Timer {
        running: root.attempt !== null && root.visible
        interval: 1000
        repeat: true
        triggeredOnStart: true
        onTriggered: root.seconds = Math.max(0, Math.round((Date.now() - root.attempt.since) / 1000))
    }
    Timer {
        id: lost
        interval: 2000
        onTriggered: {
            if (root.refocus.length > 0) {
                root.refocus = "";
                const first = rows.itemAt(0);
                if (first) {
                    first.takeFocus();
                } else {
                    wifi.takeFocus();
                }
            }
        }
    }

    ColumnLayout {
        spacing: Kirigami.Units.largeSpacing

        Card {
            visible: !kcm.running
            Empty {
                icon: "network-disconnect-symbolic"
                text: root.t("The network service is not answering", "Il servizio di rete non risponde")
                hint: root.t("Without NetworkManager there is nothing to show here. It usually comes back by itself in a moment; if it does not, restart the computer.",
                             "Senza NetworkManager qui non c'è nulla da mostrare. Di solito torna da solo in un momento; se non torna, riavvia il computer.")
            }
        }

        // what you are connected to
        Card {
            id: now
            visible: kcm.running
            // (with a Wi-Fi card its switch comes first, and says what the card is about)
            title: !kcm.wifiCard && cable.ports.length === 0 && root.links.length > 0 && root.links.every(link => link.kind === "cable") ? root.t("By cable", "Via cavo") : ""
            spacing: 14
            SwitchRow {
                id: wifi
                visible: kcm.wifiCard
                text: "Wi‑Fi"
                title: true
                hint: kcm.wifiBlocked ? root.t("Kept off by a switch or a key of the computer", "Tenuto spento da un interruttore o un tasto del computer")
                    : kcm.wifiOn ? "" : root.airplane ? root.t("Off, in airplane mode", "Spento, in modalità aereo") : root.t("Off", "Spento")
                on: kcm.wifiOn
                switchEnabled: !kcm.wifiBlocked
                onToggled: on => {
                    if (on && root.airplane) {
                        root.flightOff();
                    } else {
                        nmHandler.enableWireless(on);
                    }
                }
            }
            Divider { visible: kcm.wifiCard }
            // (as many as there are, each reading its own: a new list would close the details and lose the focus)
            Repeater {
                model: root.links.length
                delegate: ActiveLink {
                    required property int index
                    page: root
                    link: root.links[index] ?? {}
                    main: index === 0
                }
            }
            RowLayout {
                visible: root.links.length === 0
                Layout.fillWidth: true
                spacing: 12
                Tile { size: 44; icon: kcm.wifiCard ? "network-wireless-disconnected-symbolic" : "network-disconnect-symbolic"; lit: false }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 1
                    QQC2.Label { Layout.fillWidth: true; text: root.t("Not connected", "Non sei collegato"); font.weight: Font.DemiBold; font.pointSize: Kirigami.Theme.defaultFont.pointSize * 1.15 }
                    Hint {
                        font: Kirigami.Theme.defaultFont
                        // (with the Wi-Fi off, the card below says what to do)
                        visible: !kcm.wifiCard || kcm.wifiOn && kcm.nearby.total > 0
                        text: !kcm.wifiCard ? root.t("Plug in the network cable, or a phone by USB", "Attacca il cavo di rete, o un telefono via USB")
                            : kcm.trying.length > 0 ? root.t("Trying “%1”", "Sto provando «%1»").arg(kcm.trying) : root.t("Choose a network below", "Scegli una rete qui sotto")
                    }
                }
            }
        }

        // the networks near you: where there is a card to hear them
        Card {
            visible: kcm.running && (kcm.wifiCard || root.failed.length > 0 || root.stuck.length > 0 || root.unread.length > 0)
            title: root.t("Networks near you", "Reti vicine")
            subtitle: ""
            corner: [
                QQC2.BusyIndicator {
                    visible: nmHandler.scanning && kcm.nearby.total > 0
                    implicitWidth: 20
                    implicitHeight: 20
                    Accessible.name: root.t("Looking for networks", "Sto cercando le reti")
                },
                Kirigami.SearchField {
                    id: search
                    visible: kcm.wifiOn && (kcm.nearby.total > nets.few || text.length > 0)
                    focusSequences: [] // (Ctrl+F belongs to the sidebar's search)
                    Layout.preferredWidth: Kirigami.Units.gridUnit * 10
                    placeholderText: root.t("Search a network", "Cerca una rete")
                }
            ]

            Notice {
                visible: root.failed.length > 0 && root.opened !== root.failed && kcm.running
                tint: root.look.bad
                text: "«" + root.failed + "»: " + root.failureWords(root.failure, false)
                QQC2.Button { text: root.t("Close", "Chiudi"); onClicked: root.failed = "" }
            }
            Notice {
                visible: root.stuck.length > 0 && kcm.running
                tint: root.look.bad
                text: root.t("The attempt with “%1” could not be undone completely: the system did not allow it. You can put it right from the advanced connections.",
                             "Il tentativo con «%1» non si è potuto annullare del tutto: il sistema non lo ha permesso. Puoi sistemare dalle connessioni avanzate.").arg(root.stuck)
                QQC2.Button { text: root.t("Close", "Chiudi"); onClicked: root.stuck = "" }
            }
            Notice {
                visible: root.unread.length > 0 && kcm.running
                tint: root.look.bad
                text: root.t("The password that was saved for “%1” could not be read, so it could not be put back: to connect, type the right one.",
                             "La password salvata per «%1» non si è potuta leggere, quindi non si è potuta rimettere: per collegarti scrivi quella giusta.").arg(root.unread[0] ?? "")
                QQC2.Button { text: root.t("Close", "Chiudi"); onClicked: root.unread = root.unread.slice(1) }
            }
            ColumnLayout {
                id: nets
                readonly property int few: 8
                property bool all: false
                // the row where the keyboard is
                property string keyed
                // (a row that is kept, open, counts also when nothing is heard any more)
                visible: kcm.wifiOn && (kcm.nearby.total > 0 || kcm.nearby.count > 0)
                Layout.fillWidth: true
                Layout.leftMargin: -8
                Layout.rightMargin: -8
                spacing: 2

                HoverHandler { id: pointer }
                Binding { target: kcm.nearby; property: "held"; value: pointer.hovered || root.opened.length > 0 || nets.keyed.length > 0 || kcm.trying.length > 0 }
                Binding { target: kcm.nearby; property: "filter"; value: search.text.trim() }
                Binding { target: kcm.nearby; property: "most"; value: nets.all || search.text.trim().length > 0 ? 0 : nets.few }

                Repeater {
                    id: rows
                    model: kcm.nearby
                    delegate: NetworkRow {
                        page: root
                        onKeyedChanged: {
                            if (keyed) {
                                nets.keyed = networkName;
                            } else if (nets.keyed === networkName) {
                                nets.keyed = "";
                            }
                        }
                        Component.onCompleted: if (root.refocus === networkName) takeFocus();
                        Component.onDestruction: {
                            if (nets.keyed === networkName) {
                                nets.keyed = "";
                            }
                            // (or the list would stay held for a row that is not there)
                            if (root.opened === networkName) {
                                root.opened = "";
                            }
                        }
                    }
                }
                Hint {
                    visible: kcm.nearby.count === 0
                    Layout.margins: 8
                    text: search.text.trim().length > 0 ? root.t("No network with this name is near", "Nessuna rete vicina con questo nome")
                                                        : root.t("No other network is near", "Nessun'altra rete vicina")
                }
                QQC2.Button {
                    visible: search.text.trim().length === 0 && (nets.all || kcm.nearby.matches > kcm.nearby.count)
                    Layout.alignment: Qt.AlignHCenter
                    Layout.topMargin: 4
                    flat: true
                    icon.name: nets.all ? "arrow-up-symbolic" : "arrow-down-symbolic"
                    text: nets.all ? root.t("Show fewer", "Mostrane meno") : root.t("Show %1 more", "Mostrane altre %1").arg(kcm.nearby.matches - kcm.nearby.count)
                    onClicked: nets.all = !nets.all
                }
            }

            Empty {
                visible: kcm.wifiCard && !kcm.wifiOn && root.airplane
                icon: "network-flightmode-on-symbolic"
                text: root.t("Airplane mode is on", "La modalità aereo è attiva")
                hint: root.t("Every radio of the computer is off. Bluetooth stays off until you turn it on.", "Le radio del computer sono tutte spente. Il Bluetooth resta spento finché non lo accendi.")
                QQC2.Button { text: root.t("Leave airplane mode", "Esci dalla modalità aereo"); onClicked: root.flightOff() }
            }
            Empty {
                visible: kcm.wifiCard && !kcm.wifiOn && !root.airplane
                icon: "network-wireless-disconnected-symbolic"
                text: root.t("The Wi‑Fi is off", "Il Wi‑Fi è spento")
                hint: kcm.wifiBlocked ? root.t("A switch or a key of the computer keeps it off: look for the one with the antenna or the airplane.",
                                               "Lo tiene spento un interruttore o un tasto del computer: cerca quello con l'antenna o l'aereo.")
                                      : root.t("Turn it on to see the networks near you.", "Accendilo per vedere le reti vicine.")
                QQC2.Button { visible: !kcm.wifiBlocked; text: root.t("Turn the Wi‑Fi on", "Accendi il Wi‑Fi"); onClicked: nmHandler.enableWireless(true) }
            }
            Empty {
                readonly property bool looking: nmHandler.scanning || patience.running
                visible: kcm.wifiCard && kcm.wifiOn && !nets.visible
                busy: looking
                icon: "network-wireless-disconnected-symbolic"
                text: looking ? root.t("Looking for networks…", "Cerco le reti…") : root.t("No networks here", "Qui non ci sono reti")
                hint: looking ? "" : root.t("Move closer to the router, or check that it is on.", "Avvicinati al router o controlla che sia acceso.")
                onVisibleChanged: if (visible) patience.restart()
                // (a card just turned on takes a while before it hears anything)
                Timer { id: patience; interval: 6000; running: true }
                QQC2.Button { visible: !parent.parent.looking; text: root.t("Search again", "Cerca di nuovo"); onClicked: { patience.restart(); nmHandler.requestScan(); } }
            }
        }

        // the ports for a cable that are not in use: those that are, are at the top
        Card {
            id: cable
            readonly property var ports: kcm.ports.filter(port => port.state === "off" || port.state === "unplugged")
            visible: kcm.running && ports.length > 0
            title: root.t("By cable", "Via cavo")
            Repeater {
                model: cable.ports.length
                delegate: RowLayout {
                    id: port
                    required property int index
                    readonly property var info: cable.ports[index] ?? {}
                    Layout.fillWidth: true
                    spacing: 12
                    Tile { icon: "network-wired-symbolic"; lit: false }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 1
                        QQC2.Label {
                            Layout.fillWidth: true
                            text: port.info.state === "off" ? root.t("Plugged in, but not in use", "Attaccato, ma non in uso") : root.t("No cable plugged in", "Nessun cavo attaccato")
                        }
                        Hint {
                            readonly property bool refused: root.refused.length > 0 && root.refused === port.info.device
                            visible: text.length > 0
                            // (the card's name only serves to tell two of them apart)
                            text: refused ? root.t("It could not be connected: the system did not allow it", "Non si è potuto collegare: il sistema non lo ha permesso") : kcm.ports.length > 1 ? port.info.card ?? "" : ""
                            color: refused ? root.look.bad : root.look.hint
                        }
                    }
                    QQC2.Button {
                        visible: port.info.state === "off"
                        text: root.t("Connect", "Collega")
                        onClicked: {
                            root.refused = "";
                            if (visualFocus) {
                                root.refocus = port.info.device;
                            }
                            kcm.connectPort(port.info.device);
                        }
                    }
                }
            }
        }

        // VPN
        Card {
            visible: kcm.running && kcm.vpns.length > 0
            title: "VPN"
            subtitle: root.t("Reach another network as if you were there", "Entrare in un'altra rete come se fossi lì")
            Repeater {
                model: kcm.vpns.length
                delegate: SwitchRow {
                    id: vpn
                    readonly property bool stuck: root.refused.length > 0 && root.refused === info.path
                    required property int index
                    readonly property var info: kcm.vpns[index] ?? {}
                    icon: "network-vpn-symbolic"
                    tint: "#2f9e6a"
                    text: info.name ?? ""
                    hint: stuck ? root.t("It could not be turned off. Try again in a moment.", "Non si è potuta spegnere. Riprova tra un momento.")
                        : info.state === "on" ? root.t("On", "Attiva") + " · " + info.kind
                        : info.state === "connecting" ? root.t("Connecting…", "Collegamento in corso…")
                        : info.error === "password" ? root.t("Name or password not accepted", "Nome o password non accettati")
                        : info.error === "timeout" ? root.t("The other side does not answer", "L'altro capo non risponde")
                        : info.error === "start" && info.kind !== "WireGuard" ? root.t("It did not start: the support for this kind of VPN may be missing", "Non è partita: forse manca il supporto per questo tipo di VPN")
                        : info.error ? root.t("It did not connect", "Non si è collegata") : info.kind ?? ""
                    hintColor: stuck || info.error && info.state === "off" ? root.look.bad : root.look.hint
                    on: info.state === "on" || info.state === "connecting"
                    busy: info.state === "connecting"
                    onStuckChanged: if (stuck) settle()
                    onToggled: on => {
                        root.refused = "";
                        if (on) {
                            kcm.vpnAsked(info.uuid);
                            nmHandler.activateConnection(info.connection, "/", "/");
                        } else {
                            kcm.disconnectLink(info.path ?? "");
                        }
                    }
                }
            }
        }

        Hint {
            visible: kcm.running && !kcm.wifiCard
            Layout.leftMargin: 16
            Layout.rightMargin: 16
            text: root.t("This computer has no Wi‑Fi, or its card is not recognised. A phone plugged in by USB can give it a connection too.", "Questo computer non ha il Wi‑Fi, o la sua scheda non è riconosciuta. Anche un telefono attaccato via USB può dargli una connessione.")
        }

        Hotspot {
            visible: kcm.running && kcm.wifiOn && (kcm.hotspot.can ?? false)
            page: root
        }

        Card {
            GoRow {
                page: root
                hint: root.t("Hidden and company networks, new VPNs, fixed addresses, DNS, networks used in the past", "Reti nascoste o aziendali, nuove VPN, indirizzi fissi, DNS, reti usate in passato")
                text: root.t("Advanced connections", "Connessioni avanzate")
                onClicked: root.advanced()
            }
        }
    }
}
