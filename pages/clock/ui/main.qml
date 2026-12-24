/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Settings NG, Date & time: what time it is and for which city, who sets the clock, where one is. Every change is the
// system's, which asks for the password: the page says so before, and puts nothing away until it is done. The other cities
// of the panel's clock are told as they are, with the place where they change.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

NgPage {
    id: root

    readonly property var place: kcm.place
    readonly property var automatic: kcm.automatic
    readonly property bool here: kcm.state === "here"
    readonly property bool free: here && kcm.busy.length === 0
    // little room for the size of the letters
    readonly property bool narrow: width < letters.height * 34
    FontMetrics { id: letters; font: Kirigami.Theme.defaultFont }

    // "2 hours and 30 minutes"
    function span(minutes) {
        const h = Math.floor(minutes / 60), m = minutes % 60;
        const hours = h === 0 ? "" : h === 1 ? t("an hour", "un'ora") : t("%1 hours", "%1 ore").arg(h);
        const rest = m === 0 ? "" : m === 1 ? t("a minute", "un minuto") : h === 0 && m === 30 ? t("half an hour", "mezz'ora") : t("%1 minutes", "%1 minuti").arg(m);
        return hours && rest ? t("%1 and %2", "%1 e %2").arg(hours).arg(rest) : hours || rest;
    }
    // beside a city: how its hour differs from the one here
    function awayWords(hour) {
        if (hour.minutes === undefined) {
            return "";
        }
        const h = Math.floor(Math.abs(hour.minutes) / 60), m = Math.abs(hour.minutes) % 60;
        const much = [h > 0 ? h + " h" : "", m > 0 ? m + " min" : ""].filter(part => part).join(" ");
        const words = hour.minutes === 0 ? t("same time", "stessa ora") : (hour.minutes > 0 ? t("%1 ahead", "%1 avanti") : t("%1 behind", "%1 indietro")).arg(much);
        // (two days: from one side of the date line to the other)
        const day = { "-2": t("the day before yesterday", "l'altro ieri"), "-1": t("yesterday", "ieri"), "1": t("tomorrow", "domani"), "2": t("the day after tomorrow", "dopodomani") }[hour.day];
        return day ? day + " · " + words : words;
    }
    function clockGoes(seconds) {
        const far = Math.abs(seconds);
        const minutes = Math.round(far / 60);
        if (far < 60) {
            return seconds < 0 ? t("The clock goes back by less than a minute.", "L'orologio va indietro di meno di un minuto.") : t("The clock goes forward by less than a minute.", "L'orologio va avanti di meno di un minuto.");
        }
        let much = span(minutes);
        if (minutes >= 1440) {
            const days = Math.floor(minutes / 1440), hours = Math.floor(minutes % 1440 / 60);
            const years = Math.round(days / 365.25);
            much = days >= 700 ? t("about %1 years", "circa %1 anni").arg(years) : days === 1 ? t("a day", "un giorno") : t("%1 days", "%1 giorni").arg(days);
            if (hours > 0 && days < 30) {
                much = t("%1 and %2", "%1 e %2").arg(much).arg(span(hours * 60));
            }
        }
        return (seconds < 0 ? t("The clock goes back by %1.", "L'orologio va indietro di %1.") : t("The clock goes forward by %1.", "L'orologio va avanti di %1.")).arg(much);
    }
    // "Rome, Central European Time"
    readonly property string placeWords: {
        const parts = [place.city, place.hour].filter(part => part);
        const words = parts.length > 0 ? parts.join(", ") : place.id ?? "";
        return words.charAt(0).toUpperCase() + words.slice(1);
    }
    readonly property string changeWords: {
        const c = kcm.change;
        if (c.minutes === undefined) {
            return "";
        }
        const much = span(Math.abs(c.minutes));
        const day = c.when < 1 ? t("Today", "Oggi") : c.when === 1 ? t("Tomorrow", "Domani") : t("On %1", "%1").arg(c.day.charAt(0).toUpperCase() + c.day.slice(1)) + " " + c.date;
        if (c.when < 0) {
            return (c.minutes > 0 ? t("Today the clocks went forward by %1", "Oggi le lancette sono andate avanti di %1") : t("Today the clocks went back by %1", "Oggi le lancette sono tornate indietro di %1")).arg(much);
        }
        return (c.minutes > 0 ? t("%1 the clocks go forward by %2", "%1 le lancette vanno avanti di %2") : t("%1 the clocks go back by %2", "%1 le lancette tornano indietro di %2")).arg(day).arg(much);
    }

    // sight: the page may be made before it is shown, and stays when another one is
    Component.onCompleted: kcm.watch(visible, root)
    onVisibleChanged: kcm.watch(visible, root)

    Connections {
        target: kcm
        function onSettle() { setsItself.settle(); }
        function onZoneSet() {
            const undoing = undo.activeFocus;
            // (what had the keyboard is gone. Not on "Undo": one more Enter would put the old city back)
            if (search.done() || undoing) {
                Qt.callLater(() => search.takeFocus());
            }
        }
    }

    // about the password: before, and while it may be asked for. It keeps the room of the longer one: what is under it stays
    component AskHint: Item {
        id: ask
        property bool going
        property string rest
        Layout.fillWidth: true
        implicitHeight: Math.max(before.implicitHeight, during.implicitHeight)
        Hint { id: before; width: parent.width; opacity: ask.going ? 0 : 1; Accessible.ignored: ask.going; text: ask.rest }
        Hint {
            id: during
            width: parent.width
            opacity: ask.going ? 1 : 0
            Accessible.ignored: !ask.going
            text: root.t("If a window opens, it is the system asking for the password.", "Se si apre una finestra, è il sistema che chiede la password.")
        }
    }

    // a city of the panel's clock, with its hour: only to look at, so with no ground nor edge, which here mean "press me"
    component CityHour: Item {
        id: city
        required property string modelData
        readonly property var hour: (kcm.minute, kcm.place, kcm.hourIn(modelData))
        width: Math.max(150, inside.implicitWidth)
        height: inside.implicitHeight
        Accessible.role: Accessible.StaticText
        Accessible.name: [name.text, hour.time, away.text].join(", ")
        ColumnLayout {
            id: inside
            anchors { left: parent.left; right: parent.right }
            spacing: 0
            Hint { id: name; text: kcm.cityOf(city.modelData); wrapMode: Text.NoWrap }
            QQC2.Label { text: city.hour.time ?? ""; font.pointSize: Kirigami.Theme.defaultFont.pointSize * 1.5; font.features: { "tnum": 1 } }
            Hint { id: away; text: root.awayWords(city.hour); wrapMode: Text.NoWrap }
        }
    }

    ColumnLayout {
        spacing: Kirigami.Units.largeSpacing

        Notice {
            visible: kcm.state === "none"
            text: root.t("The part of the system that keeps the clock does not answer: here you can only look.", "La parte del sistema che tiene l'orologio non risponde: qui puoi solo guardare.")
            QQC2.Button { text: root.t("Try again", "Riprova"); onClicked: kcm.askAgain() }
        }
        Notice {
            visible: kcm.state === "slow"
            icon: "view-refresh-symbolic"
            tint: root.look.accent
            text: root.t("The part of the system that keeps the clock is slow to answer: a moment.", "La parte del sistema che tiene l'orologio tarda a rispondere: un momento.")
        }

        Card {
            id: nowCard
            spacing: 14
            Accessible.name: root.t("Now", "Adesso")
            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: 6
                Layout.rightMargin: 6
                spacing: 24
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0
                    Accessible.role: Accessible.StaticText
                    // (the minute, not the second: it would never stop talking)
                    Accessible.name: (kcm.minute, kcm.place, [kcm.timeText(), kcm.now.date, root.placeWords].join(", "))
                    Row {
                        spacing: 8
                        QQC2.Label {
                            id: figures
                            text: kcm.now.time
                            font.pointSize: Kirigami.Theme.defaultFont.pointSize * 5.2
                            font.weight: Font.Light
                            font.features: { "tnum": 1 }
                            Accessible.ignored: true
                        }
                        Column {
                            anchors.baseline: figures.baseline
                            baselineOffset: height - 4
                            QQC2.Label { visible: text.length > 0; text: kcm.now.half; font.pointSize: Kirigami.Theme.defaultFont.pointSize * 1.3; Accessible.ignored: true }
                            QQC2.Label {
                                text: kcm.now.seconds
                                color: root.look.hint
                                font.pointSize: Kirigami.Theme.defaultFont.pointSize * 1.7
                                font.features: { "tnum": 1 }
                                Accessible.ignored: true
                            }
                        }
                    }
                    QQC2.Label {
                        Layout.fillWidth: true
                        text: kcm.now.date.charAt(0).toUpperCase() + kcm.now.date.slice(1)
                        font.pointSize: Kirigami.Theme.defaultFont.pointSize * 1.3
                        wrapMode: Text.Wrap
                        Accessible.ignored: true
                    }
                    Hint { Layout.topMargin: 4; text: root.placeWords; font: Kirigami.Theme.defaultFont; Accessible.ignored: true }
                }
                Dial { page: root; visible: !root.narrow }
            }
            Divider { visible: change.visible }
            RowLayout {
                id: change
                visible: root.changeWords.length > 0
                Layout.fillWidth: true
                Layout.leftMargin: 6
                spacing: 12
                Kirigami.Icon { implicitWidth: 22; implicitHeight: 22; isMask: true; color: root.look.hint; source: Qt.resolvedUrl("glyphs/" + ((kcm.change.minutes ?? 0) > 0 ? "forward" : "back") + ".svg") }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0
                    QQC2.Label { Layout.fillWidth: true; wrapMode: Text.Wrap; text: root.changeWords }
                    Hint { visible: kcm.change.when >= 0; text: root.t("When it is %1 it becomes %2. The computer does it by itself", "Quando sono le %1 diventano le %2. Il computer lo fa da solo").arg(kcm.change.from ?? "").arg(kcm.change.to ?? "") }
                }
            }
        }

        Card {
            SwitchRow {
                id: setsItself
                visible: root.automatic.can || !root.here
                title: true
                icon: Qt.resolvedUrl("glyphs/network.svg")
                tint: "#2f8f4e"
                text: root.t("The clock sets itself", "L'ora si regola da sola")
                on: root.automatic.on
                busy: kcm.busy === "automatic"
                patient: true
                ring: true
                switchEnabled: root.free
                hintFont: Kirigami.Theme.defaultFont
                // (the schemes' green is too dark to read on a dark card)
                hintColor: !root.here || busy || !on || !root.automatic.right ? root.look.hint : root.look.dark ? Kirigami.ColorUtils.linearInterpolation(root.look.good, "white", 0.45) : root.look.good
                hint: !root.here ? (kcm.state === "none" ? root.t("It is not known", "Non si sa") : root.t("A moment…", "Un momento…"))
                    : busy ? (kcm.wanted === "on" ? root.t("Turning on…", "Si sta accendendo…") : root.t("Turning off…", "Si sta spegnendo…"))
                    : !on ? root.t("Off: you set the clock", "Spenta: l'orologio lo regoli tu")
                    : root.automatic.right ? root.t("The time is right, checked over the internet", "L'ora è giusta, controllata su internet")
                    : root.t("Waiting for the network: until then the computer goes on with its own time", "Aspetta la rete: fino ad allora il computer va avanti con la sua ora")
                onToggled: on => kcm.setAutomatic(on)
            }
            RowLayout {
                visible: !setsItself.visible
                Layout.fillWidth: true
                spacing: 12
                Tile { icon: Qt.resolvedUrl("glyphs/network.svg"); lit: false }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 1
                    QQC2.Label { text: root.t("Set by hand", "Regolata a mano"); font.weight: Font.DemiBold }
                    Hint { font: Kirigami.Theme.defaultFont; text: root.t("This computer has no program that sets the clock from the internet: with “chrony” it would do it by itself", "Su questo computer manca il programma che regola l'ora da internet: con «chrony» farebbe da solo") }
                }
            }
            Divider { visible: hand.visible }
            HandPanel {
                id: hand
                page: root
                visible: (root.here || touched) && !root.automatic.on
                can: root.free
            }
            Trouble { page: root; what: "automatic" }
            Trouble { page: root; what: "time"; rest: hand.touched ? root.t("What you wrote is still here.", "Quello che hai scritto è ancora qui.") : "" }
            AskHint {
                visible: root.here
                going: kcm.busy === "automatic" || kcm.busy === "time"
                rest: root.t("To change the time or the city, the system may ask for the administrator's password.", "Per cambiare l'ora o la città, il sistema può chiedere la password di amministratore.")
            }
            Divider { visible: windows.visible }
            Hint {
                id: windows
                visible: root.here && root.automatic.windows
                text: root.t("The computer's inner clock is kept on the local time, as Windows does. If you use Windows too, after the clocks change the time may be an hour off until it is set again.", "L'orologio interno del computer segue l'ora locale, come fa Windows. Se usi anche Windows, dopo il cambio dell'ora può essere sbagliata di un'ora finché non si regola.")
            }
        }

        Card {
            title: root.t("Where you are", "Dove sei")
            RowLayout {
                Layout.fillWidth: true
                spacing: 12
                Tile { icon: Qt.resolvedUrl("glyphs/pin.svg"); tint: "#d9772f" }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 1
                    QQC2.Label { Layout.fillWidth: true; wrapMode: Text.Wrap; font.weight: Font.DemiBold; text: root.place.city || (root.place.known ? root.t("No city", "Nessuna città") : root.t("Unknown", "Sconosciuta")) }
                    Hint {
                        font: Kirigami.Theme.defaultFont
                        text: !root.place.known ? root.t("The computer is set to “%1”, which is not known here: choose your city", "Il computer è impostato su «%1», che qui non si conosce: scegli la tua città").arg(root.place.id)
                            : root.place.city ? [root.place.country, root.place.hour].filter(part => part).join(" · ")
                            : root.t("%1: choose your city, and the clocks will change when they should", "%1: scegli la tua città, e l'ora cambierà quando deve").arg(root.placeWords)
                    }
                }
            }
            Notice {
                visible: kcm.before.length > 0
                icon: "edit-undo-symbolic"
                tint: root.look.accent
                text: root.t("Before it was %1.", "Prima era %1.").arg(kcm.before)
                QQC2.Button {
                    id: undo
                    icon.name: "edit-undo-symbolic"
                    enabled: root.free
                    text: root.t("Undo", "Annulla")
                    Accessible.description: root.t("Back to %1", "Torna a %1").arg(kcm.before)
                    Keys.onReturnPressed: click()
                    Keys.onEnterPressed: click()
                    onClicked: kcm.undoZone()
                }
            }
            Trouble { page: root; what: "zone" }
            CitySearch { id: search; page: root; can: root.free }
            AskHint {
                visible: root.here
                going: kcm.busy === "zone"
                rest: root.t("The city changes for everyone who uses this computer.", "La città cambia per tutti quelli che usano questo computer.")
            }
            LinkRow {
                visible: kcm.follows
                steady: true
                hint: root.t("Plasma changes the city by itself when you connect somewhere else.", "Plasma cambia la città da solo quando ti colleghi altrove.")
                text: root.t("Background services", "Servizi in background")
                onClicked: kcm.openPage("kcm_kded")
            }
        }

        Card {
            visible: kcm.panel.cities.length > 0
            title: root.t("Other cities in the panel", "Altre città nel pannello")
            Flow {
                Layout.fillWidth: true
                spacing: 20
                Repeater { model: kcm.panel.cities; delegate: CityHour {} }
            }
            Hint {
                font: Kirigami.Theme.defaultFont
                text: root.t("They are shown by the clock in the panel. To choose them, right-click on it: “Configure Digital Clock…”, then “Time Zones”.", "Le mostra l'orologio del pannello. Per sceglierle, clic destro su di lui: «Configura Orologio digitale…», poi «Fusi orari».")
            }
        }

        Card {
            GoRow {
                page: root
                glyph: "language"
                readonly property var its: kcm.written
                text: root.t("How dates and times are written", "Come si scrivono date e ore")
                hint: (kcm.minute, kcm.place, root.t("%1, %2, the week begins on %3. It is changed in “Language & region”", "%1, %2, la settimana comincia di %3. Si cambia in «Lingua e regione»")
                    .arg(its.twelve ? root.t("12 hours", "12 ore") : root.t("24 hours", "24 ore")).arg(kcm.dateText()).arg(its.week)
                    + (its.later.length > 0 ? root.t(". From the next login as in: %1", ". Dal prossimo accesso come in: %1").arg(its.later) : "")
                    + (kcm.panel.there && kcm.panel.hours > 0 && kcm.panel.hours !== (its.twelve ? 12 : 24) ? root.t(". The clock in the panel is set apart: %1 hours", ". L'orologio del pannello è impostato a parte: %1 ore").arg(kcm.panel.hours) : ""))
                onClicked: kcm.openPage("kcm_regionandlang")
            }
            GoRow {
                page: root
                glyph: "more"
                text: root.t("Advanced date and time", "Data e ora avanzate")
                hint: root.t("KDE's page, with the map of the time zones", "La pagina di KDE, con la mappa dei fusi orari")
                onClicked: kcm.openPage("kcm_clock")
            }
        }
    }
}
