/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// How the battery is: how full, what it is doing, for how long, how worn. Below, small, each of several batteries.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Card {
    id: card
    required property NgPage page
    readonly property var battery: kcm.battery
    readonly property int percent: battery.percent ?? 0
    readonly property string state_: battery.state ?? ""
    readonly property int seconds: battery.seconds ?? 0
    readonly property int stop: kcm.limit.stop ?? 0
    readonly property bool goingDown: state_ === "discharging" || state_ === "draining" || state_ === "unknown"

    // what it is doing, in one sentence
    function doing(state, percent) {
        const limited = stop > 0 && stop < 100;
        switch (state) {
        case "charging":
            return limited ? page.t("Charging, up to %1", "In carica, fino %1").arg(page.upTo(stop)) : page.t("Charging", "In carica");
        case "full":
            return page.t("Full, and plugged in", "Carica, e collegata alla corrente");
        case "held":
            return percent > stop + 1 ? page.t("Plugged in: it does not charge above %1", "Collegata: non si carica oltre %1").arg(page.italian ? page.article(stop) : page.percent(stop))
                                      : page.t("Plugged in, kept at %1 to last longer", "Collegata, ferma %1 per durare di più negli anni").arg(page.upTo(stop));
        case "idle":
            return page.t("Plugged in, but not charging now", "Collegata, ma adesso non si carica");
        case "draining":
            return page.t("Plugged in, but going down: the charger gives less than the computer uses", "Collegata, ma si scarica: il caricatore dà meno di quanto il computer consuma");
        case "discharging":
            return percent <= kcm.lowLevel ? page.t("Almost empty: plug it in", "Quasi scarica: attacca il caricatore") : page.t("In use, not plugged in", "In uso, senza corrente");
        default:
            return page.t("It is not known whether it is charging", "Non si sa se si sta caricando");
        }
    }
    // (an estimate: beyond the hour, to five minutes)
    function clock(seconds) {
        let m = Math.max(1, Math.round(seconds / 60));
        if (m > 60) {
            m = Math.round(m / 5) * 5;
        }
        const h = Math.floor(m / 60);
        return page.t("about ", "circa ") + (h === 0 ? "%1 min".arg(m) : m % 60 === 0 ? "%1 h".arg(h) : "%1 h %2 min".arg(h).arg(m % 60));
    }
    function wear(battery) {
        if (battery.health === undefined) {
            return "";
        }
        return (battery.health >= 98 ? page.t("It holds as much as when it was new", "Tiene quanto da nuova")
                                     : page.t("When full it holds %1 of what it did when new", "Da piena tiene %1 di quando era nuova").arg(page.italian ? page.article(battery.health) : page.percent(battery.health)))
             + (battery.health < 80 ? page.t(": it is wearing out", ": si sta consumando") : "")
             + (battery.cycles > 1 ? page.t(" · charged %1 times", " · caricata %1 volte").arg(battery.cycles) : "");
    }

    spacing: 12

    // the computer's own
    ColumnLayout {
        Layout.fillWidth: true
        spacing: 10
        Accessible.role: Accessible.StaticText
        Accessible.name: (card.battery.ups ? card.page.t("Backup battery", "Gruppo di continuità") : card.page.t("Battery", "Batteria")) + " " + card.page.percent(card.percent) + ", "
                         + card.doing(card.state_, card.percent) + (card.seconds > 0 ? ", " + card.clock(card.seconds) + " " + left.text : "")
        RowLayout {
            Layout.fillWidth: true
            spacing: 14
            Tile {
                size: 50
                // (as full as it is)
                icon: "battery-" + String(Math.round(card.percent / 10) * 10).padStart(3, "0") + (card.state_ === "charging" ? "-charging" : "") + "-symbolic"
                tint: card.goingDown && card.percent <= 10 ? "#b04848" : card.goingDown && card.percent <= 20 ? "#b8742b" : "#2f9e6a"
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                RowLayout {
                    spacing: 8
                    QQC2.Label {
                        text: card.page.percent(card.percent)
                        font.pointSize: Kirigami.Theme.defaultFont.pointSize * 1.9
                        font.weight: Font.DemiBold
                    }
                    Hint { visible: card.battery.ups === true; Layout.alignment: Qt.AlignBaseline; text: card.page.t("backup battery", "gruppo di continuità") }
                }
                Hint {
                    font: Kirigami.Theme.defaultFont
                    color: card.goingDown && card.state_ !== "unknown" && card.percent <= kcm.lowLevel ? card.page.look.bad : card.page.look.hint
                    text: card.doing(card.state_, card.percent)
                }
            }
            ColumnLayout {
                visible: card.seconds > 0
                spacing: 0
                QQC2.Label {
                    Layout.alignment: Qt.AlignRight
                    text: card.clock(card.seconds)
                    font.pointSize: Kirigami.Theme.defaultFont.pointSize * 1.35
                    font.weight: Font.DemiBold
                }
                Hint {
                    id: left
                    Layout.fillWidth: false
                    Layout.alignment: Qt.AlignRight
                    wrapMode: Text.NoWrap
                    text: card.state_ === "charging" ? card.page.t("to a full charge", "alla carica piena") : card.page.t("of use left", "di uso rimasto")
                }
            }
        }
        ChargeBar {
            Layout.fillWidth: true
            page: card.page
            percent: card.percent
            tint: card.page.toneOf(card.percent, card.goingDown)
            mark: card.stop
        }
        Hint {
            visible: text.length > 0
            text: card.wear(card.battery)
        }
    }

    // each of several
    Divider { visible: kcm.batteries.length > 0 }
    Repeater {
        model: kcm.batteries.length
        delegate: Small {
            required property int index
            readonly property var item: kcm.batteries[index] ?? {}
            page: card.page
            icon: "battery-symbolic"
            name: page.t("Battery %1", "Batteria %1").arg(index + 1)
            text: [item.state === "charging" ? page.t("Charging", "In carica") : item.state === "full" ? page.t("Full", "Carica") : item.state === "discharging" || item.state === "draining" ? page.t("In use", "In uso")
                   : page.t("At rest", "A riposo"), item.health < 80 ? card.wear(item) : ""].filter(part => part.length > 0).join(" · ")
            percent: item.percent ?? 0
            tint: page.toneOf(percent, item.state === "discharging" || item.state === "draining")
        }
    }
}
