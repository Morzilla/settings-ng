/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// One connection in use, or being made: its name, how it is doing, the way out of it; its details, on request

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

ColumnLayout {
    id: row
    required property var page
    required property var link
    // the one that internet goes through
    property bool main
    property bool open
    // the connection that one is asked about forgetting: another may take this row meanwhile
    property string asking
    property string code
    property string codePassword
    property bool noCode

    readonly property bool connecting: link.state === "connecting"
    readonly property bool connected: link.state === "connected"
    readonly property bool offline: connected && main && (kcm.internet === "none" || kcm.internet === "limited")
    readonly property bool portal: connected && main && kcm.internet === "portal"
    property int seconds

    function t(en, it) {
        return page.t(en, it);
    }

    function tidy() {
        asking = "";
        code = "";
        codePassword = "";
        noCode = false;
        if (page.sharing === path) {
            page.sharing = "";
        }
        refused.visible = false;
    }
    function forgetOrNot(yes) {
        const which = asking;
        const keyboard = keep.visualFocus || sure.visualFocus;
        asking = "";
        if (yes && which === link.connection) {
            if (keyboard) {
                page.focusOn(link.name);
            }
            page.handler.removeConnection(which);
        } else if (keyboard) {
            forget.forceActiveFocus(Qt.TabFocusReason);
        }
    }

    // (the row is a place in the list: with another connection in it, nothing of the one before stays)
    readonly property string path: link.path ?? ""
    onPathChanged: { open = false; tidy(); }
    onConnectedChanged: if (!connected) { open = false; tidy(); }
    onOpenChanged: tidy()
    Component.onCompleted: if (page.refocus.length > 0 && page.refocus === link.device) { page.refocus = ""; leave.forceActiveFocus(Qt.TabFocusReason); }

    Layout.fillWidth: true
    spacing: 12

    Look { id: look; around: row }

    Timer {
        running: row.connecting && row.visible
        interval: 1000
        repeat: true
        triggeredOnStart: true
        onTriggered: row.seconds = Math.max(0, Math.round((Date.now() - row.link.since) / 1000))
    }

    Connections {
        target: row.page.handler
        function onWifiCodeReceived(data, ssid, password) {
            // (every row hears it, and two may have the same name: Plasma answers the last request only)
            if (row.open && row.page.sharing === row.path) {
                row.page.sharing = "";
                // (without the password, as with a closed wallet, Plasma gives a code that lets nobody in)
                row.noCode = data.length === 0 || ((row.link.locked ?? false) && !password);
                row.code = row.noCode ? "" : data;
                row.codePassword = row.noCode ? "" : password ?? "";
            }
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 12
        Tile {
            size: 44
            lit: row.connected
            tint: row.link.kind === "cable" ? row.page.cableTint : "#3f8fd9"
            icon: row.link.kind === "cable" ? "network-wired-symbolic" : row.link.kind === "phone" ? "smartphone-symbolic" : row.page.signalIcon(row.link.bars)
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 1
            QQC2.Label {
                Layout.fillWidth: true
                text: row.link.name ?? ""
                textFormat: Text.PlainText
                font.weight: Font.DemiBold
                font.pointSize: Kirigami.Theme.defaultFont.pointSize * 1.15
                elide: Text.ElideRight
            }
            Hint {
                font: Kirigami.Theme.defaultFont
                color: row.connected && !row.offline && !row.portal ? look.accent : look.hint
                text: {
                    if (row.connecting) {
                        return row.page.stepWords(row.link, row.seconds);
                    }
                    if (!row.connected) {
                        return row.t("Disconnecting…", "Mi scollego…");
                    }
                    const how = row.link.kind === "wifi" ? row.page.signalWords(row.link.bars) : row.link.kind === "cable" ? row.t("by cable", "via cavo") : row.t("by phone", "col telefono");
                    return row.t("Connected", "Collegato") + (row.offline ? row.t(", without internet", ", senza internet") : "") + " · " + how;
                }
            }
        }
        QQC2.BusyIndicator { visible: row.connecting; implicitWidth: 24; implicitHeight: 24 }
        QQC2.Button {
            visible: row.connected
            flat: true
            text: row.t("Details", "Dettagli")
            icon.name: row.open ? "arrow-up-symbolic" : "arrow-down-symbolic"
            checkable: true
            checked: row.open
            Accessible.description: row.link.name ?? ""
            onToggled: row.open = checked
        }
        QQC2.Button {
            id: leave
            visible: row.connected || row.connecting
            text: row.connecting ? row.t("Cancel", "Annulla") : row.t("Disconnect", "Scollega")
            Accessible.description: row.link.name ?? ""
            onClicked: {
                if (visualFocus) {
                    row.page.focusOn(row.link.name);
                }
                row.page.handler.deactivateConnection(row.link.connection, row.link.device);
            }
        }
    }

    Notice {
        visible: row.portal
        icon: "dialog-password-symbolic"
        tint: look.accent
        text: row.t("To use the internet this network wants you to sign in on its page.", "Per usare internet questa rete vuole che tu acceda dalla sua pagina.")
        QQC2.Button {
            text: row.t("Open the page", "Apri la pagina")
            onClicked: Qt.openUrlExternally(kcm.signInPage || "http://neverssl.com")
        }
    }
    Notice {
        visible: row.offline
        text: row.link.kind === "cable" ? row.t("The cable works, but the internet cannot be reached. The router may need a restart.", "Il cavo funziona, ma internet non si raggiunge. Forse il router va riavviato.")
                                        : row.t("The Wi‑Fi works, but the internet cannot be reached. The router may need a restart.", "Il Wi‑Fi funziona, ma internet non si raggiunge. Forse il router va riavviato.")
        QQC2.Button { text: row.t("Check again", "Ricontrolla"); onClicked: kcm.checkInternet() }
    }

    // the details
    ColumnLayout {
        visible: row.open
        Layout.fillWidth: true
        Layout.leftMargin: 56
        spacing: 10

        SwitchRow {
            id: auto
            text: row.t("Connect by itself", "Collegati da solo")
            hint: row.link.kind === "cable" ? row.t("As soon as the cable is plugged in", "Appena attacchi il cavo") : row.t("Whenever this network is near", "Ogni volta che questa rete è a portata")
            on: row.link.autoconnect ?? false
            onToggled: on => kcm.setOption(row.link.connection, "autoconnect", on)
        }
        SwitchRow {
            id: limited
            text: row.t("Limited data", "Dati limitati")
            hint: row.t("Updates wait for another network; for a phone's hotspot, for example", "Gli aggiornamenti aspettano un'altra rete; per l'hotspot di un telefono, per esempio")
            on: row.link.metered ?? false
            onToggled: on => kcm.setOption(row.link.connection, "metered", on)
        }
        Notice {
            id: refused
            visible: false
            text: row.t("It could not be changed. Try from the advanced connections.", "Non si è potuto cambiare. Prova dalle connessioni avanzate.")
            Connections {
                target: kcm
                enabled: row.open
                function onOptionFailed() {
                    auto.settle();
                    limited.settle();
                    refused.visible = true;
                }
            }
        }

        Divider {}
        RowLayout {
            visible: row.asking.length === 0
            Layout.fillWidth: true
            spacing: 8
            QQC2.Button {
                visible: row.link.shareable ?? false
                icon.name: "view-barcode-qr"
                text: row.code.length > 0 ? row.t("Hide the code", "Nascondi il codice") : row.t("Share with a code", "Condividi con un codice")
                onClicked: {
                    row.noCode = false;
                    if (row.code.length > 0) {
                        row.code = "";
                        row.codePassword = "";
                    } else {
                        row.page.sharing = row.path;
                        row.page.handler.requestWifiCode(row.link.connection, row.link.name, row.link.security);
                    }
                }
            }
            QQC2.Button {
                id: forget
                visible: row.link.kind !== "cable"
                icon.name: "edit-delete-symbolic"
                text: row.t("Forget", "Dimentica")
                onClicked: { row.asking = row.link.connection; keep.forceActiveFocus(Qt.TabFocusReason); }
            }
            Item { Layout.fillWidth: true }
            Kirigami.LinkButton {
                activeFocusOnTab: true
                text: row.t("All its settings", "Tutte le sue impostazioni")
                onClicked: row.page.advanced(row.link.uuid)
            }
        }
        Notice {
            visible: row.asking.length > 0
            Keys.onEscapePressed: row.forgetOrNot(false)
            icon: "edit-delete-symbolic"
            tint: look.bad
            text: row.t("Forget “%1”? You will be disconnected, and to come back you will need its password.", "Dimenticare «%1»? Ti scolleghi, e per tornarci servirà la sua password.").arg(row.link.name ?? "")
            QQC2.Button { id: keep; text: row.t("Keep it", "Tienila"); onClicked: row.forgetOrNot(false) }
            QQC2.Button { id: sure; text: row.t("Forget", "Dimentica"); onClicked: row.forgetOrNot(true) }
        }
        Notice {
            visible: row.noCode
            text: row.t("The password could not be read. If the wallet asks for its own, type it, then try again.", "Non si è potuta leggere la password. Se il portafoglio chiede la sua, scrivila e poi riprova.")
        }
        WifiCode {
            visible: row.code.length > 0
            page: row.page
            code: row.code
            password: row.codePassword
        }

        Divider { visible: row.link.facts?.length > 0 }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            Repeater {
                model: row.link.facts?.length ?? 0
                delegate: Fact {
                    required property int index
                    readonly property var info: row.link.facts?.[index] ?? {}
                    name: ({ address: row.t("Address", "Indirizzo"), router: "Router", dns: "DNS",
                             speed: row.t("Speed", "Velocità"), security: row.t("Protection", "Protezione") })[info.id] ?? ""
                    value: info.id !== "security" ? info.value ?? ""
                         : info.value === "open" ? row.t("None: who is near can listen in", "Nessuna: chi è vicino può ascoltare")
                         : info.value === "owe" ? row.t("Encrypted, without a password", "Cifrata, senza password")
                         : info.value === "wep" ? row.t("WEP, old and easy to break", "WEP, vecchia e facile da forzare") : info.value ?? ""
                    copyable: info.id !== "speed" && info.id !== "security"
                    copyText: row.t("Copy", "Copia")
                    copiedText: row.t("Copied", "Copiato")
                    onCopied: kcm.copy(value)
                }
            }
        }
    }
}
