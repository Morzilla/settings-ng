/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Settings NG, Notifications: do not disturb, which apps show up on the screen, where and for how long. What is chosen acts
// at once; opening the page changes nothing. The kinds of events, the sounds and the key stay on KDE's page.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

NgPage {
    id: root

    readonly property var set: kcm.settings
    readonly property var locked: set.locked ?? []
    readonly property var quiet: kcm.silence
    readonly property bool asking: quiet.how === "asking" // (the panel has not said yet)
    readonly property bool silent: quiet.how !== "none" && !asking
    readonly property string fixed: t("Set by who manages this computer", "Fissato da chi gestisce questo computer")
    readonly property string advancedName: t("Advanced notifications", "Notifiche avanzate")
    readonly property bool working: kcm.server === "plasma"
    readonly property bool nobody: kcm.server === "none"

    function hourOf(date) {
        return Qt.formatTime(date, Qt.locale().timeFormat(Locale.ShortFormat));
    }
    readonly property string headline: {
        switch (quiet.how) {
        case "until": {
            const at = hourOf(quiet.at);
            // (the small hours are still tonight)
            const tonight = quiet.days === 0 || quiet.days === 1 && quiet.at.getHours() < 6 && quiet.at - new Date() < 8 * 3600000;
            return tonight ? t("Silent until %1", "Silenzio fino alle %1").arg(at)
                 : quiet.days === 1 ? t("Silent until tomorrow at %1", "Silenzio fino a domani alle %1").arg(at)
                                    : t("Silent until %1, %2", "Silenzio fino a %1, alle %2").arg(quiet.at.toLocaleDateString(Qt.locale(), quiet.days < 7 ? "dddd" : "dddd d MMMM")).arg(at);
        }
        case "forGood": return t("Silent until you turn them on again", "Silenzio finché non le riattivi");
        case "other": return t("Silent now", "Adesso c'è silenzio");
        }
        return nobody ? t("Notifications do not show up now", "Adesso le notifiche non compaiono")
             : asking ? t("Waiting for the panel", "In attesa del pannello")
             : working ? t("Notifications show up", "Le notifiche compaiono") : t("Notifications are shown by “%1”", "Le notifiche le mostra «%1»").arg(kcm.serverName);
    }
    readonly property string subline: {
        if (quiet.how !== "other") {
            return nobody ? t("The panel is starting again, or their icon has been taken out of it. What you choose here is kept.", "Il pannello si sta riavviando, o la loro icona è stata tolta. Quello che scegli qui resta.") : silent ? t("They wait in the list, in the panel.", "Ti aspettano nell'elenco, nel pannello.")
                 : asking ? t("It has not said yet whether notifications show up.", "Non ha ancora detto se le notifiche compaiono.")
                 : !working ? t("Whether they show up now is not known here.", "Se adesso compaiono, qui non si sa.") : t("On the screen, as soon as they arrive.", "Sullo schermo, appena arrivano.");
        }
        if (quiet.why === "mirrored") {
            return t("Because two screens are showing the same thing.", "Perché due schermi mostrano la stessa cosa.");
        }
        if (quiet.why === "here") {
            return t("Because this window is in full screen.", "Perché questa finestra è a schermo intero.");
        }
        // (the panel says that it is so, not why)
        return set.fullscreen ? t("A program has asked for it (it does while the screen is shared), or another window is in full screen.", "L'ha chiesto un programma (succede mentre condividi lo schermo), o un'altra finestra è a schermo intero.")
                              : t("A program has asked for it: it does while the screen is shared, for instance.", "L'ha chiesto un programma: succede mentre condividi lo schermo, per esempio.");
    }
    readonly property var lengths: {
        const list = [{ value: 1, text: quiet.how === "until" ? t("One more hour", "Un'ora in più") : t("For an hour", "Per un'ora") }];
        if (quiet.evening) {
            list.push({ value: 2, text: t("Until this evening, %1", "Fino a stasera, %1").arg(hourOf(quiet.evening)) });
        }
        list.push({ value: 3, text: quiet.today ? t("Until this morning, %1", "Fino a stamattina, %1").arg(hourOf(quiet.morning)) : t("Until tomorrow, %1", "Fino a domattina, %1").arg(hourOf(quiet.morning)) });
        list.push({ value: 4, text: t("Until I say so", "Finché non lo dico io") });
        return list;
    }

    // who sends them
    readonly property var senders: kcm.senders
    readonly property var usual: senders.filter(one => one.first)
    readonly property var rest: senders.filter(one => !one.first && !one.system)
    property string wanted
    function plain(text) {
        return text.normalize("NFD").replace(/[\u0300-\u036f]/g, "").toLowerCase();
    }
    readonly property var found: {
        const words = plain(wanted).split(/\s+/).filter(word => word.length > 0);
        return words.length === 0 ? [] : senders.filter(one => {
            const name = plain(one.other ? t("All the others", "Tutte le altre") : one.name);
            return words.every(word => name.includes(word));
        });
    }

    // the rows that are open, and the folded parts
    property var opened: ({})
    function unfold(id, open) {
        const now = Object.assign({}, opened);
        now[id] = open;
        opened = now;
    }
    function hushed(list) {
        const count = list.filter(one => kcm.behaviours[one.id]?.popups === false).length;
        return count === 0 ? "" : count === 1 ? t("one silenced", "una silenziata") : t("%1 silenced", "%1 silenziate").arg(count);
    }
    // the ones that come through the silence because one has said so (Plasma has some of its own, as the screenshots)
    readonly property string through: {
        const names = senders.filter(one => kcm.behaviours[one.id]?.mine && kcm.behaviours[one.id]?.dnd && kcm.behaviours[one.id]?.popups).map(one => one.other ? t("the other apps", "le altre app") : one.name);
        const some = names.length > 3 ? t("%1 and %2 more", "%1 e altre %2").arg(names.slice(0, 2).join(", ")).arg(names.length - 2)
                                      : names.length > 1 ? names.slice(0, -1).join(", ") + t(" and ", " e ") + names[names.length - 1] : names[0];
        return names.length === 0 ? "" : t("These always get through: %1.", "Passano sempre: %1.").arg(some);
    }

    // how long they stay: a short list, and a value set elsewhere, which stays while the page is open
    readonly property var usualTimes: [3000, 5000, 10000, 20000, 60000]
    property int foreign: -1
    function meet() {
        const time = Math.max(0, set.timeout ?? 5000);
        if (!usualTimes.includes(time)) {
            foreign = time;
        }
    }
    onSetChanged: meet()
    Component.onCompleted: { meet(); kcm.setPage(root); }
    readonly property var times: (foreign >= 0 ? [...usualTimes, foreign].sort((a, b) => (a || Infinity) - (b || Infinity)) : usualTimes).map(time => {
        const seconds = time / 1000, minutes = seconds / 60;
        const number = value => value.toLocaleString(Qt.locale(), "f", Number.isInteger(value) ? 0 : 1);
        return time === 0 ? { value: 0, text: t("Until you close them", "Finché non le chiudi") }
             : minutes >= 1 && Number.isInteger(minutes) ? { value: time, text: minutes + " min", spoken: minutes === 1 ? t("1 minute", "1 minuto") : t("%1 minutes", "%1 minuti").arg(minutes) }
                                                         : { value: time, text: number(seconds) + " s", spoken: t("%1 seconds", "%1 secondi").arg(number(seconds)) };
    })

    // (what was changed elsewhere meanwhile)
    onVisibleChanged: if (visible) kcm.refresh()

    // a part of the list, folded: how many there are, and how many of them are silenced
    component Fold: QQC2.AbstractButton {
        id: fold
        property bool open
        property string note
        Layout.fillWidth: true
        Layout.leftMargin: -8
        Layout.rightMargin: -8
        implicitHeight: 38
        leftPadding: 8
        rightPadding: 8
        hoverEnabled: true
        Accessible.role: Accessible.Button
        Accessible.name: text
        Accessible.description: [note, open ? root.t("open", "aperto") : root.t("closed", "chiuso")].filter(part => part.length > 0).join(", ")
        Keys.onReturnPressed: click()
        Keys.onEnterPressed: click()
        onClicked: open = !open
        background: Rectangle {
            radius: 10
            color: fold.hovered || fold.down ? Qt.alpha(root.look.dark ? "white" : root.look.accent, 0.08) : "transparent"
            border.width: fold.visualFocus ? 2 : 0
            border.color: Qt.alpha(root.look.text, 0.7)
        }
        contentItem: RowLayout {
            spacing: 8
            QQC2.Label { text: fold.text; color: root.look.hint }
            Hint { text: fold.note; horizontalAlignment: Text.AlignRight; elide: Text.ElideRight; wrapMode: Text.NoWrap }
            Kirigami.Icon { implicitWidth: 16; implicitHeight: 16; source: fold.open ? "arrow-up-symbolic" : "arrow-down-symbolic"; isMask: true; color: root.look.hint }
        }
    }
    component Rows: Repeater {
        id: rows
        property var list: []
        readonly property var known: list.reduce((all, one) => { all[one.id] = one; return all; }, {})
        // (a row is moved, not made anew: the keyboard stays where it is)
        function follow() {
            const wanted = new Set(list.map(one => one.id));
            for (let i = ids.count - 1; i >= 0; --i) {
                if (!wanted.has(ids.get(i).sender)) {
                    ids.remove(i);
                }
            }
            for (let i = 0; i < list.length; ++i) {
                let at = i;
                while (at < ids.count && ids.get(at).sender !== list[i].id) {
                    ++at;
                }
                if (at === ids.count) {
                    ids.insert(i, { sender: list[i].id });
                } else if (at !== i) {
                    ids.move(at, i, 1);
                }
            }
        }
        onListChanged: follow()
        Component.onCompleted: follow()
        model: ListModel { id: ids }
        delegate: SenderRow {
            required property string sender
            page: root
            its: rows.known[sender] ?? ({})
            open: root.opened[sender] === true
            onOpened: open => root.unfold(sender, open)
        }
    }

    ColumnLayout {
        spacing: Kirigami.Units.largeSpacing

        Notice {
            visible: !root.working && !root.nobody
            text: root.t("Notifications are shown by “%1”, not by Plasma's panel: it may not follow what is chosen here.", "Le notifiche le mostra «%1», non il pannello di Plasma: potrebbe non seguire ciò che scegli qui.").arg(kcm.serverName)
        }

        // the silence
        Card {
            spacing: 16
            Accessible.name: root.headline
            RowLayout {
                Layout.fillWidth: true
                spacing: 14
                Tile {
                    size: 50
                    icon: Qt.resolvedUrl(root.silent || root.nobody ? "glyphs/silent.svg" : "glyphs/bell.svg")
                    tint: root.silent ? "#6a5ad8" : "#2f9e6a"
                    lit: !root.nobody && !root.asking
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    QQC2.Label {
                        Layout.fillWidth: true
                        text: root.headline
                        font.pointSize: Kirigami.Theme.defaultFont.pointSize * 1.35
                        font.weight: Font.DemiBold
                        wrapMode: Text.Wrap
                    }
                    Hint { text: root.subline; font: Kirigami.Theme.defaultFont }
                }
                MainButton {
                    around: root
                    visible: root.silent
                    enabled: root.quiet.how === "other" || !root.locked.includes("until")
                    text: root.t("End it now", "Riattivale")
                    Accessible.name: root.t("End the silence now", "Riattiva adesso le notifiche")
                    onClicked: kcm.endSilence()
                }
            }
            Chips {
                page: root
                name: root.t("Do not disturb", "Non disturbare")
                value: ["", "", "evening", "morning", "ever"].indexOf(root.quiet.chosen || "none")
                options: root.lengths
                locked: root.locked.includes("until")
                onPicked: value => kcm.beSilent(["", "hour", "evening", "morning", "ever"][value])
            }
            Hint {
                visible: kcm.keys.length > 0
                text: root.t("From the keyboard: %1.", "Dalla tastiera: %1.").arg(kcm.keys)
            }
        }

        Wrong { page: root; at: "top" }

        // by itself
        Card {
            title: root.t("Automatic silence", "Silenzio automatico")
            component Rule: SwitchRow {
                property string what
                property string about
                ring: true
                on: root.set[what] === true
                switchEnabled: !root.locked.includes(what)
                hint: switchEnabled ? about : root.fixed
                onToggled: on => { kcm.set(what, on); settle(); }
            }
            Rule {
                what: "fullscreen"
                text: root.t("In full screen", "A schermo intero")
                about: root.t("While you watch a film, play or present.", "Mentre guardi un film, giochi o presenti.")
            }
            Rule {
                what: "sharing"
                text: root.t("While you share the screen", "Mentre condividi lo schermo")
                about: root.t("The others in the call do not see them.", "Chi è in chiamata con te non le vede.")
            }
            Rule {
                what: "mirrored"
                text: root.t("With the same picture on two screens", "Con la stessa immagine su due schermi")
                about: root.t("With a projector, for instance.", "Con un proiettore, per esempio.")
            }
            Divider {}
            Rule {
                what: "urgent"
                text: root.t("Urgent ones show up all the same", "Quelle urgenti compaiono lo stesso")
                about: root.t("The battery that is running out, for instance.", "La batteria che sta finendo, per esempio.")
            }
            Hint { visible: text.length > 0; text: root.through }
        }

        // where, and for how long
        Card {
            spacing: 16
            Accessible.name: where.text
            RowLayout {
                Layout.fillWidth: true
                spacing: 18
                ScreenPlaces {
                    id: places
                    page: root
                    panel: kcm.panel
                    value: root.set.position ?? 0
                    locked: root.locked.includes("position")
                    onPicked: value => kcm.set("position", value)
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignTop
                    spacing: 4
                    QQC2.Label { id: where; Layout.fillWidth: true; text: root.t("Where they show up", "Dove compaiono"); font.weight: Font.DemiBold; wrapMode: Text.Wrap }
                    Hint {
                        font: Kirigami.Theme.defaultFont
                        text: places.value === 0 ? root.t("Near their icon in the panel, wherever it is", "Vicino alla loro icona nel pannello, ovunque sia") : places.names[places.value]
                    }
                    Hint { visible: !places.locked; Layout.topMargin: 6; text: root.t("Click a spot on the drawing.", "Fai clic su un punto del disegno.") }
                    Chips {
                        Layout.topMargin: 6
                        Layout.maximumWidth: 240
                        page: root
                        titled: false
                        name: where.text
                        value: places.value
                        options: [{ value: 0, text: places.names[0] }]
                        locked: places.locked
                        onPicked: value => kcm.set("position", value)
                    }
                }
            }
            Chips {
                page: root
                name: root.t("How long they stay", "Quanto restano")
                value: Math.max(0, root.set.timeout ?? 5000)
                options: root.times
                locked: root.locked.includes("timeout")
                onPicked: value => kcm.set("timeout", value)
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 12
                Hint {
                    id: why
                    readonly property bool barred: kcm.behaviours["app/@other"]?.popups === false
                    text: root.nobody ? root.t("Nobody is showing notifications now: it would not show up.", "Adesso nessuno mostra le notifiche: non comparirebbe.")
                        : root.silent ? root.t("Now there is silence: it would not show up.", "Adesso c'è silenzio: non comparirebbe.")
                        : barred ? root.t("“All the others” are turned off among the apps: it would not show up.", "Tra le app, «Tutte le altre» sono spente: non comparirebbe.")
                                 : root.t("The apps may ask for a time of their own.", "Le app possono chiedere un tempo diverso.")
                }
                QQC2.Button {
                    id: one
                    text: root.t("Show me one", "Mostramene una")
                    icon.name: "notifications-symbolic"
                    // (the same twice at once is refused)
                    enabled: !root.silent && !why.barred && kcm.server !== "none" && !pause.running
                    onClicked: {
                        pause.restart();
                        kcm.showOne("Settings NG", root.t("This is a notification", "Questa è una notifica"), root.t("It shows up here, and stays this long.", "Compare qui, e resta così a lungo."));
                    }
                    Timer { id: pause; interval: 1200 }
                }
            }
            Wrong { page: root; at: "where" }
        }

        // who sends them
        Card {
            id: apps
            readonly property bool searching: root.found.length > 0 || root.wanted.trim().length > 0
            spacing: 2
            title: root.t("Apps", "App")
            readonly property string about: root.t("The ones that are on show up on the screen.", "Quelle accese compaiono sullo schermo.")
            readonly property bool wide: root.width > 700
            subtitle: wide ? about : ""
            corner: [
                Kirigami.SearchField {
                    id: search
                    // (the parts of the system that were never touched are found only here)
                    visible: root.senders.length > 12 || root.senders.some(one => one.system && !one.first)
                    implicitWidth: 200
                    placeholderText: root.t("Search", "Cerca")
                    Accessible.name: root.t("Search an app", "Cerca un'app")
                    onTextChanged: root.wanted = text
                }
            ]
            Hint { visible: !apps.wide; Layout.bottomMargin: 6; text: apps.about }
            Rows { list: apps.searching ? root.found : root.usual }
            Hint {
                visible: apps.searching && root.found.length === 0
                Layout.topMargin: 10
                Layout.bottomMargin: 10
                text: root.t("No app has this name.", "Nessuna app ha questo nome.")
                font: Kirigami.Theme.defaultFont
            }
            Hint {
                visible: !apps.searching && root.usual.length === 0
                Layout.topMargin: 6
                Layout.bottomMargin: 6
                text: root.t("The apps that send you some will be here.", "Qui troverai le app che te ne mandano.")
                font: Kirigami.Theme.defaultFont
            }
            Divider { visible: !apps.searching; Layout.topMargin: 8; Layout.bottomMargin: 4 }
            Fold {
                id: others
                visible: !apps.searching && root.rest.length > 0
                text: root.t("Other apps (%1)", "Altre app (%1)").arg(root.rest.length)
                note: root.hushed(root.rest)
            }
            Rows { list: others.visible && others.open ? root.rest : [] }
            // (dozens, with names nobody knows: the ones that were changed are among the first)
            Hint {
                visible: !apps.searching && search.visible
                Layout.topMargin: 4
                text: root.t("The parts of the system, such as battery and network, are found with “Search”.", "Le parti del sistema, come batteria e rete, si trovano con «Cerca».")
            }
        }

        // the rest
        Card {
            LinkRow {
                steady: true
                hint: root.t("Kinds of event, sounds, copies in progress, the key for the silence.", "Tipi di evento, suoni, copie in corso, tasto per il silenzio.")
                text: root.advancedName
                onClicked: kcm.openAdvanced()
            }
        }
    }
}
