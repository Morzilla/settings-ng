/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Settings NG, Accessibility: by what is hard, not by how it is called. What changes the whole screen, or speaks, is on
// trial first and goes back by itself; what other pages already set is only linked. The rest stays on KDE's page.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

NgPage {
    id: root

    // (here the small text is at least 4.5 to 1 also on the light cards)
    readonly property real hintPaleness: look.dark ? 0.12 : 0.05
    // the things by their name, for the strip at the top to find them
    property var rows: ({})
    readonly property var tried: ["zoom", "lens", "invert", "colours", "reader"]
    // something has been turned on or off here: from then on nothing moves by itself
    property bool used
    readonly property var glyphs: ({ zoom: "zoom", lens: "lens", invert: "invert", colours: "colours", reader: "voice", flash: "flash", sticky: "sticky", slow: "slow", bounce: "bounce", mouse: "pad", still: "still" })
    // little room for the size of the letters: things go one below the other
    readonly property bool narrow: width < letters.height * 38
    // (what is under a name stays under it, as long as there is room for it)
    readonly property bool tight: width < letters.height * 24
    FontMetrics { id: letters; font: Kirigami.Theme.defaultFont }

    function nameOf(what) {
        switch (what) {
        case "zoom": return t("Enlarged screen", "Schermo ingrandito");
        case "lens": return t("Magnifying glass", "Lente d'ingrandimento");
        case "invert": return t("Inverted colours", "Colori invertiti");
        case "colours": return t("Corrected colours", "Colori corretti");
        case "reader": return t("Screen reader", "Lettura dello schermo");
        case "flash": return t("Flash instead of the sound", "Lampo al posto del suono");
        case "sticky": return t("Keys one at a time", "Tasti uno alla volta");
        case "slow": return t("Keys to hold down", "Tasti da tenere premuti");
        case "bounce": return t("Double presses ignored", "Doppie pressioni ignorate");
        case "mouse": return t("Pointer from the number pad", "Puntatore dal tastierino");
        case "still": return t("No animations", "Niente animazioni");
        }
        return what;
    }
    function why(reason) {
        switch (reason) {
        case "locked": return t("Set by who manages this computer", "Fissato da chi gestisce questo computer");
        case "missing": return t("This computer cannot do it", "Questo computer non può farlo");
        case "session": return kcm.state === "away" ? t("The desktop is starting again…", "Il desktop si sta riavviando…")
                      : kcm.state === "asking" ? t("A moment…", "Un momento…") : t("Only in the session “Plasma (Wayland)”", "Solo nella sessione «Plasma (Wayland)»");
        case "orca": return t("The program that reads the screen, Orca, is not installed: you find it in the software centre", "Orca, il programma che legge lo schermo, non è installato: lo trovi nel centro software");
        case "service": return t("The part of Plasma that starts it is missing", "Manca la parte di Plasma che la avvia");
        case "repeat": return t("It works only if a key held down goes on writing: turn that on in “Keyboard”", "Funziona solo se un tasto tenuto premuto continua a scrivere: attivalo in «Tastiera»");
        case "slow": return t("It does not work together with “A key counts only if held down”", "Non funziona insieme a «Un tasto vale solo se tenuto premuto»");
        case "sticky": return t("It does not work together with “Keys one at a time”", "Non funziona insieme a «Tasti uno alla volta»");
        }
        return "";
    }
    function wentWrong(why) {
        switch (why) {
        case "write": return t("It could not be saved: the file of the settings cannot be written. Nothing has changed.", "Non si è potuto salvare: il file delle impostazioni non si può scrivere. Non è cambiato niente.");
        case "failed": return t("It did not work: all is as before.", "Non ha funzionato: è tutto come prima.");
        case "time": return t("Nobody said to keep it: it is as before.", "Nessuno ha detto di tenerlo: è tornato com'era.");
        }
        return "";
    }
    // the values there are to choose, and the user's own if there is one (0: none)
    function delays(values, own) {
        const all = own > 0 ? [...values, own].sort((a, b) => a - b) : values;
        return all.map(value => {
            const seconds = Number(value / 1000).toLocaleString(Qt.locale(), "f", value % 1000 === 0 ? 0 : value % 100 === 0 ? 1 : 2);
            return { value, text: seconds + " s", spoken: t("%1 seconds", "%1 secondi").arg(seconds) };
        });
    }

    // (values from KDE's page: they stay among the choices, for one to be able to go back to them)
    readonly property var usualSlow: [500, 1000, 1500]
    readonly property var usualBounce: [200, 500, 1000]
    readonly property var usualMotion: [100, 50, 0]
    property int ownSlow
    property int ownBounce
    property int ownMotion
    function noteOwn() {
        const now = kcm.values;
        ownSlow = usualSlow.includes(now.slowDelay) ? ownSlow : now.slowDelay;
        ownBounce = usualBounce.includes(now.bounceDelay) ? ownBounce : now.bounceDelay;
        ownMotion = usualMotion.includes(now.animations) ? ownMotion : now.animations;
    }
    Connections {
        target: kcm
        function onChanged() { root.noteOwn(); }
    }

    // how large it is now, for the zoom and for the lens
    component Sizes: RowLayout {
        spacing: 8
        QQC2.Button { Layout.minimumHeight: 36; icon.name: "zoom-out-symbolic"; text: root.t("Smaller", "Più piccolo"); onClicked: kcm.zoom(false) }
        QQC2.Button { Layout.minimumHeight: 36; icon.name: "zoom-in-symbolic"; text: root.t("Larger", "Più grande"); onClicked: kcm.zoom(true) }
    }

    Component.onCompleted: {
        noteOwn();
        kcm.watch(true);
    }
    onVisibleChanged: kcm.watch(visible)

    ColumnLayout {
        spacing: Kirigami.Units.largeSpacing

        NowOn { page: root }
        Notice {
            visible: kcm.state === "none"
            text: root.t("In this session the desktop does not take these settings. Log in with “Plasma (Wayland)” to have them all.", "In questa sessione il desktop non segue queste impostazioni. Entra con «Plasma (Wayland)» per averle tutte.")
        }
        Notice {
            visible: kcm.state === "away"
            icon: "view-refresh-symbolic"
            text: root.t("The desktop is starting again: a moment.", "Il desktop si sta riavviando: un momento.")
        }

        Card {
            title: root.t("Seeing", "Vedere")
            GoRow {
                page: root
                glyph: "text"
                text: root.t("Larger text", "Testo più grande")
                hint: root.t("You choose it by looking at a sample", "Lo scegli guardando un esempio")
                onClicked: kcm.openPage("kcm_ngsettingshome", "ReadBetter.qml")
            }
            ThingRow {
                id: zoom
                page: root
                what: "zoom"
                glyph: "zoom"
                tint: "#3f8fd9"
                open: true
                text: root.t("Enlarge the whole screen", "Ingrandisci tutto lo schermo")
                hint: root.t("What you see follows the pointer", "Ciò che vedi segue il puntatore")
                Flow {
                    Layout.fillWidth: true
                    spacing: 16
                    component Keys: Row {
                        id: keys
                        required property string which
                        property string says
                        visible: (kcm.keys[which] ?? []).length > 0
                        spacing: 8
                        KeyCaps { page: root; names: kcm.keys[keys.which] ?? [] }
                        Hint { color: root.look.hint; width: implicitWidth; anchors.verticalCenter: parent.verticalCenter; text: keys.says; wrapMode: Text.NoWrap }
                    }
                    Keys { which: "zoomIn"; says: root.t("larger", "più grande") }
                    Keys { which: "zoomOut"; says: root.t("smaller", "più piccolo") }
                }
                Sizes { visible: zoom.on }
            }
            ThingRow {
                page: root
                what: "lens"
                glyph: "lens"
                tint: "#17877f"
                text: root.nameOf(what)
                hint: root.t("Enlarges only around the pointer, in place of the whole screen", "Ingrandisce solo attorno al puntatore, al posto di tutto lo schermo")
                Sizes {}
            }
            ThingRow {
                page: root
                what: "invert"
                glyph: "invert"
                tint: "#5a6b8c"
                text: root.nameOf(what)
                hint: root.t("Light becomes dark, dark becomes light. It lasts until you log out", "Il chiaro diventa scuro, lo scuro chiaro. Dura finché non esci dalla sessione")
            }
            ThingRow {
                page: root
                what: "colours"
                glyph: "colours"
                tint: "#8a4fc0"
                open: true
                text: root.t("Colours easier to tell apart", "Colori più facili da distinguere")
                hint: root.t("If you mix some of them up", "Se ne confondi alcuni")
                ColourKinds { page: root }
            }
            GoRow {
                page: root
                glyph: "light"
                text: root.t("Light, dark and contrast", "Chiaro, scuro e contrasto")
                hint: root.t("The colours of windows and texts", "I colori di finestre e testi")
                onClicked: kcm.openPage("kcm_nglook")
            }
        }

        Card {
            title: root.t("Reading the screen aloud", "Farsi leggere lo schermo")
            ThingRow {
                id: reader
                page: root
                what: "reader"
                glyph: "voice"
                tint: "#4a55c9"
                open: barred.length === 0
                text: root.nameOf(what)
                hint: root.t("A voice reads where you are: names, buttons, texts", "Una voce legge il punto in cui sei: nomi, pulsanti, testi")
                Notice {
                    visible: !kcm.voice
                    text: root.t("No voice was found on this computer: it would stay silent. Install “espeak-ng”.", "Su questo computer non c'è nessuna voce: resterebbe muta. Installa «espeak-ng».")
                }
                Flow {
                    visible: (kcm.keys.reader ?? []).length > 0
                    Layout.fillWidth: true
                    spacing: 8
                    KeyCaps { page: root; names: kcm.keys.reader ?? [] }
                    Hint { color: root.look.hint; width: implicitWidth; height: 34; verticalAlignment: Text.AlignVCenter; text: root.t("turns it on and off from anywhere", "la accende e la spegne da ovunque"); wrapMode: Text.NoWrap }
                }
            }
        }

        Card {
            title: root.t("Hearing", "Sentire")
            ThingRow {
                id: flash
                page: root
                what: "flash"
                glyph: "flash"
                tint: "#b8860b"
                text: root.t("A flash instead of the sound", "Un lampo al posto del suono")
                hint: root.t("The window that wants to warn you is coloured for a moment, usually red", "La finestra che vuole avvisarti si colora per un attimo, di solito di rosso")
                QQC2.Button {
                    Layout.minimumHeight: 36
                    enabled: kcm.state === "here"
                    text: root.t("Try it", "Prova")
                    Accessible.description: root.t("This window is coloured once", "Questa finestra si colora una volta")
                    onClicked: kcm.ring()
                }
            }
        }

        Card {
            title: root.t("Typing", "Scrivere")
            ThingRow {
                page: root
                what: "sticky"
                glyph: "sticky"
                tint: "#2f8f4e"
                text: root.nameOf(what)
                hint: root.t("For Ctrl + C press Ctrl, let go, then C.", "Per Ctrl + C premi Ctrl, lascialo, poi C.")
                    + (kcm.values.holds ?? true ? " " + root.t("Pressed twice it stays held, a third time lets it go.", "Premuto due volte resta giù, la terza volta lo lascia.") : "")
            }
            ThingRow {
                id: slow
                page: root
                what: "slow"
                glyph: "slow"
                tint: "#17877f"
                text: root.t("A key counts only if held down", "Un tasto vale solo se tenuto premuto")
                hint: root.t("Keys brushed by mistake write nothing", "I tasti sfiorati per sbaglio non scrivono niente")
                explained: silent
                readonly property bool silent: on && barred === "repeat"
                Notice {
                    visible: slow.silent
                    stacked: root.narrow
                    text: root.t("The keys do not write now: key repeat is turned off.", "Adesso i tasti non scrivono: la ripetizione dei tasti è spenta.")
                    QQC2.Button { Layout.minimumHeight: 36; text: root.t("Open “Keyboard”", "Apri «Tastiera»"); onClicked: kcm.openPage("kcm_ngkeyboard") }
                    QQC2.Button {
                        Layout.minimumHeight: 36
                        text: root.t("Turn off", "Spegni")
                        Accessible.description: slow.text
                        onClicked: {
                            const keyboard = visualFocus;
                            root.used = true;
                            kcm.turn("slow", false);
                            if (keyboard) {
                                slow.takeFocus();
                            }
                        }
                    }
                }
                Chips {
                    visible: !slow.silent
                    page: root
                    name: root.t("For how long", "Per quanto")
                    options: root.delays(root.usualSlow, root.ownSlow)
                    value: kcm.values.slowDelay ?? 500
                    locked: kcm.cannot.slowDelay !== undefined
                    onPicked: value => kcm.setDelay("slow", value)
                }
            }
            QQC2.Button {
                visible: slow.barred === "repeat" && !slow.on
                Layout.leftMargin: root.tight ? 0 : 50
                Layout.minimumHeight: 36
                text: root.t("Open “Keyboard”", "Apri «Tastiera»")
                onClicked: kcm.openPage("kcm_ngkeyboard")
            }
            ThingRow {
                page: root
                what: "bounce"
                glyph: "bounce"
                tint: "#b0641e"
                text: root.t("Ignore the same key pressed twice in a row", "Ignora lo stesso tasto premuto due volte di fila")
                hint: root.t("For hands that shake", "Per le mani che tremano")
                Chips {
                    page: root
                    name: root.t("Within how long", "Entro quanto")
                    options: root.delays(root.usualBounce, root.ownBounce)
                    value: kcm.values.bounceDelay ?? 500
                    locked: kcm.cannot.bounceDelay !== undefined
                    onPicked: value => kcm.setDelay("bounce", value)
                }
            }
            // (the words above it: inside, an empty field shows them too faint)
            ColumnLayout {
                visible: ["sticky", "slow", "bounce"].some(what => kcm.values[what] ?? false)
                Layout.fillWidth: true
                Layout.leftMargin: root.tight ? 0 : 50
                spacing: 8
                QQC2.Label { id: tryWords; Layout.fillWidth: true; wrapMode: Text.Wrap; text: root.t("Try writing here", "Prova a scrivere qui") }
                QQC2.TextField { Layout.fillWidth: true; Layout.minimumHeight: 40; Accessible.name: tryWords.text }
            }
        }

        Card {
            title: root.t("Pointing", "Puntare")
            ThingRow {
                page: root
                what: "mouse"
                glyph: "pad"
                tint: "#4a55c9"
                text: root.t("Move the pointer with the number pad", "Muovi il puntatore con il tastierino numerico")
                hint: (kcm.parts.touchpad ? root.t("Without a mouse and without a touchpad.", "Senza mouse e senza touchpad.") : root.t("Without a mouse.", "Senza mouse."))
                    + root.t(" While it is on, the number pad does not write numbers", " Finché è acceso, il tastierino non scrive i numeri")
                NumberPad { page: root }
            }
            GoRow {
                page: root
                glyph: "pointer"
                text: root.t("Larger pointer", "Puntatore più grande")
                hint: root.t("Now %1 points", "Ora %1 punti").arg(kcm.values.pointerSize ?? 24)
                onClicked: kcm.openPage("kcm_cursortheme")
            }
            ThingRow {
                page: root
                what: "shake"
                glyph: "shake"
                tint: "#b0641e"
                text: root.t("Find the pointer by shaking it", "Trova il puntatore scuotendolo")
                hint: root.t("It grows for a moment when you move it quickly back and forth", "Cresce per un momento quando lo muovi in fretta avanti e indietro")
            }
            GoRow {
                page: root
                glyph: "pointer"
                text: kcm.parts.touchpad ? root.t("Mouse & touchpad", "Mouse e touchpad") : root.t("Mouse", "Mouse")
                hint: root.t("Speed, scrolling, for the left hand", "Velocità, scorrimento, per la mano sinistra")
                onClicked: kcm.openPage("kcm_ngpointer")
            }
        }

        Card {
            id: less
            title: root.t("Less movement", "Meno movimento")
            function takeFocus() {
                nextItemInFocusChain(true)?.forceActiveFocus(Qt.TabFocusReason);
            }
            Component.onCompleted: root.rows.still = less
            RowLayout {
                Layout.fillWidth: true
                spacing: 12
                Tile { icon: Qt.resolvedUrl("glyphs/still.svg"); tint: "#2f8f4e"; lit: (kcm.values.animations ?? 100) < 100 }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 1
                    QQC2.Label { Layout.fillWidth: true; text: root.t("Windows and menus that open and close", "Finestre e menu che si aprono e si chiudono"); wrapMode: Text.Wrap }
                    Hint { color: root.look.hint; text: root.t("If things that move bother you", "Se ciò che si muove ti dà fastidio") }
                }
            }
            Chips {
                Layout.leftMargin: root.tight ? 0 : 50
                page: root
                titled: false
                name: root.t("Animations", "Animazioni")
                options: {
                    const all = [{ value: 100, text: root.t("Usual", "Normali") }, { value: 50, text: root.t("Short", "Brevi") }, { value: 0, text: root.t("None", "Nessuna") }];
                    // (another length, from KDE's page)
                    return root.ownMotion > 0 ? [...all, { value: root.ownMotion, text: root.t("Your own", "La tua") }] : all;
                }
                value: kcm.values.animations ?? 100
                locked: kcm.cannot.animations !== undefined
                onPicked: value => {
                    root.used = true;
                    kcm.setAnimations(value);
                }
            }
            Notice {
                visible: kcm.trouble.what === "still"
                text: root.wentWrong(kcm.trouble.why ?? "")
            }
        }

        Card {
            GoRow {
                page: root
                glyph: "more"
                text: root.t("Advanced accessibility", "Accessibilità avanzata")
                hint: root.t("How far the zoom goes, the warning sound, a click by keeping still", "Quanto ingrandire, il suono di avviso, il clic stando fermi")
                onClicked: kcm.openPage("kcm_access")
            }
        }
    }
}
