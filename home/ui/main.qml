/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Settings NG's home, the guided one (mock-up of 2026-12-22, page "Guidato"): what do you want to do? Goals in four
// groups, each opening the page that does it or its guided path; a search in one's own words over the goals and
// every page; at the side the state of the computer, what is worth a look, the pages used most and the theme.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.kcmutils as KCM
import org.kde.plasma.networkmanagement as PlasmaNM
import org.kde.bluezqt as BluezQt
import org.kde.plasma.plasma5support as P5Support
import org.kde.plasma.private.volume as Vol

KCM.SimpleKCM {
    id: root

    // (the page's own texts: Italian or English)
    readonly property bool italian: Qt.locale().name.startsWith("it")
    function t(en, it) {
        return italian ? it : en;
    }

    readonly property bool dark: Kirigami.ColorUtils.brightnessForColor(Kirigami.Theme.backgroundColor) === Kirigami.ColorUtils.Dark
    // a card of the glass and the frost of a control on it: one step less see-through each (2026-12-21)
    // (the accent for text, edges and marks: a dark scheme's highlight is the ground of a selection, far too dark for them)
    readonly property color accent: dark ? Kirigami.Theme.activeTextColor : Kirigami.Theme.highlightColor
    readonly property color veil: dark ? Qt.rgba(1, 1, 1, 0.12) : Qt.rgba(0.27, 0.24, 0.59, 0.13)
    readonly property color cardColor: dark ? Qt.rgba(1, 1, 1, 0.07) : Qt.rgba(1, 1, 1, 0.34)
    readonly property color cardEdge: dark ? Qt.rgba(1, 1, 1, 0.10) : Qt.rgba(1, 1, 1, 0.55)
    readonly property color controlColor: dark ? Qt.rgba(1, 1, 1, 0.10) : Qt.rgba(1, 1, 1, 0.42)
    readonly property color hint: Kirigami.ColorUtils.linearInterpolation(Kirigami.Theme.textColor, Kirigami.Theme.backgroundColor, dark ? 0.12 : 0.35)
    readonly property bool wide: width > Kirigami.Units.gridUnit * 58

    readonly property var pageById: {
        const map = {};
        for (const page of kcm.pages) {
            map[page.id] = page;
        }
        return map;
    }
    function page(id) {
        return pageById[id];
    }

    // The goals: what one wants to do, in plain words, and the page that does it. "words" are what a search in one's
    // own words is matched against, in both languages.
    // "path" is the guided path's file, for the goals that have one: it opens in place of the page.
    function goal(en, it, metaEn, metaIt, tint, icon, pageId, words, path) {
        return { path: path ?? "", title: t(en, it), meta: t(metaEn, metaIt), tint: tint, icon: icon, page: pageId, words: (en + " " + it + " " + words).toLowerCase() };
    }
    readonly property var allGroups: [
        { name: t("Connect", "Collegare"), goals: [
            goal("Bluetooth headphones or speakers", "Cuffie o altoparlanti Bluetooth", "pair them, find them again", "associarle, ritrovarle", "#4a55c9", "network-bluetooth-symbolic", "kcm_ngbluetooth",
                 "bluetooth headset earbuds pair associa cuffie auricolari non si sentono audio", "Headphones.qml"),
            goal("Add a printer", "Aggiungere una stampante", "also on the network", "anche in rete", "#7085b0", "printer-symbolic", "kcm_printer_manager",
                 "printer print stampa stampare scanner"),
            goal("Use a second screen", "Usare un secondo schermo", "beside, the same, or only that one", "accanto, uguale o solo quello", "#6a5ad8", "video-display-symbolic", "kcm_ngscreens",
                 "monitor display projector proiettore tv televisore hdmi duplica estendi schermo esterno", "SecondScreen.qml"),
            goal("Connect to a network", "Collegarsi a una rete", "Wi‑Fi, cable, phone hotspot", "Wi‑Fi, cavo, hotspot del telefono", "#3f8fd9", "network-wireless-symbolic", "kcm_ngnetwork",
                 "wifi wi-fi internet rete password hotspot ethernet cavo vpn non va internet")
        ] },
        { name: t("Feel good at the screen", "Stare bene davanti allo schermo"), goals: [
            goal("Read text and windows better", "Leggere meglio testo e finestre", "size, with a preview", "dimensione, con anteprima", "#c2509a", "zoom-in-symbolic", "kcm_ngscreens",
                 "text small big font size scale zoom testo piccolo grande ingrandire scala caratteri leggere", "ReadBetter.qml"),
            goal("Focus without notifications", "Concentrarsi senza notifiche", "do not disturb", "non disturbare", "#d9772f", "notifications-disabled-symbolic", "kcm_ngnotifications",
                 "notifications do not disturb focus silence notifiche non disturbare concentrarsi silenzio popup"),
            goal("Rest the eyes in the evening", "Riposare gli occhi la sera", "warm light by itself", "luce calda da sola", "#6a5ad8", "weather-clear-night-symbolic", "kcm_ngnight",
                 "night light evening warm blue eyes bright sera notte luce calda occhi blu luminoso troppo luminoso"),
            goal("Make the battery last longer", "Far durare di più la batteria", "what uses it, what to change", "cosa consuma, cosa cambiare", "#2f9e6a", "battery-symbolic", "kcm_ngpower",
                 "battery power energy sleep suspend batteria energia dura poco consumo sospensione spegnimento", "BatteryLonger.qml")
        ] },
        { name: t("Work faster", "Lavorare più veloce"), goals: [
            goal("Keyboard shortcuts", "Scorciatoie da tastiera", "learn and change them", "impararle e cambiarle", "#7085b0", "input-keyboard-symbolic", "kcm_keys",
                 "shortcut keys keyboard combination scorciatoie tasti combinazione tastiera"),
            goal("Open files with the right app", "Aprire i file con l'app giusta", "photos, PDF, music, links", "foto, PDF, musica, link", "#2f9e6a", "document-open-symbolic", "kcm_ngapps",
                 "default app browser email open with predefinita apri con programma"),
            goal("Find files and apps at once", "Ritrovare file e app al volo", "what the search looks at", "cosa guarda la ricerca", "#3f8fd9", "search-symbolic", "kcm_baloofile",
                 "search find index files cerca trova ricerca indicizzazione file"),
            goal("The sounds of the system", "Scegliere i suoni del sistema", "or silence them", "o silenziarli", "#d9772f", "audio-volume-high-symbolic", "kcm_soundtheme",
                 "sounds beep sound theme suoni bip avvisi")
        ] },
        { name: t("Protect and personalise", "Proteggere e personalizzare"), goals: [
            goal("Lock the computer when I leave", "Bloccare il computer quando mi allontano", "after how long, with what", "dopo quanto, e con cosa", "#b04848", "system-lock-screen-symbolic", "kcm_nglock",
                 "lock screen password away blocco schermo password allontano"),
            goal("What apps may do", "Decidere cosa possono fare le app", "screen, microphone, files", "schermo, microfono, file", "#b04848", "security-high-symbolic", "kcm_app-permissions",
                 "permissions privacy camera microphone permessi privacy fotocamera microfono"),
            goal("Change the look", "Cambiare l'aspetto", "theme, colours, icons, fonts", "tema, colori, icone, caratteri", "#c2509a", "preferences-desktop-theme-global-symbolic", "kcm_nglook",
                 "theme dark light colours icons tema scuro chiaro colori icone aspetto"),
            goal("Change the wallpaper", "Cambiare lo sfondo", "photos, colours, changing by itself", "foto, colori, che cambia da solo", "#c2509a", "preferences-desktop-wallpaper-symbolic", "kcm_wallpaper",
                 "wallpaper background picture sfondo immagine desktop")
        ] }
    ]

    // (a page that is not on this computer has no goal; a guided path does without it)
    readonly property var groups: allGroups.map(g => ({ name: g.name, goals: g.goals.filter(one => one.path || pageById[one.page]) })).filter(g => g.goals.length > 0)

    function openItem(item) {
        if (item.path) {
            kcm.push(item.path);
        } else {
            kcm.open(item.page);
        }
    }

    // words that say nothing about what one is looking for
    readonly property var emptyWords: ["the", "and", "too", "very", "want", "would", "like", "how", "can", "are", "not", "with", "for", "from", "this", "that", "out", "runs", "does",
                                       "troppo", "troppa", "molto", "poco", "voglio", "vorrei", "come", "posso", "che", "non", "con", "per", "una", "uno", "del", "della", "gli", "mio", "mia", "sono", "questo", "quando"]

    // (the same, as short as a word that says something: "tv", "pc", "4k")
    readonly property var emptyShortWords: ["a", "i", "an", "as", "at", "be", "by", "do", "go", "he", "if", "in", "is", "it", "me", "my", "no", "of", "on", "or", "so", "to", "up", "us", "we",
                                            "e", "o", "ad", "ai", "al", "ci", "da", "dà", "di", "ed", "è", "ha", "ho", "il", "io", "la", "le", "li", "lo", "ma", "mi", "ne", "se", "si", "sì", "su", "ti", "tu", "un", "va", "vi"]

    // a short word only counts whole: "tv" is not in "attività"
    function holds(text, word) {
        return word.length > 2 ? text.includes(word) : text.split(/[\s,.;:!?«»"'()\/]+/).includes(word);
    }

    // what a search in one's own words finds: goals first, then pages
    function search(text) {
        const words = text.toLowerCase().split(/[\s,.;:!?«»"']+/).filter(w => w.length > 0 && !emptyWords.includes(w) && !emptyShortWords.includes(w));
        if (words.length === 0) {
            return [];
        }
        const scored = [];
        for (const group of groups) {
            for (const g of group.goals) {
                const hits = words.filter(w => holds(g.words, w)).length;
                if (hits > 0) {
                    scored.push({ score: hits * 2 + 1, kind: "goal", title: g.title, meta: g.meta, tint: g.tint, icon: g.icon, page: g.page, path: g.path });
                }
            }
        }
        for (const p of kcm.pages) {
            const text = (p.name + " " + p.description + " " + p.keywords + " " + p.category).toLowerCase();
            const hits = words.filter(w => holds(text, w)).length;
            if (hits > 0) {
                scored.push({ score: hits, kind: "page", title: p.name, meta: p.category, tint: p.tint, icon: p.icon, page: p.id });
            }
        }
        scored.sort((a, b) => b.score - a.score);
        return scored.slice(0, 12);
    }

    topPadding: Kirigami.Units.gridUnit * 1.2
    leftPadding: Kirigami.Units.gridUnit * 1.6
    rightPadding: Kirigami.Units.gridUnit * 1.6
    bottomPadding: Kirigami.Units.gridUnit

    Component.onCompleted: kcm.refresh()
    // back here: things may have been put right meanwhile
    onVisibleChanged: if (visible) kcm.check()
    Connections {
        target: root.Window.window
        function onActiveChanged() {
            if (root.Window.window.active && root.visible) {
                kcm.check();
            }
        }
    }

    component Card: Rectangle {
        radius: 14
        color: root.cardColor
        border.color: root.cardEdge
        border.width: 1
    }

    component Glyph: Rectangle {
        property alias source: glyphIcon.source
        property int size: 32
        implicitWidth: size
        implicitHeight: size
        radius: Math.round(size * 0.3)
        Kirigami.Icon { id: glyphIcon; anchors.centerIn: parent; width: Math.round(parent.size * 0.55); height: width; isMask: true; color: "white" }
    }

    // a goal, or a found page: a frosted button with a coloured glyph
    component GoalButton: QQC2.AbstractButton {
        id: goalButton
        property var item
        Layout.fillWidth: true
        Layout.fillHeight: true // (one height for a whole row)
        Layout.preferredWidth: 1
        implicitWidth: Kirigami.Units.gridUnit * 10
        implicitHeight: Math.max(60, goalRow.implicitHeight + 20)
        leftPadding: 12
        rightPadding: 12
        hoverEnabled: true
        onClicked: root.openItem(item)
        Accessible.name: item.title
        background: Rectangle {
            radius: 12
            color: goalButton.hovered ? Qt.rgba(1, 1, 1, root.dark ? 0.15 : 0.55) : root.controlColor
            border.color: goalButton.hovered ? Qt.alpha(root.accent, 0.45) : root.veil
            Rectangle { // (reached with the keyboard)
                anchors.fill: parent
                anchors.margins: -3
                visible: goalButton.visualFocus
                radius: parent.radius + 3
                color: "transparent"
                border.width: 2
                border.color: Qt.alpha(Kirigami.Theme.textColor, 0.7)
            }
        }
        contentItem: RowLayout {
            id: goalRow
            spacing: 12
            Glyph { color: goalButton.item.tint; source: goalButton.item.icon }
            ColumnLayout {
                spacing: 1
                Layout.fillWidth: true
                QQC2.Label { text: goalButton.item.title; font.weight: Font.Medium; wrapMode: Text.Wrap; Layout.fillWidth: true; maximumLineCount: 2; elide: Text.ElideRight }
                QQC2.Label { text: goalButton.item.meta; color: root.hint; font: Kirigami.Theme.smallFont; elide: Text.ElideRight; Layout.fillWidth: true }
            }
        }
    }

    // the state of the computer
    PlasmaNM.WirelessStatus { id: wireless }
    PlasmaNM.EnabledConnections { id: enabledConnections }
    PlasmaNM.Handler { id: nmHandler }
    P5Support.DataSource {
        id: power
        engine: "powermanagement"
        connectedSources: ["Battery", "AC Adapter"]
    }
    readonly property var battery: power.data["Battery"] ?? {}
    readonly property bool hasBattery: battery["Has Battery"] ?? false
    readonly property bool plugged: power.data["AC Adapter"]?.["Plugged in"] ?? false
    readonly property var sink: Vol.PreferredDevice.sink

    ColumnLayout {
        spacing: Kirigami.Units.gridUnit

        // the question and the search
        ColumnLayout {
            Layout.fillWidth: true
            spacing: Kirigami.Units.largeSpacing
            Kirigami.Heading {
                Layout.fillWidth: true // (without one item that fills, the column is as wide as the search and leans left)
                horizontalAlignment: Text.AlignHCenter
                level: 1
                font.weight: Font.DemiBold
                text: root.t("What do you want to do?", "Cosa vuoi fare?")
            }
            Kirigami.SearchField {
                id: searchField
                focusSequence: "" // (Ctrl+F belongs to the sidebar's search)
                // the answers follow the text by themselves; "accepted" (which opens the first) only on Enter, or a
                // pause in typing, or a click on an example, would jump to a page
                autoAccept: false
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: Math.min(Kirigami.Units.gridUnit * 36, root.width - Kirigami.Units.gridUnit * 4)
                placeholderText: root.t("Say it in your own words: “the screen is too bright in the evening”", "Dillo con parole tue: «lo schermo è troppo luminoso la sera»")
                onAccepted: if (found.count > 0) root.openItem(found.model[0])
            }
            // (a Flow given no width lays everything in one line and widens the page: it gets the search's width)
            Flow {
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: searchField.Layout.preferredWidth
                spacing: Kirigami.Units.smallSpacing
                visible: searchField.text.length === 0
                Repeater {
                    model: [root.t("my headphones are silent", "le cuffie non si sentono"), root.t("the text is too small", "il testo è troppo piccolo"),
                            root.t("I want the dark theme", "voglio il tema scuro"), root.t("the battery runs out fast", "la batteria dura poco")]
                    delegate: QQC2.Button {
                        required property string modelData
                        text: modelData
                        flat: true
                        onClicked: searchField.text = modelData
                    }
                }
            }
        }

        // the search's answers, in place of the rest
        Card {
            visible: searchField.text.length > 0
            Layout.fillWidth: true
            implicitHeight: foundColumn.implicitHeight + 24
            ColumnLayout {
                id: foundColumn
                anchors.fill: parent
                anchors.margins: 12
                spacing: 8
                GridLayout {
                    Layout.fillWidth: true
                    columns: root.wide ? 3 : 2
                    columnSpacing: 10
                    rowSpacing: 10
                    Repeater {
                        id: found
                        model: root.search(searchField.text)
                        delegate: GoalButton { required property var modelData; item: modelData }
                    }
                }
                Kirigami.PlaceholderMessage {
                    Layout.fillWidth: true
                    visible: found.count === 0
                    text: root.t("Nothing found: try other words", "Non ho trovato nulla: prova con altre parole")
                }
            }
        }

        GridLayout {
            visible: searchField.text.length === 0
            Layout.fillWidth: true
            columns: root.wide ? 2 : 1
            columnSpacing: Kirigami.Units.gridUnit
            rowSpacing: Kirigami.Units.gridUnit

            // the goals
            ColumnLayout {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                spacing: Kirigami.Units.gridUnit * 0.8
                Repeater {
                    model: root.groups
                    delegate: ColumnLayout {
                        required property var modelData
                        Layout.fillWidth: true
                        spacing: 8
                        QQC2.Label {
                            text: modelData.name.toUpperCase()
                            font.weight: Font.DemiBold
                            font.pointSize: Kirigami.Theme.smallFont.pointSize
                            font.letterSpacing: 0.6
                            color: root.hint
                        }
                        GridLayout {
                            Layout.fillWidth: true
                            // (four in a group: four beside each other, or two and two; three would leave one alone)
                            columns: width >= Kirigami.Units.gridUnit * 48 ? 4 : width >= Kirigami.Units.gridUnit * 24 ? 2 : 1
                            columnSpacing: 10
                            rowSpacing: 10
                            Repeater {
                                model: modelData.goals
                                delegate: GoalButton { required property var modelData; item: modelData }
                            }
                        }
                    }
                }
                QQC2.Label {
                    Layout.fillWidth: true
                    Layout.topMargin: 4
                    wrapMode: Text.Wrap
                    color: root.hint
                    font: Kirigami.Theme.smallFont
                    text: root.t("Already know where to go? Every page is in the sidebar, by category.",
                                 "Sai già dove andare? Tutte le pagine sono nella barra laterale, per categoria.")
                }
            }

            // at the side
            ColumnLayout {
                Layout.alignment: Qt.AlignTop
                Layout.preferredWidth: root.wide ? Kirigami.Units.gridUnit * 18 : -1
                Layout.maximumWidth: root.wide ? Kirigami.Units.gridUnit * 18 : -1
                Layout.fillWidth: !root.wide
                spacing: Kirigami.Units.largeSpacing

                // the state of the computer, in a few lines
                Card {
                    Layout.fillWidth: true
                    implicitHeight: stateColumn.implicitHeight + 28
                    ColumnLayout {
                        id: stateColumn
                        anchors.fill: parent
                        anchors.margins: 14
                        spacing: 8
                        QQC2.Label { text: root.t("Now", "Adesso"); font.weight: Font.DemiBold }
                        RowLayout {
                            spacing: 10
                            Glyph { size: 26; color: "#3f8fd9"; source: "network-wireless-symbolic" }
                            QQC2.Label {
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                                text: !enabledConnections.wirelessEnabled ? root.t("Wi‑Fi off", "Wi‑Fi spento") : (wireless.wifiSSID || root.t("Wi‑Fi: not connected", "Wi‑Fi: non connesso"))
                            }
                            QQC2.Switch { checked: enabledConnections.wirelessEnabled; onToggled: nmHandler.enableWireless(checked); Accessible.name: "Wi‑Fi" }
                        }
                        RowLayout {
                            spacing: 10
                            Glyph { size: 26; color: "#4a55c9"; source: "network-bluetooth-symbolic" }
                            QQC2.Label { Layout.fillWidth: true; elide: Text.ElideRight; text: BluezQt.Manager.bluetoothOperational ? "Bluetooth" : root.t("Bluetooth off", "Bluetooth spento") }
                            QQC2.Switch {
                                checked: BluezQt.Manager.bluetoothOperational
                                enabled: BluezQt.Manager.adapters.length > 0
                                onToggled: {
                                    // (as Plasma's own switch does: an adapter can be off without being blocked)
                                    const on = checked;
                                    BluezQt.Manager.bluetoothBlocked = !on;
                                    BluezQt.Manager.adapters.forEach(adapter => { adapter.powered = on; });
                                }
                                Accessible.name: "Bluetooth"
                            }
                        }
                        RowLayout {
                            visible: root.hasBattery
                            spacing: 10
                            Glyph { size: 26; color: "#2f9e6a"; source: "battery-symbolic" }
                            QQC2.Label {
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                                text: root.t("Battery ", "Batteria ") + (root.battery["Percent"] ?? 0) + "%" + (root.plugged ? root.t(", plugged in", ", collegato") : "")
                            }
                        }
                        RowLayout {
                            spacing: 10
                            Glyph { size: 26; color: "#d9772f"; source: "audio-volume-high-symbolic" }
                            QQC2.Label {
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                                text: root.sink ? root.t("Volume ", "Volume ") + Math.round(root.sink.volume / 65536 * 100) + "%" + (root.sink.muted ? root.t(", muted", ", muto") : "") : root.t("No sound output", "Nessuna uscita audio")
                            }
                        }
                    }
                }

                // worth a look: the same checks as the page Check-up; three of them are told here, the others counted
                Card {
                    id: look
                    readonly property bool bluetoothOff: BluezQt.Manager.adapters.length > 0 && !BluezQt.Manager.bluetoothOperational
                    readonly property bool ready: Object.keys(kcm.facts).length > 0
                    readonly property int count: Object.values(kcm.facts).filter(f => !f.ok).length + (bluetoothOff ? 1 : 0)
                    Layout.fillWidth: true
                    implicitHeight: lookColumn.implicitHeight + 28
                    ColumnLayout {
                        id: lookColumn
                        anchors.fill: parent
                        anchors.margins: 14
                        spacing: 8
                        QQC2.Label { text: root.t("Worth a look", "Da sistemare"); font.weight: Font.DemiBold }
                        Repeater {
                            id: lookRepeater
                            model: {
                                const items = [];
                                if (!look.ready) {
                                    return items;
                                }
                                if (kcm.facts.nightLight && !kcm.facts.nightLight.ok) {
                                    items.push({ icon: "weather-clear-night-symbolic", tint: "#6a5ad8", title: root.t("Night light is off", "Luce notturna spenta"),
                                                 text: root.t("Warm colours in the evening tire the eyes less.", "Di sera i colori caldi stancano meno gli occhi."), page: "kcm_ngnight" });
                                }
                                if (look.bluetoothOff) {
                                    items.push({ icon: "network-bluetooth-symbolic", tint: "#4a55c9", title: root.t("Bluetooth is off", "Bluetooth spento"),
                                                 text: root.t("Headphones and mice will not connect.", "Cuffie e mouse non si collegheranno."), page: "kcm_ngbluetooth" });
                                }
                                if (kcm.facts.battery && !kcm.facts.battery.ok) {
                                    items.push({ icon: "battery-symbolic", tint: "#2f9e6a", title: root.t("The battery is wearing", "La batteria si sta consumando"),
                                                 text: root.t("It holds %1% of its first charge.", "Tiene il %1% della carica di quando era nuova.").arg(kcm.facts.battery.capacity), page: "kcm_ngpower" });
                                }
                                return items;
                            }
                            delegate: RowLayout {
                                required property var modelData
                                Layout.fillWidth: true
                                spacing: 10
                                Glyph { size: 26; color: modelData.tint; source: modelData.icon; Layout.alignment: Qt.AlignTop }
                                ColumnLayout {
                                    spacing: 1
                                    Layout.fillWidth: true
                                    QQC2.Label { text: modelData.title; font.weight: Font.Medium; Layout.fillWidth: true; wrapMode: Text.Wrap }
                                    QQC2.Label { text: modelData.text; color: root.hint; font: Kirigami.Theme.smallFont; Layout.fillWidth: true; wrapMode: Text.Wrap }
                                }
                                QQC2.Button { text: root.t("Open", "Apri"); onClicked: kcm.open(modelData.page) }
                            }
                        }
                        QQC2.Label {
                            readonly property int others: look.count - lookRepeater.count
                            visible: look.ready && (look.count === 0 || others > 0)
                            Layout.fillWidth: true
                            wrapMode: Text.Wrap
                            text: look.count === 0 ? root.t("All in order.", "Tutto a posto.")
                                : lookRepeater.count > 0 ? (others === 1 ? root.t("And one more thing to look at.", "E un'altra cosa da guardare.") : root.t("And %1 more things to look at.", "E altre %1 cose da guardare.").arg(others))
                                : others === 1 ? root.t("One thing to look at.", "Una cosa da guardare.") : root.t("%1 things to look at.", "%1 cose da guardare.").arg(others)
                            color: look.count === 0 ? root.hint : Kirigami.Theme.textColor
                        }
                        Kirigami.LinkButton {
                            visible: root.page("kcm_ngcontrol") !== undefined
                            text: root.t("See the whole check-up", "Vedi tutto il controllo")
                            onClicked: kcm.open("kcm_ngcontrol")
                        }
                    }
                }

                // the pages used most
                Card {
                    Layout.fillWidth: true
                    visible: frequentRepeater.count > 0
                    implicitHeight: frequentColumn.implicitHeight + 28
                    ColumnLayout {
                        id: frequentColumn
                        anchors.fill: parent
                        anchors.margins: 14
                        spacing: 4
                        QQC2.Label { text: root.t("Used often", "Usate spesso"); font.weight: Font.DemiBold; Layout.bottomMargin: 4 }
                        Repeater {
                            id: frequentRepeater
                            model: kcm.frequent.map(id => root.page(id)).filter(p => p !== undefined).slice(0, 4)
                            delegate: QQC2.ItemDelegate {
                                required property var modelData
                                Layout.fillWidth: true
                                onClicked: kcm.open(modelData.id)
                                contentItem: RowLayout {
                                    spacing: 10
                                    Glyph { size: 24; color: modelData.tint; source: modelData.icon }
                                    QQC2.Label { text: modelData.name; Layout.fillWidth: true; elide: Text.ElideRight }
                                }
                            }
                        }
                    }
                }

                // the theme in one click
                Card {
                    Layout.fillWidth: true
                    implicitHeight: themeColumn.implicitHeight + 28
                    ColumnLayout {
                        id: themeColumn
                        anchors.fill: parent
                        anchors.margins: 14
                        spacing: 8
                        QQC2.Label { text: root.t("Appearance", "Aspetto"); font.weight: Font.DemiBold }
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            Repeater {
                                model: [
                                    { look: "light", name: root.t("Light", "Chiaro") },
                                    { look: "dark", name: root.t("Dark", "Scuro") },
                                    { look: "auto", name: root.t("Auto", "Auto") }
                                ]
                                delegate: QQC2.AbstractButton {
                                    id: lookChoice
                                    required property var modelData
                                    readonly property bool chosen: kcm.look === modelData.look
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 1
                                    padding: 5
                                    hoverEnabled: true
                                    onClicked: kcm.setLook(modelData.look)
                                    Accessible.name: modelData.name
                                    Accessible.role: Accessible.RadioButton
                                    Accessible.checkable: true
                                    Accessible.checked: chosen
                                    background: Rectangle {
                                        radius: 10
                                        color: root.controlColor
                                        border.width: lookChoice.chosen ? 2 : 1
                                        border.color: lookChoice.chosen ? root.accent : root.veil
                                        Rectangle { // (reached with the keyboard)
                                            anchors.fill: parent
                                            anchors.margins: -3
                                            visible: lookChoice.visualFocus
                                            radius: parent.radius + 3
                                            color: "transparent"
                                            border.width: 2
                                            border.color: Qt.alpha(Kirigami.Theme.textColor, 0.7)
                                        }
                                    }
                                    contentItem: ColumnLayout {
                                        spacing: 4
                                        Item {
                                            Layout.fillWidth: true
                                            implicitHeight: Kirigami.Units.gridUnit * 2.2
                                            clip: true
                                            Image { anchors.fill: parent; fillMode: Image.PreserveAspectCrop; source: lookChoice.modelData.look === "dark" ? kcm.darkPreview : kcm.lightPreview }
                                            Item {
                                                visible: lookChoice.modelData.look === "auto"
                                                anchors.top: parent.top; anchors.bottom: parent.bottom; anchors.right: parent.right
                                                width: parent.width / 2
                                                clip: true
                                                Image { anchors.top: parent.top; anchors.bottom: parent.bottom; anchors.right: parent.right; width: parent.width * 2; fillMode: Image.PreserveAspectCrop; source: kcm.darkPreview }
                                            }
                                        }
                                        QQC2.Label {
                                            Layout.fillWidth: true
                                            horizontalAlignment: Text.AlignHCenter
                                            text: lookChoice.modelData.name
                                            font: Kirigami.Theme.smallFont
                                            color: lookChoice.chosen ? root.accent : Kirigami.Theme.textColor
                                        }
                                    }
                                }
                            }
                        }
                        QQC2.Label {
                            visible: kcm.lookFailure.length > 0
                            Layout.fillWidth: true
                            wrapMode: Text.Wrap
                            font: Kirigami.Theme.smallFont
                            Accessible.role: Accessible.AlertMessage
                            Accessible.name: text
                            text: kcm.lookFailure === "journal"
                                ? root.t("Nothing was changed: how it is now could not be saved, and there would be no undo. The disk may be full.", "Non è cambiato niente: non si è potuto salvare com'è adesso, e non si potrebbe annullare. Forse il disco è pieno.")
                                : root.t("It could not be applied.", "Non si è potuto applicare.")
                        }
                        // the way back, and what else has changed
                        QQC2.Label {
                            readonly property var words: ({
                                style: root.t("buttons and fields", "pulsanti e campi"), icons: root.t("icons", "icone"), frames: root.t("window frames", "cornici delle finestre"),
                                panel: root.t("panel style", "stile del pannello"), pointer: root.t("pointer", "puntatore"), fonts: root.t("typeface", "carattere"),
                                start: root.t("start picture", "schermata di avvio")
                            })
                            visible: kcm.lookReplaced.length > 0
                            Layout.fillWidth: true
                            wrapMode: Text.Wrap
                            font: Kirigami.Theme.smallFont
                            color: root.hint
                            text: root.t("Also replaced, though you had chosen it: %1.", "Sostituito anche ciò che avevi scelto tu: %1.").arg(kcm.lookReplaced.map(part => words[part] ?? part).join(", "))
                        }
                        Kirigami.LinkButton {
                            visible: kcm.lookChangedHere
                            text: root.t("See or undo", "Rivedi o annulla")
                            activeFocusOnTab: true
                            onClicked: kcm.open("kcm_nglook")
                        }
                    }
                }

                QQC2.Label {
                    Layout.fillWidth: true
                    text: kcm.systemLine
                    color: root.hint
                    font: Kirigami.Theme.smallFont
                    elide: Text.ElideRight
                }
            }
        }
    }
}
