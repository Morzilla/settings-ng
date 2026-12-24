/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// What the computer does when nobody uses it, on battery or plugged in: the screen, sleep, the lid

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Card {
    id: card
    required property NgPage page
    // "battery" or "plugged"
    required property string where
    // the names above the lists, in place of beside them
    property bool stacked

    readonly property var set: kcm.settings[where] ?? {}
    readonly property int off: set.off ?? 0
    readonly property int sleep: set.sleep ?? 0
    // what it does after its time (also while that is "never": what it would do)
    readonly property int then: set.then ?? 1
    readonly property bool canSleep: kcm.can.sleep === true || then > 1
    readonly property int lid: set.lid ?? 0
    readonly property var locked: set.locked ?? []
    // (a computer without a battery: nothing to tell apart)
    readonly property bool alone: !page.portable
    readonly property bool now: !alone && page.inUse === where
    readonly property bool low: where === "battery" && kcm.profile === "LowBattery"

    readonly property string whenWords: alone ? "" : where === "battery" ? page.t(", on battery", ", a batteria") : page.t(", when plugged in", ", con la corrente")

    // the times of the low battery, that no list here shows
    readonly property string lowWords: {
        const low = kcm.settings.low ?? {};
        const off = kcm.can.screen !== true ? "" : low.off > 0 ? page.t("the screen goes off after %1", "lo schermo si spegne dopo %1").arg(page.lengthOf(low.off)) : page.t("the screen stays on", "lo schermo resta acceso");
        const names = { 2: page.t("the computer hibernates after %1", "il computer si iberna dopo %1"), 8: page.t("the computer shuts down after %1", "il computer si spegne dopo %1") };
        const sleep = low.sleep > 0 ? (names[low.action] ?? page.t("the computer sleeps after %1", "il computer si sospende dopo %1")).arg(page.lengthOf(low.sleep)) : canSleep ? page.t("the computer does not sleep", "il computer non si sospende") : "";
        return [off, sleep].filter(part => part.length > 0).join(page.t(" and ", " e "));
    }

    // the short list, plus what is set if it is not in it
    function times(list, value) {
        const all = value > 0 && !list.includes(value) ? [...list, value].sort((a, b) => a - b) : list;
        return [...all.map(seconds => ({ value: seconds, text: page.lengthOf(seconds) })), { value: 0, text: page.t("Never", "Mai") }];
    }
    readonly property var lidNames: ({ 0: page.t("Nothing", "Niente"), 1: page.t("It sleeps", "Si sospende"), 2: page.t("It hibernates", "Si iberna"), 8: page.t("It shuts down", "Si spegne"),
                                       32: page.t("It locks the screen", "Blocca lo schermo"), 64: page.t("It turns the screen off", "Spegne lo schermo") })
    function lids(value) {
        const list = [...(kcm.can.sleep ? [1] : []), ...(kcm.can.hibernate ? [2] : []), 32, 64, 0];
        return (list.includes(value) ? list : [value, ...list]).map(action => ({ value: action, text: lidNames[action] ?? page.t("Something else", "Altro") }));
    }

    spacing: 0
    Accessible.name: heading.text

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 12
        RowLayout {
            Layout.fillWidth: true
            spacing: 12
            Tile {
                size: 32
                icon: card.alone ? "video-display-symbolic" : card.where === "battery" ? "battery-symbolic" : Qt.resolvedUrl("glyphs/plug.svg")
                tint: card.alone ? "#6a5ad8" : card.where === "battery" ? "#2f9e6a" : "#3f8fd9"
            }
            QQC2.Label {
                id: heading
                Layout.fillWidth: true
                text: card.alone ? card.page.t("When you are not using it", "Quando non lo usi") : card.where === "battery" ? card.page.t("On battery", "A batteria") : card.page.t("Plugged in", "Con la corrente")
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }
            Rectangle {
                visible: card.now && !card.low
                implicitWidth: badge.implicitWidth + 16
                implicitHeight: badge.implicitHeight + 6
                radius: height / 2
                color: Qt.alpha(card.page.look.accent, card.page.look.dark ? 0.18 : 0.12)
                Hint { id: badge; anchors.centerIn: parent; text: card.page.t("Now", "Adesso"); color: card.page.look.dark ? card.page.look.accent : card.page.look.text; wrapMode: Text.NoWrap }
            }
        }

        // (written, but PowerDevil is told later: see Reloader)
        RowLayout {
            visible: kcm.waiting.length > 0 && (card.alone || page.inUse === card.where)
            spacing: 8
            Kirigami.Icon { implicitWidth: 16; implicitHeight: 16; source: "dialog-information-symbolic"; isMask: true; color: card.page.look.hint }
            Hint {
                color: card.page.look.text
                text: kcm.waiting === "lid" ? card.page.t("Saved. It holds from when you open the lid.", "Salvato. Vale da quando apri il coperchio.")
                    : kcm.waiting === "unread" ? card.page.t("Saved. It holds as soon as it is known whether the lid is open.", "Salvato. Vale appena si sa se il coperchio è aperto.")
                    : card.page.t("Saved. It holds from when %1 is done with its mode.", "Salvato. Vale da quando %1 ha finito con la sua modalità.").arg(kcm.modes.holds?.[0]?.name || card.page.t("the program", "il programma"))
            }
        }
        RowLayout {
            visible: card.low
            spacing: 8
            Kirigami.Icon { Layout.alignment: Qt.AlignTop; implicitWidth: 16; implicitHeight: 16; source: "dialog-warning-symbolic"; isMask: true; color: card.page.look.warning }
            LinkRow {
                hintColor: card.page.look.text
                hint: card.page.t("The battery is low, under %1: now %2. The times below wait until it is charged.", "La batteria è scarica, sotto %1: adesso %2. I tempi qui sotto aspettano che si ricarichi.")
                          .arg(card.page.italian ? card.page.article(kcm.lowLevel) : card.page.percent(kcm.lowLevel)).arg(card.lowWords)
                text: card.page.t("Change", "Cambia")
                onClicked: card.page.advanced()
            }
        }

        Pick {
            visible: kcm.can.screen === true
            page: card.page
            stacked: card.stacked
            name: card.page.t("Screen off after", "Lo schermo si spegne dopo")
            spoken: name + card.whenWords
            value: card.off
            options: card.times([60, 120, 300, 600, 900, 1800, 3600], card.off)
            locked: card.locked.includes("off")
            // (a time that never comes)
            note: !card.canSleep || card.sleep === 0 || card.off > 0 && card.off <= card.sleep ? ""
                : card.then === 2 ? card.page.t("It goes off anyway when the computer hibernates", "Si spegne comunque quando il computer si iberna")
                : card.then === 8 ? card.page.t("It goes off anyway when the computer shuts down", "Si spegne comunque quando il computer si spegne")
                                  : card.page.t("It goes off anyway when the computer sleeps", "Si spegne comunque quando il computer si sospende")
            onPicked: value => kcm.set(card.where, "off", value)
        }
        Pick {
            // (one that hibernates or shuts down by itself can do so also where it cannot sleep)
            visible: card.canSleep
            page: card.page
            stacked: card.stacked
            name: card.then === 2 ? card.page.t("It hibernates after", "Il computer si iberna dopo") : card.then === 8 ? card.page.t("It shuts down after", "Il computer si spegne dopo")
                                                                                                   : card.page.t("Sleep after", "Il computer si sospende dopo")
            spoken: name + card.whenWords
            value: card.sleep
            options: card.times([300, 600, 900, 1800, 3600, 7200], card.sleep)
            locked: card.locked.includes("sleep")
            onPicked: value => kcm.set(card.where, "sleep", value)
        }
        Pick {
            visible: kcm.can.lid === true
            page: card.page
            stacked: card.stacked
            name: card.page.t("When you close the lid", "Quando chiudi il coperchio")
            spoken: name + card.whenWords
            value: card.lid
            options: card.lids(card.lid)
            locked: card.locked.includes("lid")
            note: card.lid !== 0 && !card.set.lidAlways ? card.page.t("Not while another screen is connected", "Non se è collegato un altro schermo") : ""
            onPicked: value => kcm.set(card.where, "lid", value)
        }
        LinkRow {
            visible: card.where === "battery" && !card.low
            hint: card.page.t("At %1 the battery is low: %2.", "%1 la batteria è scarica: %2.").arg(card.page.italian ? card.page.upTo(kcm.lowLevel).replace(/^a/, "A") : card.page.percent(kcm.lowLevel)).arg(card.lowWords)
            text: card.page.t("Change", "Cambia")
            onClicked: card.page.advanced()
        }
    }
    // (beside a taller card the rows stay at the top)
    Item { Layout.fillHeight: true }
}
