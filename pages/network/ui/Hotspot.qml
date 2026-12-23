/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The computer's own Wi-Fi, for others to use its internet: a switch, a name and a password. Made by Plasma's module,
// with the same name and password as the hotspot of its network applet.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.networkmanagement as PlasmaNM

Card {
    id: card
    required property var page
    readonly property var info: kcm.hotspot
    readonly property bool on: (info.on ?? false) || (info.starting ?? false)
    // the card is on a network, and it is the one that gives internet: it cannot do both
    readonly property bool busy: !on && !page.handler.hotspotSupported
    readonly property bool online: kcm.links.some(link => link.state === "connected")
    // turned on by something else: Plasma's name and password are not its own
    readonly property bool foreign: (info.on ?? false) && !page.handler.hotspotActive && info.path !== stopped
    // (Plasma's own, on its way off)
    property string stopped
    property bool open

    // (a network's name has room for 32 bytes, and an accent takes two)
    function bytesOf(text) {
        return Array.from(text).reduce((sum, c) => sum + (c.codePointAt(0) < 0x80 ? 1 : c.codePointAt(0) < 0x800 ? 2 : c.codePointAt(0) < 0x10000 ? 3 : 4), 0);
    }
    function t(en, it) {
        return page.t(en, it);
    }

    Look { id: look; around: card }

    SwitchRow {
        icon: "network-wireless-hotspot-symbolic"
        tint: "#d9772f"
        text: "Hotspot"
        hint: card.info.on ? card.t("On: the others find it as “%1”", "Attivo: gli altri lo trovano come «%1»").arg(card.info.name ?? "")
            : card.info.starting ? card.t("Starting…", "Si accende…")
            : card.busy ? (card.info.busyWith ? card.t("To share the internet, connect by cable: the Wi‑Fi card is in use for “%1”", "Per condividere internet collegati via cavo: la scheda Wi‑Fi è occupata con «%1»").arg(card.info.busyWith)
                                              : card.t("The Wi‑Fi card is in use", "La scheda Wi‑Fi è occupata"))
            : !card.online ? card.t("This computer has no internet now: connect it by cable to share it", "Ora questo computer non ha internet: collegalo via cavo per condividerlo")
            : card.info.busyWith ? card.t("Turning it on disconnects you from “%1”", "Accendendolo ti scolleghi da «%1»").arg(card.info.busyWith)
                                   + (kcm.links[0].kind === "cable" ? card.t("; the internet stays, by cable", "; internet resta, via cavo") : "")
            : card.t("Share this computer's internet with your phone or others", "Dai internet di questo computer al telefono o ad altri")
        on: card.on
        busy: card.info.starting ?? false
        switchEnabled: !card.busy
        onToggled: on => {
            if (on) {
                card.page.handler.createHotspot();
            } else if (card.page.handler.hotspotActive) {
                card.stopped = card.info.path ?? "";
                card.page.handler.stopHotspot();
            } else {
                // (turned on by something else)
                card.page.refused = "";
                kcm.disconnectLink(card.info.path ?? "");
            }
        }
    }
    Notice {
        visible: card.page.refused.length > 0 && card.page.refused === card.info.path
        text: card.t("It could not be turned off. Try again in a moment.", "Non si è potuto spegnere. Riprova tra un momento.")
    }
    QQC2.Button {
        enabled: !card.busy
        Layout.leftMargin: 38
        flat: true
        text: card.t("Name and password", "Nome e password")
        icon.name: card.open && !card.busy ? "arrow-up-symbolic" : "arrow-down-symbolic"
        checkable: true
        checked: card.open && !card.busy
        onToggled: card.open = checked
    }
    Hint {
        visible: card.open && !card.busy && card.foreign
        Layout.leftMargin: 50
        text: card.t("Something else turned this hotspot on: its password is where it was set up, or in the advanced connections.",
                     "Questo hotspot lo ha acceso qualcos'altro: la sua password è dove è stato impostato, o nelle connessioni avanzate.")
    }
    // (read only when asked for: Plasma makes up a password the first time it is)
    Loader {
        active: card.open && !card.busy && !card.foreign
        visible: active
        Layout.fillWidth: true
        Layout.leftMargin: 50
        sourceComponent: ColumnLayout {
            spacing: 8
            GridLayout {
                Layout.fillWidth: true
                columns: 2
                columnSpacing: 12
                rowSpacing: 8
                QQC2.Label { text: card.t("Name", "Nome"); color: look.hint }
                QQC2.TextField {
                    id: nameField
                    Layout.fillWidth: true
                    Layout.maximumWidth: Kirigami.Units.gridUnit * 18
                    readOnly: card.on
                    text: given.name
                    maximumLength: 32
                    Accessible.name: card.t("Name of the hotspot", "Nome dell'hotspot")
                }
                QQC2.Label { text: "Password"; color: look.hint }
                Kirigami.PasswordField {
                    id: passwordField
                    Layout.fillWidth: true
                    Layout.maximumWidth: Kirigami.Units.gridUnit * 18
                    readOnly: card.on
                    text: given.password
                    maximumLength: 63
                    // (see NetworkRow: the name of a password's field gets lost)
                    Accessible.name: Accessible.description
                    Accessible.description: card.t("Password of the hotspot", "Password dell'hotspot")
                }
            }
            RowLayout {
                id: saver
                property bool saved
                readonly property bool long: card.bytesOf(nameField.text.trim()) > 32
                readonly property bool changed: nameField.text !== given.name || passwordField.text !== given.password
                // (as saved: the settings do not say when they change)
                QtObject {
                    id: given
                    property string name
                    property string password
                    Component.onCompleted: {
                        name = PlasmaNM.Configuration.hotspotName;
                        password = PlasmaNM.Configuration.hotspotPassword;
                    }
                }
                spacing: 10
                QQC2.Button {
                    text: card.t("Save", "Salva")
                    visible: !card.on
                    enabled: saver.changed && nameField.text.trim().length > 0 && !saver.long && passwordField.text.length >= 8
                    onClicked: {
                        PlasmaNM.Configuration.hotspotName = nameField.text.trim();
                        PlasmaNM.Configuration.hotspotPassword = passwordField.text;
                        given.name = nameField.text.trim();
                        given.password = passwordField.text;
                        saver.saved = true;
                    }
                }
                Hint {
                    text: card.on ? card.t("To change them, turn the hotspot off", "Per cambiarli spegni l'hotspot")
                        : saver.long ? card.t("The name is too long: accents and symbols count double or more", "Il nome è troppo lungo: accenti e simboli contano il doppio o più")
                        : passwordField.text.length < 8 ? card.t("At least 8 characters", "Almeno 8 caratteri")
                        : saver.saved && !saver.changed ? card.t("Saved", "Salvati") : ""
                }
            }
        }
    }
}
