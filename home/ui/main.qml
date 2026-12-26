/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Settings NG's home (mock-up of 2026-12-23, "Riepilogo"): how the computer is, at a glance. A search in one's own words
// over what one may want to do and every page; the computer with what one changes most often; what there is to put right and
// what has just changed; the pages used most, each with how it is set; the guided paths.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.private.volume as Vol

NgPage {
    id: root

    readonly property HomeLook paint: HomeLook { around: root }

    readonly property var pageById: {
        const map = {};
        for (const page of kcm.pages) {
            map[page.id] = page;
        }
        return map;
    }

    // The goals, for the search: what one wants to do, in plain words, and the page that does it. "words" are what a search in one's
    // own words is matched against, in both languages.
    // "path" is the guided path's file, for the goals that have one: it opens in place of the page.
    function goal(en, it, metaEn, metaIt, tint, icon, pageId, words, path) {
        return { path: path ?? "", title: t(en, it), meta: t(metaEn, metaIt), tint: tint, icon: icon, page: pageId, words: (en + " " + it + " " + words).toLowerCase() };
    }
    // (the screens in use: with two already, the question is how they are arranged)
    readonly property int screensOn: Qt.application.screens.length
    readonly property var allGroups: [
        { name: t("Connect", "Collegare"), goals: [
            goal("Bluetooth headphones or speakers", "Cuffie o altoparlanti Bluetooth", "pair them, find them again", "associarle, ritrovarle", "#4a55c9", "network-bluetooth-symbolic", "kcm_ngbluetooth",
                 "bluetooth headset earbuds pair associa cuffie auricolari non si sentono audio", "Headphones.qml"),
            goal("Add a printer", "Aggiungere una stampante", "also on the network", "anche in rete", "#7085b0", "printer-symbolic", "kcm_printer_manager",
                 "printer print stampa stampare scanner"),
            goal(screensOn < 2 ? "Use a second screen" : screensOn === 2 ? "Arrange the two screens" : "Arrange the screens",
                 screensOn < 2 ? "Usare un secondo schermo" : screensOn === 2 ? "Disporre i due schermi" : "Disporre gli schermi",
                 "side by side, one above the other, the same", "accanto, uno sopra l'altro, uguali", "#6a5ad8", "video-display-symbolic", "kcm_ngscreens",
                 "monitor display projector proiettore tv televisore hdmi duplica duplicate estendi extend schermo esterno second secondo two due arrange move above below left right disporre disposizione spostare sopra sotto destra sinistra", "SecondScreen.qml"),
            goal("Connect to a network", "Collegarsi a una rete", "Wi‑Fi, cable, phone hotspot", "Wi‑Fi, cavo, hotspot del telefono", "#3f8fd9", "network-wireless-symbolic", "kcm_ngnetwork",
                 "wifi wi-fi internet rete password hotspot ethernet cavo vpn non va internet")
        ] },
        { name: t("Feel good at the screen", "Stare bene davanti allo schermo"), goals: [
            goal("Read text and windows better", "Leggere meglio testo e finestre", "size, with a preview", "dimensione, con anteprima", "#c2509a", "zoom-in-symbolic", "kcm_ngscreens",
                 "text small big bigger larger font size scale zoom testo piccolo grande ingrandire scala caratteri leggere", "ReadBetter.qml"),
            goal("Focus without notifications", "Concentrarsi senza notifiche", "do not disturb", "non disturbare", "#d9772f", "notifications-disabled-symbolic", "kcm_ngnotifications",
                 "notifications do not disturb focus silence notifiche non disturbare concentrarsi silenzio popup"),
            goal("Rest the eyes in the evening", "Riposare gli occhi la sera", "warm light by itself", "luce calda da sola", "#6a5ad8", "weather-clear-night-symbolic", "kcm_ngnight",
                 "night light evening warm blue eyes bright sera notte luce calda occhi blu luminoso troppo luminoso"),
            goal("Enlarge the screen or have it read aloud", "Ingrandire lo schermo o farselo leggere", "magnifying glass, colours, voice", "lente, colori, voce", "#8583a8", "zoom-in-symbolic", "kcm_ngaccess",
                 "accessibility magnifier zoom invert colour blind daltonic screen reader orca speech blind low vision pointer lost animations accessibilità lente ingrandimento ingrandire invertire colori daltonico daltonismo leggere ad alta voce voce cieco ipovedente vedo male puntatore perso animazioni"),
            goal("Write and point with less effort", "Scrivere e puntare con meno fatica", "keys one at a time, number pad", "tasti uno alla volta, tastierino", "#8583a8", "input-keyboard-symbolic", "kcm_ngaccess",
                 "accessibility sticky slow bounce keys tremor one hand number pad mouse keys deaf hearing visual bell flash accessibilità tasti permanenti lenti rimbalzo tremano mano tastierino numerico muovere puntatore senza mouse sordo sento suono lampo avviso"),
            goal("Make the battery last longer", "Far durare di più la batteria", "what uses it, what to change", "cosa consuma, cosa cambiare", "#2f9e6a", "battery-symbolic", "kcm_ngpower",
                 "battery power energy sleep suspend batteria energia dura poco consumo consumare risparmiare sospensione spegnimento", "BatteryLonger.qml"),
            goal("Use less electricity", "Consumare meno corrente", "when the screen goes off, when it sleeps", "quando si spegne lo schermo, quando si sospende", "#2f9e6a", "system-suspend-symbolic", "kcm_ngpower",
                 "power energy sleep suspend save saving bill energia consumo consuma consumi bolletta luce elettricità risparmiare risparmio sospensione spegnimento")
        // (one or the other: a battery to make last, or only the power that is used)
        ].filter(one => one.page !== "kcm_ngpower" || (one.path.length > 0) === words.hasBattery) },
        { name: t("Work faster", "Lavorare più veloce"), goals: [
            goal("Keyboard shortcuts", "Scorciatoie da tastiera", "learn and change them", "impararle e cambiarle", "#7085b0", "input-keyboard-symbolic", "kcm_keys",
                 "shortcut keys keyboard combination scorciatoie tasti combinazione tastiera"),
            goal("Handle windows and desktops", "Gestire finestre e scrivanie", "one click, corners, Alt+Tab", "un clic, angoli, Alt+Tab", "#4a55c9", "window-symbolic", "kcm_ngwindows",
                 "single click double click virtual desktop workspace hot corner edge snap half screen maximise alt tab switch windows focus animation effect blur clic singolo doppio clic scrivania desktop virtuale angolo angoli bordo metà schermo affiancare ingrandire cambiare finestra animazioni effetti ondeggiano sfocatura"),
            goal("Find my programs open already", "Trovare i programmi già aperti", "what starts by itself, what opens again", "cosa parte da solo, cosa si riapre", "#6a5ad8", "system-run-symbolic", "kcm_ngsession",
                 "autostart startup start by itself login items log in log out session restore open again reopen slow start script avvio automatico parte partono da solo da soli si apre all'avvio accensione accesso sessione riaprire riapre uscire spegnere chiede conferma avvio lento script"),
            goal("Open files with the right app", "Aprire i file con l'app giusta", "photos, PDF, music, links", "foto, PDF, musica, link", "#2f9e6a", "document-open-symbolic", "kcm_ngapps",
                 "default app browser email open with predefinita apri con programma"),
            goal("Put the time right", "Mettere l'ora giusta", "by itself, by hand, for another city", "da sola, a mano, per un'altra città", "#8583a8", "preferences-system-time-symbolic", "kcm_ngclock",
                 "clock time date hour wrong late early time zone city travel summer winter daylight saving orologio ora orario data sbagliata avanti indietro fuso orario città viaggio legale solare lancette sincronizzare"),
            goal("Find files and apps at once", "Ritrovare file e app al volo", "what the search looks at", "cosa guarda la ricerca", "#3f8fd9", "search-symbolic", "kcm_baloofile",
                 "search find index files cerca trova ricerca indicizzazione file"),
            goal("The sounds of the system", "Scegliere i suoni del sistema", "or silence them", "o silenziarli", "#d9772f", "audio-volume-high-symbolic", "kcm_ngsound",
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

    function openItem(item) {
        if (item.path) {
            kcm.push(item.path);
        } else {
            kcm.open(item.page);
        }
    }

    // words that say nothing about what one is looking for (all without accents: see HomeWords.plain)
    readonly property var emptyWords: ["the", "and", "too", "very", "want", "would", "like", "how", "can", "are", "not", "with", "for", "from", "this", "that", "out", "runs", "does", "more", "less",
                                       "troppo", "troppa", "molto", "poco", "piu", "meno", "voglio", "vorrei", "come", "posso", "che", "non", "con", "per", "una", "uno", "del", "della", "gli", "mio", "mia", "sono", "questo", "quando"]

    // (the same, as short as a word that says something: "tv", "pc", "4k")
    readonly property var emptyShortWords: ["a", "i", "an", "as", "at", "be", "by", "do", "go", "he", "if", "in", "is", "it", "me", "my", "no", "of", "on", "or", "so", "to", "up", "us", "we",
                                            "e", "o", "ad", "ai", "al", "ci", "da", "di", "ed", "ha", "ho", "il", "io", "la", "le", "li", "lo", "ma", "mi", "ne", "se", "si", "su", "ti", "tu", "un", "va", "vi"]

    // what one does to any setting: it counts only if nothing else is said
    readonly property var verbs: ["change", "set", "choose", "adjust", "use", "make", "put", "turn", "get", "cambiare", "cambia", "cambio", "modificare", "modifica", "impostare", "imposta", "scegliere", "scegli",
                                  "regolare", "regola", "usare", "mettere", "metti", "fare"]

    function wordsOf(text) {
        return words.plain(text).split(/[\s,.;:!?«»"“”'’()&\/]+/).filter(word => word.length > 0);
    }
    // How well a word is answered, 0: not at all. In the name first of all, whole or as another form of it ("volume",
    // "volumi"), then as a word of its own among those it goes by, then anywhere in them.
    // A short word only counts whole, or at the start of one while it is still being typed: "tv" is not in "attività",
    // nor "due" in "individuare"
    function fit(word, name, others) {
        if (name.includes(word)) {
            return 7;
        }
        const root = word.length >= 5 ? word.replace(/[aeiou]$/, "") : word;
        if (word.length > 2 && name.some(one => one.startsWith(root))) {
            return 6;
        }
        return others.list.includes(word) ? 3 : word.length > 3 && others.text.includes(word) || word.length === 3 && others.list.some(one => one.startsWith(word)) ? 1 : 0;
    }
    // (made once, not at every key)
    readonly property var answers: {
        const list = [];
        for (const group of allGroups) {
            // (a page that is not on this computer has no goal; a guided path does without it)
            for (const g of group.goals.filter(one => one.path || pageById[one.page])) {
                list.push({ first: 2, name: wordsOf(g.title), others: { list: wordsOf(g.words), text: words.plain(g.words) },
                            shown: { kind: "goal", title: g.title, meta: g.meta, tint: g.tint, icon: g.icon, page: g.page, path: g.path } });
            }
        }
        for (const p of kcm.pages) {
            const others = p.name + " " + p.keywords.replace(/;/g, " ") + " " + p.description + " " + p.category;
            // (of two that do as well, the advanced one comes second)
            list.push({ first: p.advanced ? -0.5 : 0, name: wordsOf(p.name), others: { list: wordsOf(others), text: words.plain(others) },
                        shown: { kind: "page", title: p.name, meta: p.category, tint: p.tint, icon: words.glyphOf(p), page: p.id } });
        }
        return list;
    }

    // What a search in one's own words finds: what answers more of the words first, then what answers them better, best of
    // all if they are its whole name; a goal before a page that does as well
    function search(text) {
        const said = wordsOf(text).filter(word => !emptyWords.includes(word) && !emptyShortWords.includes(word));
        const strong = said.filter(word => !verbs.includes(word));
        const wanted = strong.length > 0 ? strong : said;
        const scored = [];
        for (const answer of answers) {
            const fits = wanted.map(word => fit(word, answer.name, answer.others)).filter(one => one > 0);
            if (fits.length > 0) {
                const whole = answer.name.every(word => wanted.includes(word)) ? 3 : 0;
                scored.push({ score: fits.length * 10 + fits.reduce((sum, one) => sum + one, answer.first + whole), shown: answer.shown });
            }
        }
        return scored.sort((a, b) => b.score - a.score).slice(0, 12).map(one => one.shown);
    }

    // (another page of ours opens a guided path: only one of these)
    function openWanted() {
        const file = kcm.takeWanted();
        if (paths.some(one => one.file === file)) {
            while (kcm.depth > 1) {
                kcm.pop();
            }
            kcm.push(file);
        }
    }
    Connections {
        target: kcm
        function onWanted() { root.openWanted(); }
    }

    // the guided paths, on the last line
    readonly property var paths: [
        { text: t("read text better", "leggere meglio il testo"), file: "ReadBetter.qml", shown: true },
        { text: screensOn < 2 ? t("use a second screen", "usare un secondo schermo") : screensOn === 2 ? t("arrange the two screens", "disporre i due schermi") : t("arrange the screens", "disporre gli schermi"), file: "SecondScreen.qml", shown: true },
        { text: t("connect headphones", "collegare le cuffie"), file: "Headphones.qml", shown: true },
        { text: t("make the battery last", "far durare la batteria"), file: "BatteryLonger.qml", shown: words.hasBattery }
    ].filter(one => one.shown)

    topPadding: 14
    bottomPadding: 18

    Component.onCompleted: {
        Qt.callLater(root.openWanted);
        kcm.silence.setPage(root);
        tellBluetooth();
        kcm.refresh();
    }
    // back here: things may have been put right meanwhile
    onVisibleChanged: {
        if (visible) {
            kcm.refresh();
        } else {
            forget();
        }
    }
    // what went wrong is told until one goes elsewhere: then things are shown as they are
    function forget() {
        kcm.network.dismiss();
        kcm.brightness.dismiss();
        kcm.night.dismissError();
        kcm.silence.dismissError();
        kcm.attention.dismiss();
        kcm.changes.dismiss();
        bluetooth.failed = false;
    }
    Connections {
        target: root.Window.window
        function onActiveChanged() {
            if (root.Window.window.active && root.visible) {
                // (back from the program that was opened)
                if (kcm.attention.outcome.result === "started") {
                    kcm.attention.dismiss();
                }
                kcm.refresh();
            }
        }
    }

    BluetoothState {
        id: bluetooth
        onThereChanged: root.tellBluetooth()
        onWorkingChanged: root.tellBluetooth()
    }
    function tellBluetooth() {
        kcm.attention.tellBluetooth(bluetooth.there, bluetooth.working);
    }
    QtObject {
        id: sound
        // (with no card PulseAudio makes up an output that nobody hears)
        readonly property var sink: Vol.PreferredDevice.sink && Vol.PreferredDevice.sink.name !== "auto_null" ? Vol.PreferredDevice.sink : null
        readonly property int percent: sink ? Math.round(sink.volume / 65536 * 100) : 0
        readonly property bool muted: sink !== null && sink.muted
        // what one hears it from: the port says it better than the name of the card
        readonly property string whose: {
            const port = sink?.ports && sink.activePortIndex >= 0 ? sink.ports[sink.activePortIndex] : null;
            return !sink ? "" : /headphone|headset/i.test(port?.name ?? "") ? root.t("Headphones", "Cuffie") : /speaker/i.test(port?.name ?? "") ? root.t("Speakers", "Altoparlanti") : sink.description;
        }
        function set(percent) {
            // (who moves it wants to hear it)
            if (sink.muted) {
                sink.muted = false;
            }
            sink.volume = Math.round(65536 * percent / 100);
        }
    }
    HomeWords { id: words; page: root; bluetooth: bluetooth; sound: sound }
    PinsSheet { id: pins; opener: choosePins; page: root; words: words; parent: root.QQC2.Overlay.overlay }

    ColumnLayout {
        spacing: 15

        // the search, in one's own words
        QQC2.TextField {
            id: searchField
            objectName: "homeSearch"
            Layout.fillWidth: true
            Layout.preferredHeight: Math.max(42, implicitHeight)
            leftPadding: 46
            rightPadding: 46
            verticalAlignment: TextInput.AlignVCenter
            placeholderText: root.t("Search, or say it in your own words: “the screen is too bright in the evening”", "Cerca, o dillo con parole tue: «lo schermo è troppo luminoso la sera»")
            placeholderTextColor: root.paint.soft
            color: root.paint.ink
            inputMethodHints: Qt.ImhNoPredictiveText
            Accessible.role: Accessible.EditableText
            Accessible.searchEdit: true
            Accessible.name: root.t("Search a setting", "Cerca un'impostazione")
            onAccepted: if (found.count > 0) root.openItem(found.model[0])
            Keys.onEscapePressed: event => {
                event.accepted = text.length > 0;
                clear();
            }
            background: Rectangle {
                radius: height / 2
                color: root.paint.hover
                border.color: root.paint.edge
                FocusRing { shown: searchField.activeFocus; around: parent.radius; gap: 0 }
            }
            Kirigami.Icon { x: searchField.mirrored ? parent.width - 33 : 17; anchors.verticalCenter: parent.verticalCenter; width: 16; height: 16; source: "search-symbolic"; isMask: true; color: root.paint.soft }
            QQC2.AbstractButton {
                x: searchField.mirrored ? 7 : parent.width - 35
                anchors.verticalCenter: parent.verticalCenter
                width: 28
                height: 28
                visible: searchField.text.length > 0
                hoverEnabled: true
                Accessible.name: root.t("Clear the search", "Cancella la ricerca")
                Keys.onReturnPressed: click()
                onClicked: {
                    searchField.clear();
                    searchField.forceActiveFocus(Qt.OtherFocusReason);
                }
                HoverHandler { cursorShape: Qt.ArrowCursor }
                background: Rectangle { radius: 14; color: parent.hovered ? root.paint.line : "transparent"; FocusRing { shown: parent.parent.visualFocus; around: 14; gap: -2 } }
                contentItem: Item { Kirigami.Icon { anchors.centerIn: parent; width: 14; height: 14; source: "window-close-symbolic"; isMask: true; color: root.paint.soft } }
            }
        }

        // its answers, in place of the rest
        GridLayout {
            visible: searchField.text.length > 0 && found.count > 0
            Layout.fillWidth: true
            columns: Math.max(1, Math.min(3, Math.floor(width / 270)))
            uniformCellWidths: true
            columnSpacing: 10
            rowSpacing: 10
            Repeater {
                id: found
                model: root.search(searchField.text)
                delegate: PageShortcut {
                    required property var modelData
                    page: root
                    framed: true
                    Layout.fillHeight: true
                    name: modelData.title
                    value: modelData.meta
                    glyph: modelData.icon
                    tint: modelData.tint
                    onClicked: root.openItem(modelData)
                }
            }
        }
        Kirigami.PlaceholderMessage {
            Layout.fillWidth: true
            Layout.topMargin: Kirigami.Units.gridUnit * 2
            visible: searchField.text.length > 0 && found.count === 0
            text: root.t("Nothing found: try other words", "Non ho trovato nulla: prova con altre parole")
        }

        HeroPanel {
            visible: searchField.text.length === 0
            Layout.fillWidth: true
            page: root
            words: words
            bluetooth: bluetooth
            sound: sound
        }

        // what to put right, and what has just changed
        Rectangle {
            visible: searchField.text.length === 0
            Layout.fillWidth: true
            implicitHeight: halves.implicitHeight + 26
            // (a card as those of the other pages)
            radius: 14
            color: root.paint.cardColor
            border.color: root.paint.cardEdge
            GridLayout {
                id: halves
                readonly property bool beside: parent.width >= 720
                anchors.fill: parent
                anchors.margins: 13
                anchors.leftMargin: 20
                anchors.rightMargin: 20
                columns: beside ? 3 : 1
                columnSpacing: 20
                rowSpacing: 14
                FixHalf { Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 1; page: root; words: words; bluetooth: bluetooth }
                Rectangle { Layout.fillHeight: halves.beside; Layout.fillWidth: !halves.beside; implicitWidth: 1; implicitHeight: 1; color: root.paint.line }
                ChangesHalf { Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 1; page: root; words: words }
            }
        }

        // the pages at hand
        ColumnLayout {
            visible: searchField.text.length === 0
            Layout.fillWidth: true
            spacing: 4
            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: 20
                Layout.rightMargin: 20
                spacing: 10
                QQC2.Label { Layout.fillWidth: true; text: root.t("The pages you open most", "Le pagine che apri di più"); color: root.paint.ink; font.weight: Font.DemiBold; elide: Text.ElideRight; Accessible.role: Accessible.Heading }
                WordLink { id: choosePins; page: root; objectName: "choosePins"; text: root.t("Choose which to keep here", "Scegli quali tenere qui"); more: true; onClicked: pins.open() }
            }
            GridLayout {
                Layout.fillWidth: true
                Layout.leftMargin: 8
                Layout.rightMargin: 8
                // (six: in rows of three, two or one, that leave none alone)
                columns: Math.max(1, Math.min(3, Math.floor((width + 10) / 250)))
                uniformCellWidths: true
                columnSpacing: 10
                rowSpacing: 2
                Repeater {
                    model: kcm.topPages.pages
                    delegate: PageShortcut {
                        required property var modelData
                        page: root
                        name: modelData.name
                        value: words.valueOf(modelData.id) || modelData.category
                        glyph: words.glyphOf(modelData)
                        tint: modelData.tint
                        onClicked: kcm.open(modelData.id)
                    }
                }
            }
        }

        // the guided paths
        ColumnLayout {
            visible: searchField.text.length === 0
            Layout.fillWidth: true
            Layout.leftMargin: 20
            Layout.rightMargin: 20
            spacing: 10
            Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: root.paint.line }
            Flow {
                Layout.fillWidth: true
                // (the room between two of them is their own: a second row stays close to the first)
                QQC2.Label { text: root.t("Step by step, with me:", "Ti accompagno passo passo:"); color: root.paint.soft; topPadding: 2; bottomPadding: 2; rightPadding: 20 }
                Repeater {
                    model: root.paths
                    delegate: Item {
                        required property var modelData
                        implicitWidth: path.implicitWidth + 20
                        implicitHeight: path.implicitHeight + 2
                        WordLink { id: path; page: root; text: parent.modelData.text; onClicked: kcm.push(parent.modelData.file) }
                    }
                }
            }
        }
    }
}
