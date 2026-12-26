/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Settings NG, Mouse & touchpad: the kinds of pointing device that are there, a card for the one that is picked with
// what one changes most, and a place to try it. Whatever is changed acts at once. Acceleration, more buttons, click
// areas stay on KDE's two pages.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

NgPage {
    id: root
    // (the sidebar's name for it)
    title: kcm.parts.touchpad ? t("Mouse & touchpad", "Mouse e touchpad") : t("Mouse", "Mouse")

    // -1 to 1, as the devices count it
    readonly property var pointerSteps: Array.from({ length: 21 }, (_, i) => (i - 10) / 10)
    // (how many times the usual one, up to what KDE's pages allow: the usual one is in the middle here too)
    readonly property var scrollSteps: [0.1, 0.2, 0.3, 0.4, 0.5, 0.75, 1, 1.5, 2, 3, 5, 10, 20]
    readonly property var speeds: [t("Very slow", "Lentissima"), t("Slow", "Lenta"), t("Normal", "Normale"), t("Fast", "Veloce"), t("Very fast", "Velocissima")]
    function pointerWords(speed) {
        return speeds[speed < -0.65 ? 0 : speed < -0.15 ? 1 : speed <= 0.15 ? 2 : speed <= 0.65 ? 3 : 4];
    }
    function scrollWords(factor) {
        return speeds[factor < 0.35 ? 0 : factor < 0.95 ? 1 : factor <= 1.05 ? 2 : factor <= 3 ? 3 : 4];
    }

    // a setting as it is called here
    function nameOf(property, kind) {
        switch (property) {
        case "enabled": return kind === "stick" ? stickHead.text : kind === "mouse" ? "Mouse" : padHead.text;
        case "pointerAcceleration": return t("Pointer speed", "Velocità del puntatore");
        case "scrollFactor": return t("Scrolling speed", "Velocità di scorrimento");
        case "naturalScroll": return t("Direction of scrolling", "Verso dello scorrimento");
        case "tapToClick": return t("Tap to click", "Tocca per fare clic");
        case "disableWhileTyping": return t("Pause while you type", "In pausa mentre scrivi");
        case "disableEventsOnExternalMouse": return t("Rest while a mouse is in use", "A riposo quando usi un mouse");
        case "leftHanded": return t("For the left hand", "Per la mano sinistra");
        }
        return "";
    }

    // the columns of the rows, as wide as the longest text in the letters one has
    FontMetrics { id: letters; font: Kirigami.Theme.defaultFont }
    function widest(texts) {
        return letters.font, Math.ceil(Math.max(...texts.map(text => letters.advanceWidth(text)))) + 2;
    }
    readonly property real nameWidth: widest([nameOf("pointerAcceleration"), nameOf("scrollFactor")]) + 14
    readonly property real wordWidth: widest([...speeds, t("Different", "Diverse")])

    // the devices: a card for one kind at a time, so that the place to try it stays in sight
    readonly property var kinds: ["touchpad", "mouse", "stick"].filter(kind => kcm[kind].there)
    property string picked
    readonly property string current: kinds.includes(picked) ? picked : kinds[0] ?? ""
    // (the red one is Lenovo's; others make it grey or blue)
    readonly property bool red: (kcm.stick.names ?? "").toLowerCase().includes("trackpoint")
    function kindName(kind) {
        return kind === "touchpad" ? "Touchpad" : kind === "mouse" ? "Mouse" : red ? "TrackPoint" : t("Pointing stick", "Levetta tra i tasti");
    }
    function kindIcon(kind) {
        return kind === "touchpad" ? "input-touchpad-symbolic" : kind === "mouse" ? "input-mouse-symbolic" : "media-record-symbolic";
    }
    function kindTint(kind) {
        return kind === "touchpad" ? "#4a55c9" : kind === "mouse" ? "#17877f" : red ? "#c23b3b" : "#5a6b8c";
    }

    readonly property bool nothing: kcm.state === "here" && !kcm.touchpad.there && !kcm.mouse.there && !kcm.stick.there
    readonly property bool any: kcm.touchpad.there || kcm.mouse.there || kcm.stick.there
    // the devices take what is asked of them
    readonly property bool ready: kcm.state === "here"

    // (the question goes away with the button that answered it: the keyboard goes back to the switch)
    function focusHead(kind, keyboard) {
        picked = kind;
        if (keyboard) {
            const head = kind === "stick" ? stickHead : padHead;
            Qt.callLater(() => head.takeFocus());
        }
    }

    // (what was changed elsewhere meanwhile)
    onVisibleChanged: if (visible) kcm.refresh()

    // nothing but what the device can do
    component Bare: Hint {
        required property var its
        visible: Object.keys(its.can).filter(property => property !== "enabled").length === 0
        text: root.t("This device has nothing to set here.", "Questo dispositivo non ha niente da regolare qui.")
    }
    // all the devices of a kind together, or one
    component Which: RowLayout {
        id: which
        required property string kind
        readonly property var list: kcm.several[kind] ?? []
        readonly property string current: kcm.chosen[kind] ?? ""
        visible: list.length > 1
        Layout.fillWidth: true
        spacing: 12
        QQC2.Label { Layout.preferredWidth: root.nameWidth; text: root.t("What you change", "Cosa regoli") }
        QQC2.ComboBox {
            Layout.fillWidth: true
            readonly property var choices: [{ id: "", name: which.kind === "mouse" ? root.t("All %1 mice together", "Tutti e %1 i mouse insieme").arg(which.list.length) : root.t("All %1 together", "Tutti e %1 insieme").arg(which.list.length) },
                                            ...which.list]
            model: choices
            textRole: "name"
            valueRole: "id"
            enabled: !kcm.question.kind
            wheelEnabled: false
            currentIndex: Math.max(0, choices.findIndex(choice => choice.id === which.current))
            Accessible.name: root.t("What you change", "Cosa regoli")
            onActivated: kcm.choose(which.kind, currentValue)
        }
    }
    // the one chosen among several is not there now
    component Missing: Hint {
        required property string kind
        readonly property string name: kcm.missing[kind] ?? ""
        visible: name.length > 0
        text: root.t("“%1” is not connected: what you change now goes to what is left. When it returns, it is chosen again.", "«%1» non è collegato: ora ciò che cambi vale per ciò che resta. Quando torna, è di nuovo scelto.").arg(name)
    }
    component Mixed: Hint {
        required property var its
        visible: Object.keys(its.mixed).length > 0
        text: root.t("They are not set alike: what you change here goes to all of them.", "Non sono regolati allo stesso modo: ciò che cambi qui vale per tutti.")
    }

    ColumnLayout {
        spacing: Kirigami.Units.largeSpacing

        Card {
            visible: kcm.state === "asking" || (kcm.state === "away" && !root.any)
            Empty {
                busy: true
                text: kcm.state === "asking" ? root.t("Looking for your devices…", "Cerco i tuoi dispositivi…") : root.t("The desktop is not answering yet…", "Il desktop non risponde ancora…")
            }
        }
        Card {
            visible: kcm.state === "none"
            Empty {
                icon: "input-mouse-symbolic"
                text: root.t("The pointers cannot be set in this session", "In questa sessione i puntatori non si possono regolare")
                hint: root.t("To set them, log in with the session “Plasma (Wayland)”.", "Per regolarli, entra con la sessione «Plasma (Wayland)».")
            }
        }
        Card {
            visible: root.nothing
            Empty {
                icon: "input-mouse-symbolic"
                text: kcm.parts.battery ? root.t("No mouse and no touchpad", "Nessun mouse e nessun touchpad") : root.t("No mouse", "Nessun mouse")
                hint: root.t("Plug one into a USB port: it shows up here by itself.", "Attaccane uno a una presa USB: compare qui da solo.")
                QQC2.Button { visible: kcm.parts.bluetooth; text: root.t("Connect one by Bluetooth", "Collegane uno col Bluetooth"); onClicked: kcm.openPage("kcm_ngbluetooth") }
            }
        }
        Notice {
            visible: kcm.state === "away" && root.any
            icon: "view-refresh-symbolic"
            text: root.t("The desktop is starting again: a moment.", "Il desktop si sta riavviando: un momento.")
        }
        Notice {
            visible: kcm.stranded && !kcm.question.kind
            text: root.t("No pointer is on. With the keyboard: Tab to the switch, or to “Turn it on”, then the space bar.", "Nessun puntatore è acceso. Con la tastiera: Tab fino all'interruttore, o ad «Accendi», poi la barra spaziatrice.")
        }

        Devices { page: root; visible: root.kinds.length > 1 }
        Words { page: root }

        // the touchpad
        Card {
            visible: root.current === "touchpad"
            enabled: root.ready
            Accessible.name: "Touchpad"
            Toggle {
                id: padHead
                visible: true
                page: root
                kind: "touchpad"
                property: "enabled"
                icon: root.kinds.length > 1 ? "" : root.kindIcon(kind)
                tint: root.kindTint(kind)
                title: true
                text: root.t("Use the touchpad", "Usa il touchpad")
                on: its.can.enabled ? its.values.enabled ?? false : true
                switchEnabled: (its.can.enabled ?? false) && !(kcm.question.kind === "touchpad" && !kcm.question.until)
                hint: on && (its.values.disableEventsOnExternalMouse ?? false) && kcm.mouseThere ? root.t("It rests while you use the mouse", "Riposa mentre usi il mouse") : its.names ?? ""
            }
            // (also while it is off: the other one may be the one to set)
            Which { kind: "touchpad" }
            Missing { kind: "touchpad" }
            ColumnLayout {
                visible: padHead.on
                Layout.fillWidth: true
                spacing: 12
                Mixed { its: kcm.touchpad }
                SpeedRow { page: root; kind: "touchpad"; property: "pointerAcceleration"; steps: root.pointerSteps; words: root.pointerWords }
                SpeedRow { page: root; kind: "touchpad"; property: "scrollFactor"; steps: root.scrollSteps; words: root.scrollWords }
                Direction { page: root; kind: "touchpad" }
                Divider { visible: tap.visible || typing.visible || resting.visible }
                Toggle { id: tap; page: root; kind: "touchpad"; property: "tapToClick"; text: root.nameOf(property); note: root.t("A light tap is enough, without pressing", "Basta un tocco leggero, senza premere") }
                Toggle { id: typing; page: root; kind: "touchpad"; property: "disableWhileTyping"; text: root.nameOf(property); note: root.t("The palm does not move the pointer", "Il palmo non sposta il puntatore") }
                Toggle {
                    id: resting
                    page: root
                    kind: "touchpad"
                    property: "disableEventsOnExternalMouse"
                    text: root.nameOf(property)
                    note: root.t("A receiver left plugged in may be enough", "Può bastare un ricevitore lasciato attaccato")
                    switchEnabled: !(kcm.question.kind ?? "")
                }
                Bare { its: kcm.touchpad }
            }
        }

        // the mice
        Card {
            id: mice
            readonly property var its: kcm.mouse
            readonly property bool one: root.kinds.length < 2
            visible: root.current === "mouse"
            enabled: root.ready
            Accessible.name: "Mouse"
            RowLayout {
                // (the tab says "Mouse", and the row below which ones)
                visible: mice.one || !kcm.several.mouse
                Layout.fillWidth: true
                spacing: 12
                Tile { visible: mice.one; icon: root.kindIcon("mouse"); tint: root.kindTint("mouse"); lit: mice.its.values.enabled ?? true }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 1
                    QQC2.Label { Layout.fillWidth: true; text: mice.one ? "Mouse" : mice.its.names ?? ""; textFormat: Text.PlainText; elide: Text.ElideRight; font.weight: Font.DemiBold }
                    Hint { visible: mice.one; text: mice.its.names ?? ""; wrapMode: Text.NoWrap; elide: Text.ElideRight }
                }
            }
            Notice {
                visible: (mice.its.can.enabled ?? false) && !mice.its.values.enabled
                text: root.t("It is off: it moves nothing.", "È spento: non muove niente.")
                QQC2.Button { text: root.t("Turn it on", "Accendi"); onClicked: kcm.set("mouse", "enabled", true) }
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 12
                Which { kind: "mouse" }
                Missing { kind: "mouse" }
                Mixed { its: kcm.mouse }
                SpeedRow { page: root; kind: "mouse"; property: "pointerAcceleration"; steps: root.pointerSteps; words: root.pointerWords }
                SpeedRow { page: root; kind: "mouse"; property: "scrollFactor"; steps: root.scrollSteps; words: root.scrollWords }
                Direction { page: root; kind: "mouse" }
                Divider { visible: hand.visible }
                Toggle { id: hand; page: root; kind: "mouse"; property: "leftHanded"; text: root.nameOf(property); note: root.t("The main click goes to the button on the right", "Il clic principale passa al tasto destro") }
                Bare { its: kcm.mouse }
            }
        }

        // the stick
        Card {
            visible: root.current === "stick"
            enabled: root.ready
            Accessible.name: root.kindName("stick")
            Toggle {
                id: stickHead
                visible: true
                page: root
                kind: "stick"
                property: "enabled"
                icon: root.kinds.length > 1 ? "" : root.kindIcon(kind)
                tint: root.kindTint(kind)
                title: true
                text: root.red ? root.t("Use the TrackPoint", "Usa il TrackPoint") : root.t("Use the pointing stick", "Usa la levetta tra i tasti")
                on: its.can.enabled ? its.values.enabled ?? false : true
                switchEnabled: (its.can.enabled ?? false) && !(kcm.question.kind === "stick" && !kcm.question.until)
                hint: root.red ? root.t("The little red stick among the keys", "Il pallino rosso in mezzo ai tasti") : root.t("The little stick among the keys", "Il pallino in mezzo ai tasti")
            }
            // (also while it is off: the other one may be the one to set)
            Which { kind: "stick" }
            Missing { kind: "stick" }
            ColumnLayout {
                visible: stickHead.on
                Layout.fillWidth: true
                spacing: 12
                Mixed { its: kcm.stick }
                SpeedRow { page: root; kind: "stick"; property: "pointerAcceleration"; steps: root.pointerSteps; words: root.pointerWords }
                SpeedRow { page: root; kind: "stick"; property: "scrollFactor"; steps: root.scrollSteps; words: root.scrollWords }
                Direction { page: root; kind: "stick" }
                Hint { visible: kcm.stick.held ?? false; text: root.t("To scroll with it, hold the middle button and push.", "Per scorrere, tieni premuto il tasto centrale e spingi.") }
                Divider { visible: stickHand.visible }
                Toggle { id: stickHand; page: root; kind: "stick"; property: "leftHanded"; text: root.nameOf(property); note: root.t("The main click goes to the button on the right", "Il clic principale passa al tasto destro") }
                Bare { its: kcm.stick }
            }
        }

        Card {
            visible: root.any
            title: root.t("Try it here", "Prova qui")
            subtitle: root.t("Speed, clicks and scrolling", "Velocità, clic e scorrimento")
            TryArea { page: root }
        }

        Card {
            GoRow {
                page: root
                symbol: "input-mouse-symbolic"
                hint: root.t("Another picture for the pointer, or a larger one", "Un'altra figura per il puntatore, o più grande")
                text: root.t("Look and size", "Aspetto e dimensione")
                onClicked: kcm.openPage("kcm_cursortheme")
            }
            GoRow {
                page: root
                visible: kcm.mouse.there || kcm.stick.there || root.nothing
                hint: root.t("Acceleration, the other buttons, middle click with two", "Accelerazione, gli altri tasti, clic centrale con due")
                text: root.t("Advanced mouse", "Mouse avanzato")
                onClicked: kcm.openPage("kcm_mouse")
            }
            GoRow {
                page: root
                visible: kcm.touchpad.there
                hint: root.t("Acceleration, where one clicks, scrolling at the edge, middle click", "Accelerazione, zone dei clic, scorrimento sul bordo, clic centrale")
                text: root.t("Advanced touchpad", "Touchpad avanzato")
                onClicked: kcm.openPage("kcm_touchpad")
            }
        }
    }
}
