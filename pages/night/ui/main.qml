/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Settings NG, Night light: whether it is on and what it is doing, how warm, when. What is chosen acts at once, and the
// warmth is seen on the screen while it is chosen. The colour by day, the place on the map and how long the change takes
// stay on KDE's two pages.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

NgPage {
    id: root

    readonly property bool here: kcm.state === "here"
    readonly property bool cannot: kcm.state === "none" || kcm.state === "unable"
    readonly property string advancedName: t("Advanced night light", "Luce notturna avanzata")
    readonly property string hoursName: t("Day and night hours", "Orari di giorno e notte")

    // (evening and morning set to the same hour elsewhere)
    readonly property bool never: kcm.when === "own" && kcm.night.from === undefined
    readonly property string status: {
        const at = kcm.until;
        if (never && (kcm.doing === "day" || kcm.doing === "night")) {
            return t("On, but its hour never comes", "Accesa, ma la sua ora non arriva mai");
        }
        switch (kcm.doing) {
        case "off": return t("Off: warm colours in the evening tire the eyes less", "Spenta: di sera i colori caldi stancano meno gli occhi");
        case "paused": return t("Paused", "In pausa");
        case "always": return t("On all day", "Accesa tutto il giorno");
        case "day": return at ? t("Starts at %1", "Si accende alle %1").arg(at) : t("It turns on this evening", "Si accende stasera");
        case "warming": return at ? t("Coming on, complete at %1", "Si sta accendendo, piena alle %1").arg(at) : t("On now", "Accesa adesso");
        case "night": return at ? t("On now, until %1", "Accesa adesso, fino alle %1").arg(at) : t("On now", "Accesa adesso");
        case "cooling": return t("Going off, gone at %1", "Si sta spegnendo, via alle %1").arg(at);
        }
        return kcm.on ? t("On", "Accesa") : t("Off", "Spenta");
    }

    // (what other pages and programs changed meanwhile; and what was being tried goes with the page)
    onVisibleChanged: visible ? kcm.refresh() : kcm.letGo()
    Connections {
        target: Qt.application
        function onStateChanged() {
            if (Qt.application.state !== Qt.ApplicationActive && !warmth.pressed) {
                kcm.letGo();
            }
        }
    }

    ColumnLayout {
        spacing: Kirigami.Units.largeSpacing

        Notice {
            visible: kcm.state === "away"
            icon: "view-refresh-symbolic"
            text: root.t("The desktop is starting again: a moment.", "Il desktop si sta riavviando: un momento.")
        }
        Notice {
            visible: kcm.error.length > 0
            tint: root.look.bad
            text: kcm.error === "write" ? root.t("It could not be saved: the settings file cannot be written.", "Non si è potuto salvare: il file delle impostazioni non si può scrivere.")
                                        : root.t("It is saved, but the desktop has not taken it: it may take a new login to act.", "È salvato, ma il desktop non l'ha preso: potrebbe valere dal prossimo accesso.")
            QQC2.ToolButton {
                icon.name: "window-close-symbolic"
                Accessible.name: root.t("Close", "Chiudi")
                QQC2.ToolTip.text: Accessible.name
                QQC2.ToolTip.visible: hovered
                onClicked: kcm.dismissError()
            }
        }

        // on or off
        Card {
            Accessible.name: main.text
            SwitchRow {
                id: main
                icon: "weather-clear-night-symbolic"
                tint: kcm.doing === "day" || kcm.doing === "paused" || root.cannot ? "#8a7a5c" : "#d08432"
                tileSize: 50
                spacing: 16
                title: true
                ring: true
                text: root.t("Night light", "Luce notturna")
                hint: root.cannot ? root.t("It cannot work here", "Qui non può funzionare") : root.status
                hintFont: Kirigami.Theme.defaultFont
                on: kcm.on
                switchEnabled: !root.cannot && !kcm.locked.includes("Active")
                // (if it does not happen, the switch says how things are)
                onToggled: on => {
                    if (!kcm.turn(on)) {
                        Qt.callLater(settle);
                    }
                }
                readonly property string error: kcm.error
                onErrorChanged: if (error === "unheard") Qt.callLater(settle)
            }
            Hint {
                visible: text.length > 0
                text: kcm.state === "unable" ? root.t("This screen, or its graphics card, does not let its colours be changed.", "Questo schermo, o la sua scheda grafica, non lascia cambiare i colori.")
                    : root.cannot ? root.t("The colours of the screen are changed by the desktop of Plasma on Wayland, which is not answering in this session. What is chosen here is kept for when it is there.",
                                           "I colori dello schermo li cambia il desktop di Plasma su Wayland, che in questa sessione non risponde. Ciò che scegli qui resta per quando c'è.")
                    : kcm.locked.includes("Active") ? root.t("Set by who manages this computer", "Fissato da chi gestisce questo computer")
                    : kcm.doing === "paused" ? root.t("To resume it use its icon in the panel, or close the program that paused it.", "Per farla ripartire usa la sua icona nel pannello, o chiudi il programma che l'ha fermata.")
                    : ""
            }
            LinkRow {
                visible: kcm.on && kcm.when !== "always" && kcm.dayWarmth < 6500
                hint: root.t("By day too the screen is a little warm: it was chosen in “%1”.", "Anche di giorno lo schermo è un po' caldo: è stato scelto in «%1».").arg(root.advancedName)
                text: root.t("Change", "Cambia")
                onClicked: kcm.openPage("kcm_nightlight")
            }
        }

        // how warm
        Card {
            title: root.t("How warm", "Quanto calda")
            corner: [
                QQC2.Label { text: warmth.word; color: root.look.hint }
            ]
            WarmthSlider {
                id: warmth
                page: root
                fixed: kcm.locked.includes("NightTemperature")
            }
            Hint {
                visible: warmth.fixed
                text: root.t("Set by who manages this computer", "Fissato da chi gestisce questo computer")
            }
            Hint {
                visible: root.here && !warmth.fixed
                text: kcm.on ? root.t("While you move it the screen shows the colour, for a moment.", "Mentre lo muovi lo schermo ti mostra il colore, per un momento.")
                             : root.t("While you move it the screen shows the colour; it then applies when the light is on.", "Mentre lo muovi lo schermo ti mostra il colore; vale poi quando accendi la luce.")
            }
            LinkRow {
                visible: warmth.beyond
                hint: warmth.before < warmth.warmest ? root.t("The one chosen in “%1” is warmer than this goes.", "Quella scelta in «%1» è più calda di quanto si può qui.").arg(root.advancedName)
                                                     : root.t("The one chosen in “%1” is so light that it can hardly be seen.", "Quella scelta in «%1» è così leggera che quasi non si vede.").arg(root.advancedName)
                text: root.t("Open", "Apri")
                onClicked: kcm.openPage("kcm_nightlight")
            }
        }

        // when
        Card {
            id: times
            title: root.t("When", "Quando")
            readonly property bool fixed: kcm.locked.includes("Mode") || kcm.locked.includes("Source")
            RowLayout {
                Layout.fillWidth: true
                spacing: 10
                Repeater {
                    id: choices
                    model: ["sunset", "own", "always"]
                    delegate: Choice {
                        id: choice
                        required property string modelData
                        required property int index
                        around: root
                        ratio: 74 / Math.max(74, width - leftPadding - rightPadding)
                        enabled: !times.fixed
                        text: modelData === "sunset" ? root.t("At sunset", "Al tramonto") : modelData === "own" ? root.t("Your hours", "Orari tuoi") : root.t("Always", "Sempre")
                        note: modelData === "sunset" ? root.t("Follows the sun", "Segue il sole") : modelData === "own" ? root.t("From… to…", "Dalle… alle…") : root.t("By day too", "Anche di giorno")
                        chosen: kcm.when === modelData
                        // (the arrows stay among the three)
                        step: way => choices.itemAt(index + way)?.forceActiveFocus(Qt.TabFocusReason)
                        onClicked: if (!chosen) kcm.setWhen(modelData)
                        WhenPicture { anchors.fill: parent; kind: choice.modelData }
                    }
                }
            }
            Hint {
                visible: times.fixed
                text: root.t("Set by who manages this computer", "Fissato da chi gestisce questo computer")
            }

            // the hours of one's own
            GridLayout {
                id: own
                visible: kcm.when === "own"
                Layout.fillWidth: true
                Layout.topMargin: 2
                columnSpacing: 10
                rowSpacing: 6
                columns: 5
                QQC2.Label { text: root.t("From", "Dalle") }
                TimeField {
                    id: evening
                    page: root
                    evening: true
                    other: morning
                    value: kcm.ownEvening
                    enabled: !kcm.locked.includes("SunsetStart")
                }
                QQC2.Label { Layout.leftMargin: 6; text: root.t("to", "alle") }
                TimeField {
                    id: morning
                    page: root
                    evening: false
                    other: evening
                    value: kcm.ownMorning
                    enabled: !kcm.locked.includes("SunriseStart")
                }
                Item { Layout.fillWidth: true }
                readonly property var problems: {
                    const all = [];
                    if (evening.problem === "unclear") {
                        all.push(root.t("The evening: write a time, such as %1.", "La sera: scrivi un'ora, per esempio %1.").arg(kcm.ownEvening));
                    }
                    if (morning.problem === "unclear") {
                        all.push(root.t("The morning: write a time, such as %1.", "La mattina: scrivi un'ora, per esempio %1.").arg(kcm.ownMorning));
                    }
                    const least = kcm.change > 1 ? root.t("%1 minutes", "%1 minuti").arg(kcm.change) : root.t("one minute", "un minuto");
                    if (evening.problem === "close") {
                        all.push(root.t("The evening is too close to the morning: leave more than %1, or change the morning too.", "La sera è troppo vicina alla mattina: lascia più di %1, o cambia anche la mattina.").arg(least));
                    } else if (morning.problem === "close") {
                        all.push(root.t("The morning is too close to the evening: leave more than %1, or change the evening too.", "La mattina è troppo vicina alla sera: lascia più di %1, o cambia anche la sera.").arg(least));
                    }
                    if (evening.problem === "write" || morning.problem === "write") {
                        // (why, is said at the top of the page)
                        all.push(root.t("The new hour was not saved.", "La nuova ora non è stata salvata."));
                    }
                    return all;
                }
                Repeater {
                    model: own.problems
                    Hint {
                        required property string modelData
                        Layout.columnSpan: 5
                        text: modelData
                        color: root.look.bad
                        Accessible.role: Accessible.AlertMessage
                    }
                }
            }

            // where the sun does not help
            LinkRow {
                visible: kcm.when === "sunset" && kcm.place === "nowhere" && !kcm.hoursSilent && (kcm.on || kcm.night.from !== undefined)
                hintColor: root.look.text
                hint: kcm.night.from !== undefined ? root.t("Where you are is not known yet: for now it goes by fixed hours.", "Non si sa ancora dove sei: per ora va a orari fissi.")
                                                   : root.t("Where you are is not known yet, and so neither when the sun sets.", "Non si sa ancora dove sei, e quindi nemmeno quando tramonta.")
                text: root.t("Choose the place", "Scegli il posto")
                onClicked: kcm.openPage("kcm_nighttime")
            }
            Hint {
                visible: kcm.when === "sunset" && kcm.place === "nowhere" && !kcm.on && kcm.night.from === undefined
                text: root.t("The hours of sunset are looked up when you turn it on.", "Gli orari del tramonto si cercano quando la accendi.")
            }
            Hint {
                visible: kcm.when === "sunset" && kcm.place === "polar"
                font: Kirigami.Theme.defaultFont
                text: root.t("Where you are, in these days it never gets quite dark or quite light: it goes by fixed hours.", "Dove sei, in questi giorni non fa mai del tutto buio o del tutto chiaro: va a orari fissi.")
            }

            Hint {
                visible: kcm.lookToo && kcm.when !== "always"
                font: Kirigami.Theme.defaultFont
                text: kcm.on ? root.t("The automatic light and dark look goes by these hours too.", "Con questi orari cambia anche l'aspetto chiaro o scuro automatico.")
                             : root.t("The automatic light and dark look goes by these hours already, with the night light off too.", "L'aspetto chiaro o scuro automatico va già con questi orari, anche a luce notturna spenta.")
            }

            // the day drawn, with the hours of its night
            DayStrip {
                visible: kcm.when !== "always" && kcm.night.from !== undefined
                page: root
            }
            Hint {
                visible: root.never
                color: root.look.warning
                text: root.t("With these hours the night never comes: change one of the two.", "Con questi orari la notte non arriva mai: cambia uno dei due.")
            }
            Hint {
                visible: kcm.hoursSilent && kcm.on
                color: root.look.warning
                text: root.t("Today's hours cannot be found out: for now the last known ones hold. If it goes on, log out and in again, or choose “Always”.", "Non riesco a sapere gli orari di oggi: per ora valgono gli ultimi conosciuti. Se continua, esci e rientra nella sessione, o scegli «Sempre».")
            }
            LinkRow {
                visible: kcm.lookToo && kcm.when === "always"
                hint: root.t("The automatic light and dark look has hours of its own.", "L'aspetto chiaro o scuro automatico va con i suoi orari.")
                text: root.t("Change the times", "Cambia gli orari")
                onClicked: kcm.openPage("kcm_nighttime")
            }
        }

        Card {
            GoRow {
                page: root
                hint: root.t("The colour by day, the exact warmth", "Il colore di giorno, il calore esatto")
                text: root.advancedName
                onClicked: kcm.openPage("kcm_nightlight")
            }
            GoRow {
                page: root
                symbol: "preferences-system-time-symbolic"
                hint: root.t("Your place on the map, how long the change takes", "Il tuo posto sulla mappa, quanto dura il cambio")
                text: root.hoursName
                onClicked: kcm.openPage("kcm_nighttime")
            }
        }
    }
}
