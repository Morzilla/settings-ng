/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The date and the hour by hand. What would change is said before it is done, and a large change is asked about.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

ColumnLayout {
    id: panel
    required property NgPage page
    property bool can
    // the clock is set by itself: there is nothing to do by hand
    readonly property bool over: kcm.state === "here" && kcm.automatic.on
    readonly property bool touched: day.touched || hour.touched
    // (the clock goes on meanwhile)
    readonly property var weighed: touched ? (kcm.now, kcm.weigh(day.typed, hour.typed)) : ({})
    readonly property bool wrong: (weighed.problem ?? "").length > 0
    readonly property bool far: !wrong && (weighed.far ?? false)
    property bool asking

    function t(en, it) {
        return page.t(en, it);
    }
    function reset() {
        asking = false;
        day.reset();
        hour.reset();
    }
    function send() {
        if (!touched || wrong || !can) {
            return;
        }
        const sure = asking;
        asking = false;
        // (its button is off meanwhile)
        if (!day.holds) {
            hour.takeFocus();
        }
        // (a large step, or no longer the one that was asked about)
        if (kcm.setTime(day.typed, hour.typed, sure)) {
            asking = true;
            Qt.callLater(() => no.forceActiveFocus(Qt.TabFocusReason));
        }
    }
    // one more touch, and it is another question
    onWeighedChanged: if (!far) asking = false
    // (what was typed stays: the page may only have been left for a moment, or the service be gone)
    onVisibleChanged: if (!visible) asking = false
    onOverChanged: if (over) reset()

    Connections {
        target: kcm
        function onTimeSet() { panel.reset(); }
    }

    Layout.fillWidth: true
    spacing: 12

    Flow {
        Layout.fillWidth: true
        spacing: 20
        StepField {
            id: day
            page: panel.page
            held: !panel.can || panel.asking
            name: panel.t("Date", "Data")
            less: panel.t("The day before", "Il giorno prima")
            more: panel.t("The day after", "Il giorno dopo")
            // (with the hour alone around midnight, the day it falls on)
            follows: (kcm.minute, panel.weighed.date ?? kcm.dateText())
            moved: (text, by) => kcm.dateMoved(text, by)
            wrong: panel.wrong && panel.weighed.field === "date"
            onAccepted: panel.send()
        }
        StepField {
            id: hour
            page: panel.page
            held: !panel.can || panel.asking
            name: panel.t("Time", "Ora")
            less: panel.t("One minute less", "Un minuto in meno")
            more: panel.t("One minute more", "Un minuto in più")
            follows: (kcm.minute, kcm.timeText())
            moved: (text, by) => {
                const days = kcm.daysOver(text, by);
                if (days !== 0 && day.touched) {
                    day.shift(days);
                }
                return kcm.timeMoved(text, by);
            }
            wrong: panel.wrong && panel.weighed.field === "time"
            onAccepted: panel.send()
        }
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 2
        QQC2.Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            color: panel.wrong ? panel.page.look.bad : panel.page.look.text
            Accessible.role: panel.wrong ? Accessible.AlertMessage : Accessible.StaticText
            text: {
                switch (panel.weighed.problem) {
                case "day": return panel.t("This day does not exist: that month is shorter.", "Questo giorno non esiste: quel mese è più corto.");
                case "year": return panel.t("The year must be between 2000 and 2099.", "L'anno deve essere fra il 2000 e il 2099.");
                case "skipped": return panel.t("That day this hour does not exist: the clocks go forward.", "Quel giorno quest'ora non esiste: le lancette vanno avanti.");
                case "unclear": return panel.weighed.field === "date" ? panel.t("Write the date like this: %1", "Scrivi la data così: %1").arg(kcm.dateText())
                                                                      : panel.t("Write the time like this: %1", "Scrivi l'ora così: %1").arg(kcm.timeText());
                }
                if (!panel.touched) {
                    return panel.t("Write the right date and time, or change them with − and +.", "Scrivi la data e l'ora giuste, o cambiale con − e +.");
                }
                return panel.page.clockGoes(panel.weighed.seconds);
            }
        }
        Hint {
            visible: panel.touched && !panel.wrong
            text: panel.t("It will be %1, %2", "Sarà %1, %2").arg(panel.weighed.day ?? "").arg(panel.weighed.time ?? "")
        }
    }

    Notice {
        visible: panel.asking
        stacked: true
        text: (panel.weighed.seconds ?? 0) < 0
            ? panel.t("It is a big step back. Files you save now will look older than they are, and some sites and programs may refuse to work. Change it all the same?", "È un salto indietro grande. I file che salvi sembreranno più vecchi di quello che sono, e alcuni siti e programmi potrebbero non funzionare. Cambio lo stesso?")
            : panel.t("It is a big step forward. If it is wrong, some sites and programs may refuse to work. Change it all the same?", "È un salto avanti grande. Se è sbagliato, alcuni siti e programmi potrebbero non funzionare. Cambio lo stesso?")
        QQC2.Button {
            id: no
            text: panel.t("No, leave it", "No, lascia così")
            Keys.onReturnPressed: click()
            Keys.onEnterPressed: click()
            Keys.onEscapePressed: click()
            onClicked: {
                panel.asking = false;
                hour.takeFocus();
            }
        }
        QQC2.Button {
            enabled: panel.can
            text: panel.t("Yes, change it", "Sì, cambia")
            Keys.onReturnPressed: click()
            Keys.onEnterPressed: click()
            onClicked: panel.send()
        }
    }

    RowLayout {
        visible: panel.touched && !panel.asking
        spacing: 8
        MainButton {
            around: panel.page
            enabled: panel.can && !panel.wrong
            text: panel.t("Set the clock", "Cambia l'ora")
            onClicked: panel.send()
        }
        QQC2.Button {
            enabled: panel.can
            text: panel.t("Never mind", "Lascia stare")
            Keys.onReturnPressed: click()
            Keys.onEnterPressed: click()
            onClicked: {
                panel.reset();
                hour.takeFocus();
            }
        }
        QQC2.BusyIndicator { visible: kcm.busy === "time"; implicitWidth: 24; implicitHeight: 24 }
    }
}
