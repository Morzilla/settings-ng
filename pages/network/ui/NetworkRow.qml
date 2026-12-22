/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A network near you: a click connects, or opens what is needed first (its password) below the name

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Rectangle {
    id: row
    required property var page
    required property string networkName
    required property int bars
    required property int lock // 0 open, 1 a password, 2 a company's
    required property bool wep
    required property bool sae
    required property bool known
    required property int networkState // 0 idle, 1 connecting, 2 connected
    required property bool gone
    required property string connection
    required property string device
    required property string accessPoint

    // What a password is typed for. Behind the same name another card, with a connection of its own, may come first
    // meanwhile: the password is not for that one.
    property var target: here
    readonly property var here: ({ name: networkName, known: known, connection: connection, device: device, accessPoint: accessPoint })
    onHereChanged: Qt.callLater(aim) // (all of it changes, one thing after the other)

    readonly property bool connecting: networkState === 1
    readonly property bool connected: networkState === 2
    readonly property bool open: page.opened === networkName
    readonly property string failure: page.failed === networkName ? page.failure : ""
    // (a known one only asks when its password has been refused, or one wants to write another)
    property bool retype
    readonly property bool wantsPassword: lock === 1 && (!known || failure === "password" || retype)
    readonly property bool trying: connecting && kcm.trying === networkName
    readonly property bool keyed: button.visualFocus
    readonly property string words: trying && !open ? page.attemptWords : connecting ? t("Connecting…", "Mi collego…") : connected ? t("Connected", "Collegato") : gone ? t("No longer in reach", "Non più a portata")
        : known ? t("Known", "Conosciuta") : lock === 2 ? t("Asks for a user name", "Chiede un nome utente") : lock === 0 ? t("Open, without a password", "Aperta, senza password") : ""

    function t(en, it) {
        return page.t(en, it);
    }
    function aim() {
        if (field.text.length === 0 || !target.connection || !here.connection || target.connection === here.connection) {
            target = here;
        }
    }
    function choose() {
        if (connecting || connected || gone) {
            return;
        }
        if (open) {
            close();
        } else if (lock === 2 && !known || wantsPassword) {
            if (failure.length === 0) {
                page.failed = "";
            }
            page.opened = networkName;
        } else {
            tryAgain();
        }
    }
    function tryAgain() {
        if (again.visualFocus) {
            takeFocus();
        }
        page.opened = "";
        page.join(here, "");
    }
    function takeFocus() {
        page.refocus = "";
        button.forceActiveFocus(Qt.TabFocusReason);
    }
    function close() {
        page.opened = "";
        page.failed = "";
        button.forceActiveFocus();
    }
    function send() {
        if (field.acceptableInput && !connecting) {
            retype = true; // (the field stays, whatever comes of it)
            page.join(target, field.text);
        }
    }

    onOpenChanged: {
        if (open) {
            if (wantsPassword) {
                field.forceActiveFocus();
            }
        } else {
            field.text = "";
            aim();
            field.showPassword = false;
            retype = false;
        }
    }
    // (refused: the field stays with what was typed, ready to be put right)
    readonly property bool refused: failure.length > 0 && wantsPassword && !connecting
    onRefusedChanged: if (refused) { field.forceActiveFocus(); field.selectAll(); }

    Layout.fillWidth: true
    implicitHeight: column.implicitHeight
    radius: 10
    color: open ? look.controlColor : "transparent"
    border.color: open ? look.cardEdge : "transparent"
    opacity: gone ? 0.6 : 1

    Look { id: look; around: row }

    ColumnLayout {
        id: column
        width: parent.width
        spacing: 0

        QQC2.AbstractButton {
            id: button
            Layout.fillWidth: true
            implicitHeight: 44
            leftPadding: 12
            rightPadding: 12
            hoverEnabled: true
            text: row.networkName
            Accessible.name: [row.networkName, row.words, row.gone ? "" : row.page.signalWords(row.bars), row.lock === 0 ? "" : row.t("locked", "protetta")].filter(s => s).join(", ")
            Accessible.description: row.wantsPassword ? row.t("Asks for the password", "Chiede la password") : row.lock === 2 && !row.known ? row.t("Says how to set it up", "Dice come impostarla") : row.t("Connects", "Collega")
            onClicked: row.choose()
            Keys.onReturnPressed: clicked()
            Keys.onEnterPressed: clicked()
            Keys.onEscapePressed: event => { if (row.open) row.close(); else event.accepted = false; }
            background: Rectangle {
                radius: 10
                color: button.hovered && !row.open && !row.gone ? look.controlColor : "transparent"
                border.width: button.visualFocus ? 2 : 0
                border.color: look.accent
            }
            contentItem: RowLayout {
                spacing: 12
                Kirigami.Icon {
                    implicitWidth: 22
                    implicitHeight: 22
                    source: row.page.signalIcon(row.bars)
                    isMask: true
                    color: row.connecting || row.connected ? look.accent : look.text
                }
                QQC2.Label {
                    Layout.fillWidth: true
                    text: row.networkName
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    font.weight: row.known ? Font.DemiBold : Font.Normal
                }
                QQC2.Label {
                    text: row.words
                    font: Kirigami.Theme.smallFont
                    color: row.connecting || row.connected ? look.accent : look.hint
                }
                QQC2.BusyIndicator { visible: row.trying; implicitWidth: 20; implicitHeight: 20 }
                QQC2.Button {
                    // (open, the row has its own beside the password)
                    visible: row.trying && !row.open
                    text: row.t("Cancel", "Annulla")
                    Accessible.description: row.networkName
                    onClicked: {
                        if (visualFocus) {
                            row.takeFocus();
                        }
                        kcm.giveUp();
                    }
                }
                Kirigami.Icon {
                    // (always there, so that the words stand in one column)
                    implicitWidth: 16
                    implicitHeight: 16
                    opacity: row.lock === 0 ? 0 : 1
                    source: "object-locked-symbolic"
                    isMask: true
                    color: look.hint
                }
            }
        }

        ColumnLayout {
            visible: row.open
            Layout.fillWidth: true
            Layout.leftMargin: 46
            Layout.rightMargin: 12
            Layout.bottomMargin: 12
            spacing: 8

            RowLayout {
                visible: row.wantsPassword
                Layout.fillWidth: true
                spacing: 8
                Kirigami.PasswordField {
                    id: field
                    Layout.fillWidth: true
                    Layout.maximumWidth: Kirigami.Units.gridUnit * 20
                    readOnly: row.connecting
                    placeholderText: row.t("Password of the network", "Password della rete")
                    // (Qt 6.12 gives screen readers no name for a password's field: only the description comes through)
                    Accessible.name: Accessible.description
                    Accessible.description: row.t("Password of %1", "Password di %1").arg(row.networkName)
                    // (what these networks take: shorter or longer cannot be right)
                    validator: RegularExpressionValidator { regularExpression: row.wep ? /^(?:.{5}|[0-9a-fA-F]{10}|.{13}|[0-9a-fA-F]{26})$/ : row.sae ? /^.+$/ : /^.{8,64}$/ }
                    onAccepted: row.send()
                    Keys.onEscapePressed: row.close()
                }
                QQC2.Button {
                    text: row.t("Connect", "Collega")
                    enabled: field.acceptableInput && !row.connecting
                    onClicked: row.send()
                }
                QQC2.Button {
                    flat: true
                    text: row.t("Cancel", "Annulla")
                    // (the first time it stops the attempt: what was typed stays, to be put right)
                    onClicked: row.trying ? kcm.giveUp() : row.close()
                }
                Item { Layout.fillWidth: true; Layout.preferredWidth: 0 }
            }
            // (one line for all there is to say, so that the page does not jump)
            Hint {
                readonly property bool bad: !row.connecting && !typing && row.failure.length > 0
                readonly property bool typing: row.wantsPassword && !row.wep && !row.sae && field.text.length > 0 && field.text.length < 8
                visible: row.wantsPassword || bad
                font: Kirigami.Theme.defaultFont
                color: bad ? look.bad : look.hint
                Accessible.role: bad ? Accessible.AlertMessage : Accessible.StaticText
                Accessible.name: text
                text: row.connecting ? row.page.attemptWords : typing ? row.t("At least 8 characters", "Almeno 8 caratteri")
                    : bad ? row.page.failureWords(row.failure, row.known)
                    : row.t("At home it is usually on a label under the router.", "A casa di solito è su un'etichetta sotto il router.")
            }
            RowLayout {
                visible: !row.wantsPassword && row.failure.length > 0 && !row.connecting
                spacing: 8
                QQC2.Button {
                    id: again
                    enabled: !row.gone
                    text: row.t("Try again", "Riprova")
                    onClicked: row.tryAgain()
                }
                QQC2.Button {
                    visible: row.lock === 1 && (row.failure === "timeout" || row.failure === "other")
                    enabled: !row.gone
                    text: row.t("Type another password", "Scrivi un'altra password")
                    onClicked: row.retype = true
                }
                QQC2.Button { flat: true; text: row.t("Close", "Chiudi"); onClicked: row.close() }
            }
            LinkRow {
                visible: row.lock === 2 && !row.known && row.failure.length === 0
                hint: row.t("A company's or a university's network: it wants a user name and sometimes a certificate. Whoever runs it can tell you what to write; it goes in the advanced connections, with the + button.",
                            "È la rete di un'azienda o di un'università: vuole un nome utente e a volte un certificato. Chi la gestisce sa dirti cosa scrivere; si fa dalle connessioni avanzate, col tasto +.")
                text: row.t("Advanced connections", "Connessioni avanzate")
                onClicked: row.page.advanced()
            }
        }
    }
}
