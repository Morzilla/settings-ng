/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Settings NG, Power & battery (Power, where there is none): how the battery is, the mode, when the screen goes off and the computer sleeps, the
// charge limit, what keeps it awake. What is chosen acts at once; opening the page changes nothing. The rest (dimming,
// scripts, the low battery's steps, the power button) stays on KDE's own page, one click away.

import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

NgPage {
    id: root
    // (the sidebar's name for it)
    title: kcm.parts.battery ? t("Power & battery", "Energia e batteria") : t("Power", "Energia")

    readonly property bool hasBattery: kcm.battery.percent !== undefined
    // (the two columns stay when the batteries cannot be read: what holds without the plug must not go out of sight)
    readonly property bool portable: kcm.portable
    // PowerDevil's profile says which of the two is in use; without it, the plug does
    readonly property string inUse: kcm.profile === "AC" ? "plugged" : kcm.profile.length > 0 ? "battery"
                                  : kcm.battery.plugged === undefined ? "" : kcm.battery.plugged ? "plugged" : "battery"

    // "88 %", as each language writes it
    function percent(value) {
        return value + (italian ? "\u00a0%" : "%");
    }
    // Italian: l'8, l'11, l'80… il 75
    function article(value) {
        return (value === 1 || value === 8 || value === 11 || value >= 80 && value < 90 ? "l'" : "il ") + percent(value);
    }
    function upTo(value) {
        return italian ? (article(value).startsWith("l'") ? "all'" : "al ") + percent(value) : percent(value);
    }
    function minutes(n) {
        return n === 1 ? t("1 minute", "1 minuto") : t("%1 minutes", "%1 minuti").arg(n);
    }
    function hours(n) {
        return n === 1 ? t("1 hour", "1 ora") : t("%1 hours", "%1 ore").arg(n);
    }
    // a length of time in full: "1 ora e 30 minuti"
    function lengthOf(seconds) {
        const parts = [];
        const h = Math.floor(seconds / 3600), m = Math.floor(seconds % 3600 / 60), s = seconds % 60;
        if (h > 0) {
            parts.push(hours(h));
        }
        if (m > 0) {
            parts.push(minutes(m));
        }
        if (s > 0 || parts.length === 0) {
            parts.push(s === 1 ? t("1 second", "1 secondo") : t("%1 seconds", "%1 secondi").arg(s));
        }
        return parts.length > 1 ? parts.slice(0, -1).join(", ") + t(" and ", " e ") + parts[parts.length - 1] : parts[0];
    }

    // the colour of a charge
    function toneOf(percent, goingDown) {
        return !goingDown || percent > 20 ? "#34b27b" : percent > 10 ? "#d98a3a" : "#d95757";
    }
    function advanced() {
        kcm.openPage("kcm_powerdevilprofilesconfig");
    }

    // (what KDE's page changed meanwhile)
    onVisibleChanged: if (visible) kcm.refresh()

    ColumnLayout {
        spacing: Kirigami.Units.largeSpacing

        Empty {
            visible: !kcm.ready && slow.done
            busy: true
            text: root.t("Reading the settings…", "Leggo le impostazioni…")
            // (it takes an instant: no flash of it)
            Timer { id: slow; property bool done; interval: 600; running: true; onTriggered: done = true }
        }

        Notice {
            visible: kcm.ready && !kcm.service
            text: root.t("KDE's power service is not answering. You can choose, and it is kept, but nothing happens until the service is back: usually by itself, or at the next login.",
                         "Il servizio energia di KDE non risponde. Puoi scegliere, e la scelta resta, ma non succede nulla finché il servizio non torna: di solito da solo, o al prossimo accesso.")
        }
        Notice {
            visible: kcm.ready && !kcm.powerKnown && (root.portable || kcm.parts.battery)
            text: root.t("The battery cannot be read now: the system service that knows it (UPower) is not answering. The times below can be chosen all the same.",
                         "Adesso non si riesce a leggere la batteria: il servizio di sistema che la conosce (UPower) non risponde. I tempi qui sotto si possono scegliere lo stesso.")
        }
        BatteryCard {
            visible: kcm.ready && root.hasBattery
            page: root
        }

        ModeCard {
            visible: kcm.ready && choices.length > 1
            page: root
        }

        // (beside what was being changed, or it could be out of view)
        Notice {
            visible: kcm.error === "write" || kcm.error === "back" || kcm.error === "service" && kcm.service
            tint: root.look.bad
            text: kcm.error === "write" ? root.t("It could not be saved: the settings file cannot be written.", "Non si è potuto salvare: il file delle impostazioni non si può scrivere.")
                : kcm.error === "back" ? root.t("It is saved, but the mode or the brightness you had could not be put back: choose it again.", "È salvato, ma la modalità o la luminosità che avevi non si è potuta rimettere: sceglila di nuovo.")
                                        : root.t("It is saved, but the power service did not answer: it may take a new login to act.", "È salvato, ma il servizio energia non ha risposto: potrebbe valere dal prossimo accesso.")
            CloseButton { page: root; onClicked: kcm.dismissError() }
        }

        // what keeps the computer awake: above the times, that wait for it
        Card {
            visible: kcm.ready && kcm.awake.length > 0
            title: root.t("Keeping the computer awake", "Tengono sveglio il computer")
            Repeater {
                model: kcm.awake.length
                delegate: ProgramRow {
                    required property int index
                    readonly property var item: kcm.awake[index] ?? {}
                    icon: item.icon ?? ""
                    name: item.name ?? ""
                    text: (item.screen ? root.t("The screen stays on too", "Anche lo schermo resta acceso") : root.t("The screen may go off, the computer does not sleep", "Lo schermo può spegnersi, il computer non si sospende"))
                          + (item.reason ? " · " + item.reason : "")
                }
            }
        }

        // what happens when nobody uses it: on battery and plugged in
        GridLayout {
            id: pair
            readonly property bool wide: width >= 600
            // (nothing at all that this computer can do)
            readonly property bool some: kcm.can.screen === true || kcm.can.lid === true || kcm.can.sleep === true || ["battery", "plugged"].some(where => (kcm.settings[where]?.action ?? 0) > 1)
            visible: kcm.ready && some
            Layout.fillWidth: true
            columns: wide && root.portable ? 2 : 1
            uniformCellWidths: true
            columnSpacing: Kirigami.Units.largeSpacing
            rowSpacing: Kirigami.Units.largeSpacing
            IdleCard {
                visible: root.portable
                Layout.fillHeight: true
                page: root
                where: "battery"
                stacked: pair.wide
            }
            IdleCard {
                Layout.fillHeight: true
                page: root
                where: "plugged"
                stacked: pair.wide && root.portable
            }
        }

        // the charge limit
        Card {
            id: limit
            readonly property int end: kcm.limit.end ?? 0
            readonly property int start: kcm.limit.start ?? 0
            readonly property bool wrong: (kcm.limit.refused || kcm.limit.failed) === true
            visible: kcm.ready && kcm.limit.supported === true
            SwitchRow {
                id: limitRow
                icon: "battery-080-symbolic"
                tint: "#2f9e6a"
                text: limit.end > 0 ? root.t("Charge only up to %1", "Carica solo fino %1").arg(root.upTo(limit.end)) : root.t("Do not charge to the full", "Non caricare fino in fondo")
                on: kcm.limit.on === true
                busy: kcm.limit.busy === true
                switchEnabled: kcm.limit.busy !== true
                hintColor: limit.wrong ? root.look.bad : root.look.hint
                hint: kcm.limit.partly && !busy ? (limit.wrong ? root.t("One of the batteries did not accept it. ", "Una delle batterie non l'ha accettato. ") : "") + root.t("Now it holds for one battery only.", "Adesso vale per una sola batteria.")
                    : kcm.limit.refused ? root.t("Not changed: the system did not allow it.", "Non è cambiato: il sistema non lo ha permesso.")
                    : kcm.limit.failed ? root.t("Not changed: the computer did not accept it. Try again in a moment.", "Non è cambiato: il computer non l'ha accettato. Riprova tra un momento.")
                    : root.t("A battery that is always full wears out sooner. Good if the computer is mostly plugged in.", "Una batteria sempre piena si consuma prima. Va bene se il computer sta quasi sempre attaccato alla corrente.")
                      + (limit.start > 0 && kcm.limit.on ? root.t(" It charges again under %1.", " Ricomincia a caricare sotto %1.").arg(root.italian ? root.article(limit.start) : root.percent(limit.start)) : "")
                onToggled: on => kcm.setLimit(on)
                onBusyChanged: if (!busy) settle()
            }
            LinkRow {
                visible: !kcm.limit.on && kcm.limit.elsewhere > 0
                hint: root.t("Now it stops at %1, as chosen in “Advanced power”. Turning this on replaces it.", "Adesso si ferma %1, come scelto in «Energia avanzata». Accendendo questo lo sostituisci.").arg(root.upTo(kcm.limit.elsewhere))
                text: root.t("Change", "Cambia")
                onClicked: root.advanced()
            }
        }

        AccessoriesCard {
            visible: kcm.ready && kcm.accessories.length > 0
            page: root
        }

        Card {
            visible: kcm.ready
            GoRow {
                page: root
                hint: root.portable ? root.t("Dimming, keyboard light, what to do when the battery is low, the power button, commands to run", "Attenuare lo schermo, luce della tastiera, cosa fare a batteria scarica, tasto di accensione, comandi da eseguire")
                                      : root.t("Dimming, the power button, commands to run", "Attenuare lo schermo, tasto di accensione, comandi da eseguire")
                text: root.t("Advanced power", "Energia avanzata")
                onClicked: root.advanced()
            }
        }
    }
}
