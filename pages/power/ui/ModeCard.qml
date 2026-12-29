/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The mode: to save, balanced or fast, those the computer has; and in words what limits it, or who keeps it

import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Card {
    id: card
    required property NgPage page
    readonly property var modes: kcm.modes
    readonly property var words: ({
        "power-saver": { icon: "glyphs/leaf.svg", tint: "#2f9e6a", name: page.t("Saving", "Risparmio"), note: page.portable ? page.t("Lasts longer, a little slower", "Dura di più, un po' più lento") : page.t("Uses less, a little slower", "Consuma meno, un po' più lento") },
        "balanced": { icon: "glyphs/gauge.svg", tint: "#3f8fd9", name: page.t("Balanced", "Bilanciata"), note: page.t("For every day", "Per tutti i giorni") },
        "performance": { icon: "glyphs/bolt.svg", tint: "#d9772f", name: page.t("Performance", "Prestazioni"), note: page.t("Faster, and it uses more", "Più veloce, consuma di più") }
    })
    readonly property var choices: ["power-saver", "balanced", "performance"].filter(mode => (modes.choices ?? []).includes(mode))
    readonly property string now: modes.asked || modes.now || ""
    readonly property string barred: modes.barred ?? ""
    readonly property string slowed: modes.now === "performance" ? modes.slowed ?? "" : ""
    readonly property var holds: (modes.holds ?? []).filter(hold => hold.mode === modes.now)
    // the one it goes to by itself, on battery or plugged in
    function fixed(where) {
        const mode = kcm.settings[where]?.mode ?? "";
        return choices.includes(mode) ? words[mode].name : "";
    }
    readonly property string onBattery: page.portable ? fixed("battery") : ""
    readonly property string onPlug: fixed("plugged")

    title: page.t("Mode", "Modalità")

    RowLayout {
        Layout.fillWidth: true
        spacing: 10
        Repeater {
            id: all
            model: card.choices
            delegate: ModeChoice {
                required property string modelData
                required property int index
                readonly property bool out: modelData === "performance" && card.barred.length > 0
                page: card.page
                glyph: Qt.resolvedUrl(card.words[modelData].icon)
                tint: card.words[modelData].tint
                text: card.words[modelData].name
                note: out ? page.t("Not available now", "Adesso non disponibile") : card.words[modelData].note
                chosen: card.now === modelData
                busy: card.modes.asked === modelData
                barred: out
                onStepped: by => all.itemAt(index + by)?.forceActiveFocus(Qt.TabFocusReason)
                onClicked: if (!chosen && !out) kcm.setMode(modelData)
            }
        }
    }
    Notice {
        visible: card.modes.failed === true
        tint: card.page.look.bad
        text: card.page.t("The mode did not change: the system did not accept it.", "La modalità non è cambiata: il sistema non l'ha accettata.")
        CloseButton { page: card.page; onClicked: kcm.dismissError() }
    }
    Hint {
        visible: text.length > 0
        text: {
            const reason = card.barred || card.slowed;
            if (!reason) {
                return "";
            }
            const why = reason === "lap-detected" ? card.page.t("the computer seems to be on your lap, and must not get too hot", "il computer sembra appoggiato sulle gambe, e non deve scaldare troppo")
                      : reason === "high-operating-temperature" ? card.page.t("the computer is too hot", "il computer è troppo caldo") : "";
            // (that it cannot be had is said in the choice)
            return card.barred.length > 0 ? (why ? why.charAt(0).toUpperCase() + why.slice(1) + "." : "")
                                          : (why ? card.page.t("It is going slower than it could: %1.", "Sta andando più piano di quanto potrebbe: %1.").arg(why) : card.page.t("It is going slower than it could: the computer is limiting itself.", "Sta andando più piano di quanto potrebbe: il computer si sta limitando da solo."));
        }
    }
    Repeater {
        model: card.holds.length
        delegate: ProgramRow {
            required property int index
            readonly property var hold: card.holds[index] ?? {}
            icon: hold.icon ?? ""
            name: card.page.t("%1 asked for this mode", "%1 ha chiesto questa modalità").arg(hold.name || card.page.t("A program", "Un programma"))
            text: (hold.reason ? hold.reason + " · " : "") + card.page.t("It lasts until the program is done, or until you choose another", "Dura finché il programma non ha finito, o finché non ne scegli un'altra")
        }
    }
    LinkRow {
        visible: hint.length > 0
        // (or one would wonder why the mode does not stay as it was chosen)
        text: card.page.t("Change", "Cambia")
        onClicked: card.page.advanced()
        hint: card.onBattery && card.onPlug ? card.page.t("It changes by itself: “%1” on battery, “%2” when plugged in. That is set in “Advanced power”.", "Cambia da sola: «%1» a batteria, «%2» con la corrente. Si imposta in «Energia avanzata».").arg(card.onBattery).arg(card.onPlug)
            : card.onBattery ? card.page.t("On battery it goes to “%1” by itself. That is set in “Advanced power”.", "A batteria passa da sola a «%1». Si imposta in «Energia avanzata».").arg(card.onBattery)
            : card.onPlug && card.page.portable ? card.page.t("When plugged in it goes to “%1” by itself. That is set in “Advanced power”.", "Con la corrente passa da sola a «%1». Si imposta in «Energia avanzata».").arg(card.onPlug)
            : card.onPlug ? card.page.t("At login it goes to “%1” by itself. That is set in “Advanced power”.", "All'accesso passa da sola a «%1». Si imposta in «Energia avanzata».").arg(card.onPlug) : ""
    }
}
