/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Settings NG, Keyboard: the languages it writes in and the way from one to the other, a place to try them with their
// keys drawn, the accents, what a key does while it is held down. What is chosen acts at once, and what may keep one from
// writing can be undone in the same place. The model, more labels and the long list of options stay on KDE's page.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

NgPage {
    id: root

    readonly property bool several: kcm.layouts.length > 1
    readonly property bool layoutsLocked: kcm.locked.includes("layouts")
    readonly property bool optionsLocked: kcm.locked.includes("options")
    readonly property string fixed: t("Set by who manages this computer", "Fissato da chi gestisce questo computer")
    readonly property string advancedName: t("Advanced keyboard", "Tastiera avanzata")
    readonly property string capsName: t("Caps Lock", "Bloc Maiusc")
    readonly property string shiftName: t("Shift", "Maiusc")
    // (while the desktop does not say which, the last one it said, or the one it will start from)
    property string lastId
    readonly property var inUse: kcm.layouts[kcm.current] ?? (kcm.instead.length > 0 ? null : kcm.layouts.find(layout => layout.id === lastId && !layout.broken)
                                                                                              ?? kcm.layouts.find(layout => !layout.broken && !layout.spare) ?? null)

    // a choice made elsewhere, that is not in the short lists: it stays there while the page is open, to go back to it
    property var odd: ({})
    function meet(list, value, name) {
        if (value.length > 0 && odd[list]?.value !== value) {
            odd = Object.assign({}, odd, { [list]: { value: value, text: name } });
        }
    }
    function withOdd(list, options) {
        const one = odd[list];
        return one && !options.some(option => option.value === one.value) ? [...options, one] : options;
    }
    readonly property var switchUsual: [{ value: "", text: t("Nothing else", "Niente altro") }, { value: "grp:win_space_toggle", text: "Meta + " + t("Space", "Spazio") },
                                        { value: "grp:alt_shift_toggle", text: "Alt + " + shiftName }, { value: "grp:ctrl_shift_toggle", text: "Ctrl + " + shiftName },
                                        { value: "grp:caps_toggle", text: capsName }]
    readonly property var composeUsual: [{ value: "", text: t("Off", "Nessuno") }, { value: "compose:ralt", text: t("Right Alt", "Alt destro") }, { value: "compose:rctrl", text: t("Right Ctrl", "Ctrl destro") },
                                         { value: "compose:menu", text: "Menu" }, { value: "compose:caps", text: capsName }]
    readonly property var capsUsual: [{ value: "", text: t("Capitals, as usual", "Le maiuscole") }, { value: "escape", text: "Esc" }, { value: "ctrl", text: "Ctrl" }, { value: "none", text: t("Nothing", "Niente") }]
    // (Caps Lock does one thing at a time: where it cannot be chosen it says why)
    readonly property string capsTask: {
        switch (kcm.capsLockTakenBy) {
        case "compose": return t("%1 is already the key for the special characters", "%1 è già il tasto per i caratteri speciali").arg(capsName);
        case "grp": return t("%1 already changes the language", "%1 cambia già la lingua").arg(capsName);
        case "other": return t("%1 already has another task", "%1 ha già un altro compito").arg(capsName);
        }
        switch (kcm.capsLock) {
        case "": return "";
        case "escape": return t("%1 is already used as Esc", "%1 è già usato come Esc").arg(capsName);
        case "ctrl": return t("%1 is already used as Ctrl", "%1 è già usato come Ctrl").arg(capsName);
        case "none": return t("%1 is off", "%1 è spento").arg(capsName);
        }
        return t("%1 already has another task", "%1 ha già un altro compito").arg(capsName);
    }
    function withoutCaps(options, value, now) {
        return options.map(option => option.value === value && now !== value && capsTask.length > 0 ? Object.assign({ off: true }, option) : option);
    }
    readonly property var switchOptions: withOdd("switch", withoutCaps(switchUsual, "grp:caps_toggle", kcm.switchKeys))
    readonly property var composeOptions: withOdd("compose", withoutCaps(composeUsual, "compose:caps", kcm.composeKey))
    readonly property var capsOptions: withOdd("caps", capsUsual)
    readonly property var modeOptions: [{ value: "Global", text: t("Everywhere", "Ovunque") }, { value: "Window", text: t("In that window", "In quella finestra") },
                                        ...(kcm.switchMode === "WinClass" || odd.mode?.value === "WinClass" ? [{ value: "WinClass", text: t("In that program", "In quel programma") }] : []),
                                        ...(kcm.switchMode === "Desktop" || odd.mode?.value === "Desktop" ? [{ value: "Desktop", text: t("In that virtual desktop", "In quel desktop virtuale") }] : [])]
    Connections {
        target: kcm
        function onChanged() {
            root.remember();
        }
    }
    function remember() {
        if (!switchUsual.some(option => option.value === kcm.switchKeys)) {
            meet("switch", kcm.switchKeys, kcm.switchKeysName);
        }
        if (!composeUsual.some(option => option.value === kcm.composeKey)) {
            meet("compose", kcm.composeKey, kcm.composeKeyName);
        }
        if (!capsUsual.some(option => option.value === kcm.capsLock)) {
            meet("caps", kcm.capsLock, kcm.capsLockName);
        }
        if (kcm.switchMode === "WinClass" || kcm.switchMode === "Desktop") {
            meet("mode", kcm.switchMode, "");
        }
        if (kcm.held === "accent") {
            meet("held", kcm.held, t("Offers its accents", "Propone gli accenti"));
        }
        if (inUse && kcm.current >= 0) {
            lastId = inUse.id;
        }
    }
    Component.onCompleted: {
        remember();
        // (a sign that cannot be written is not to be looked for in a card that is closed)
        special.open = noAltGr;
    }
    readonly property bool noAltGr: kcm.composeKey === "compose:ralt" && kcm.altGrSigns.length > 0

    // what has just come up is brought into view, if it is out of it
    function reveal(item) {
        showing.item = item;
        showing.restart();
    }
    Timer {
        id: showing
        property Item item
        // (it takes a moment to be laid out)
        interval: 60
        onTriggered: {
            const view = root.flickable;
            if (!item?.visible) {
                return;
            }
            const margin = Kirigami.Units.gridUnit;
            const top = item.mapToItem(view.contentItem, 0, 0).y - margin;
            const bottom = top + item.height + margin * 2;
            if (top < view.contentY) {
                view.contentY = Math.max(0, top);
            } else if (bottom > view.contentY + view.height) {
                view.contentY = Math.max(0, bottom - view.height);
            }
        }
    }

    // (what was changed elsewhere meanwhile)
    onVisibleChanged: if (visible) kcm.refresh()

    // what a value is called in its list
    function word(options, value) {
        return options.find(option => option.value === value)?.text ?? value;
    }

    // the chips of "Screen lock" go by numbers: here by place
    component Pick: Chips {
        property var from: []
        property string now
        signal chosen(string value)
        page: root
        options: from.map((option, i) => ({ value: i, text: option.text, off: option.off ?? false }))
        value: from.findIndex(option => option.value === now)
        onPicked: value => chosen(from[value].value)
    }
    // a place to write, that says which key is down
    component Field: QQC2.TextField {
        id: field
        property var down: []
        placeholderTextColor: root.look.hint
        Layout.fillWidth: true
        Keys.onPressed: event => {
            if (!event.isAutoRepeat && !down.includes(event.nativeScanCode)) {
                down = [...down, event.nativeScanCode];
            }
            event.accepted = false;
        }
        Keys.onReleased: event => {
            if (!event.isAutoRepeat) {
                down = down.filter(code => code !== event.nativeScanCode);
            }
            event.accepted = false;
        }
        onActiveFocusChanged: if (!activeFocus) down = []
    }

    ColumnLayout {
        spacing: Kirigami.Units.largeSpacing

        Notice {
            visible: kcm.state === "away"
            icon: "view-refresh-symbolic"
            text: root.t("The desktop is starting again: a moment.", "Il desktop si sta riavviando: un momento.")
        }
        Notice {
            visible: kcm.state === "none"
            text: root.t("Plasma's desktop is not answering in this session: what you choose here is kept for when it is there.", "In questa sessione il desktop di Plasma non risponde: ciò che scegli qui resta per quando c'è.")
        }

        // the languages
        Card {
            id: languages
            title: root.t("Languages of the keyboard", "Lingue della tastiera")
            spacing: 10

            Trouble { page: root; place: "layouts" }
            Notice {
                visible: kcm.layouts.some(layout => layout.broken)
                tint: root.look.bad
                text: {
                    const gone = kcm.layouts.filter(layout => layout.broken).map(layout => layout.name).join(", ");
                    const now = kcm.instead.length > 0 ? root.t(" Because of it neither your languages nor the special keys hold: for now the keyboard writes in “%1”.", " Per questo ora non valgono né le tue lingue né i tasti speciali: per adesso la tastiera scrive in «%1».").arg(kcm.instead) : "";
                    return root.t("“%1” does not exist any more.", "«%1» non esiste più.").arg(gone) + now;
                }
                QQC2.Button {
                    visible: !root.layoutsLocked
                    text: kcm.layouts.every(layout => layout.broken) ? root.t("Use the computer's own", "Usa quella del computer") : root.t("Remove it", "Toglila")
                    onClicked: kcm.mend()
                }
            }
            Notice {
                visible: kcm.noLatin && kcm.state !== "asking"
                tint: root.look.bad
                text: (kcm.layouts.length > 1 ? root.t("None of these languages writes the letters from a to z:", "Nessuna di queste lingue scrive le lettere dalla a alla z:")
                                              : root.t("This language does not write the letters from a to z:", "Questa lingua non scrive le lettere dalla a alla z:"))
                    + " " + root.t("a password that has them cannot be typed when the screen is locked.", "a schermo bloccato non puoi scrivere una password che le contiene.")
                    + (kcm.layouts.length >= kcm.most && !root.layoutsLocked ? " " + root.t("To add one that does, first remove one.", "Per aggiungerne una che le scrive, prima togline una.") : "")
                QQC2.Button {
                    visible: !root.layoutsLocked && kcm.layouts.length < kcm.most
                    text: root.t("Add %1", "Aggiungi %1").arg(kcm.latinName)
                    Keys.onReturnPressed: click()
                    Keys.onEnterPressed: click()
                    onClicked: kcm.addLatin()
                }
            }

            Column {
                id: rows
                Layout.fillWidth: true
                spacing: 6
                // the one in the hand, and the place it would take
                property int from: -1
                property real travel: 0
                readonly property int to: {
                    const held = from < 0 ? null : list.itemAt(from);
                    if (!held) {
                        return -1;
                    }
                    const middle = held.y + held.height / 2 + travel;
                    let place = from;
                    for (let i = 0; i < list.count; ++i) {
                        const other = list.itemAt(i);
                        if (i < from && middle < other.y + other.height) {
                            return i;
                        }
                        if (i > from && middle > other.y) {
                            place = i;
                        }
                    }
                    return place;
                }
                function step(from, by) {
                    // (one that cannot be used does not take the keyboard)
                    let next = from + by;
                    while (kcm.layouts[next] && (kcm.layouts[next].broken || kcm.layouts[next].spare)) {
                        next += by;
                    }
                    list.itemAt(next)?.takeFocus();
                }
                // the row below comes under the pointer: the second click of two is not for it
                property point last
                Timer { id: soon; interval: Application.styleHints.mouseDoubleClickInterval }
                function remove(index, byKeys, at) {
                    if (!byKeys && soon.running && Math.abs(at.x - last.x) + Math.abs(at.y - last.y) < 12) {
                        return;
                    }
                    if (kcm.isOnlyLatin(index)) {
                        ask.about(index, -1, byKeys);
                        return;
                    }
                    take(index, byKeys);
                    if (!byKeys) {
                        last = at;
                        soon.restart();
                    }
                }
                function take(index, byKeys) {
                    const next = Math.min(index, kcm.layouts.length - 2);
                    if (kcm.remove(index) && byKeys) {
                        Qt.callLater(() => list.itemAt(next)?.takeFocus());
                    }
                }
                function move(from, to, byKeys) {
                    if (kcm.isLatinLostMoving(from, to)) {
                        ask.about(from, to, byKeys);
                        return;
                    }
                    place(from, to, byKeys);
                }
                function place(from, to, byKeys) {
                    if (kcm.move(from, to) && byKeys) {
                        list.itemAt(to)?.takeHandle();
                    }
                }
                Repeater {
                    id: list
                    // (by their number, not by the list: a new list would take the keyboard away from the row it is on)
                    model: kcm.layouts.length
                    delegate: LayoutRow {
                        id: one
                        width: rows.width
                        page: root
                        its: kcm.layouts[index] ?? {}
                        count: kcm.layouts.length
                        locked: root.layoutsLocked
                        z: dragging ? 1 : 0
                        onDraggingChanged: if (dragging) { rows.travel = 0; rows.from = index; }
                        onTravelChanged: if (dragging) rows.travel = travel
                        onDropped: {
                            const from = rows.from, to = rows.to;
                            rows.from = -1;
                            if (from >= 0 && to >= 0 && from !== to) {
                                rows.move(from, to, false);
                            }
                        }
                        onMoved: by => rows.move(index, index + by, true)
                        onStepped: by => rows.step(index, by)
                        onRemoved: (byKeys, at) => rows.remove(index, byKeys, at)
                        // (the others make room for it)
                        readonly property real shift: rows.from < 0 || rows.from === index ? 0
                                                    : rows.from < index && index <= rows.to ? -(list.itemAt(rows.from)?.height ?? 0) - rows.spacing
                                                    : rows.to <= index && index < rows.from ? (list.itemAt(rows.from)?.height ?? 0) + rows.spacing : 0
                        transform: Translate {
                            y: one.dragging ? rows.travel : one.shift
                            Behavior on y {
                                enabled: rows.from >= 0 && !one.dragging
                                NumberAnimation { duration: Kirigami.Units.shortDuration }
                            }
                        }
                    }
                }
            }

            // the last way to type a password: not in one click
            Notice {
                id: ask
                property string id
                property bool byKeys
                // the place it would go to; -1: it would be taken away
                property int to: -1
                function about(index, to, byKeys) {
                    ask.byKeys = byKeys;
                    ask.to = to;
                    ask.id = kcm.layouts[index].id;
                }
                readonly property int index: kcm.layouts.findIndex(layout => layout.id === id)
                // (the languages may change meanwhile)
                Connections {
                    target: kcm
                    function onChanged() {
                        if (ask.id.length > 0 && !(ask.to < 0 ? kcm.isOnlyLatin(ask.index) : kcm.isLatinLostMoving(ask.index, ask.to))) {
                            ask.id = "";
                        }
                    }
                }
                visible: id.length > 0
                onVisibleChanged: {
                    if (visible) {
                        root.reveal(ask);
                        if (byKeys) {
                            keepIt.forceActiveFocus(Qt.TabFocusReason);
                        }
                    }
                }
                tint: root.look.bad
                text: to >= 0 ? root.t("In this order none of the first %1 languages writes the letters from a to z: when the screen is locked, you cannot type a password that has them.", "In quest'ordine nessuna delle prime %1 lingue scrive le lettere dalla a alla z: a schermo bloccato non puoi scrivere una password che le contiene.").arg(kcm.most)
                    : root.t("Only “%1” writes the letters from a to z: without it, when the screen is locked, you cannot type a password that has them.", "Solo «%1» scrive le lettere dalla a alla z: senza, a schermo bloccato non puoi scrivere una password che le contiene.").arg(kcm.layouts[index]?.name ?? "")
                QQC2.Button {
                    id: keepIt
                    text: ask.to < 0 ? root.t("Keep it", "Tienila") : root.t("Leave it where it is", "Lasciala dov'è")
                    Keys.onReturnPressed: click()
                    Keys.onEnterPressed: click()
                    onClicked: {
                        const back = list.itemAt(visualFocus ? ask.index : -1), moving = ask.to >= 0;
                        ask.id = "";
                        if (moving) {
                            back?.takeHandle();
                        } else {
                            back?.takeFocus();
                        }
                    }
                }
                QQC2.Button {
                    text: ask.to < 0 ? root.t("Remove it anyway", "Toglila lo stesso") : root.t("Move it anyway", "Spostala lo stesso")
                    Keys.onReturnPressed: click()
                    Keys.onEnterPressed: click()
                    onClicked: {
                        const index = ask.index, to = ask.to, byKeys = visualFocus;
                        ask.id = "";
                        if (to < 0) {
                            rows.take(index, byKeys);
                        } else {
                            rows.place(index, to, byKeys);
                        }
                    }
                }
            }

            UndoStrip { page: root; place: "layouts"; onUndone: byKeys => { if (byKeys) list.itemAt(Math.max(0, kcm.current))?.takeFocus(); } }

            Hint {
                visible: kcm.fromSystem && kcm.state !== "asking"
                text: root.t("It is the one chosen when the system was installed.", "È quella scelta quando è stato installato il sistema.")
            }
            Hint {
                visible: root.several && !kcm.layouts.some(layout => layout.broken)
                text: root.t("%1You start from the first at every login; where the screen is locked you find the same ones.", "%1A ogni accesso si parte dalla prima; anche a schermo bloccato trovi queste.").arg(kcm.state === "here" ? root.t("Click one to use it. ", "Fai clic su una per usarla. ") : "")
            }
            Hint {
                visible: kcm.loginName.length > 0 && kcm.loginName !== kcm.instead
                font: Kirigami.Theme.defaultFont
                color: root.look.text
                text: root.t("At the login screen, before you are in, the keyboard is “%1” instead: write your password there with that one.", "Nella schermata di accesso, prima di entrare, la tastiera è invece «%1»: lì la password si scrive con quella.").arg(kcm.loginName)
            }
            Hint { visible: root.layoutsLocked; text: root.fixed }

            QQC2.Button {
                id: more
                visible: !adding.visible && !root.layoutsLocked
                enabled: kcm.state !== "asking"
                icon.name: "list-add-symbolic"
                text: root.t("Add a language", "Aggiungi una lingua")
                Keys.onReturnPressed: click()
                Keys.onEnterPressed: click()
                onClicked: {
                    adding.visible = true;
                    adding.start();
                }
            }
            Divider { visible: adding.visible }
            AddPanel {
                id: adding
                visible: false
                page: root
                onAdded: {
                    visible = false;
                    list.itemAt(kcm.layouts.length - 1)?.takeFocus();
                }
                onClosed: {
                    visible = false;
                    more.forceActiveFocus(Qt.TabFocusReason);
                }
            }
        }

        // try it
        Card {
            title: root.t("Try it here", "Prova qui")
            subtitle: root.inUse?.name ?? ""
            Field {
                id: tryField
                placeholderText: root.t("Write something: accents, signs, your password's letters…", "Scrivi qualcosa: accenti, simboli, i caratteri della tua password…")
                Accessible.name: root.t("A place to try the keyboard", "Uno spazio per provare la tastiera")
            }
            KeyPicture {
                Layout.fillWidth: true
                page: root
                code: root.inUse?.code ?? ""
                variant: root.inUse?.variant ?? ""
                name: root.inUse?.name ?? ""
                pressed: tryField.down
            }
        }

        // from one to the other
        Card {
            // (with one language too, as long as a key is taken for it: here one gives it back)
            visible: root.several || kcm.switchKeys.length > 0 || kcm.undoable.place === "switch" || kcm.error.place === "switch"
            title: root.t("To change language", "Per cambiare lingua")
            Trouble { page: root; place: "switch" }
            RowLayout {
                visible: root.several && kcm.nextKeys.length > 0
                Layout.fillWidth: true
                spacing: 12
                KeyCaps { page: root; names: kcm.nextKeys }
                Hint { font: Kirigami.Theme.defaultFont; text: root.t("goes to the next one", "passa alla prossima") }
                Kirigami.LinkButton {
                    activeFocusOnTab: true
                    text: root.t("Change", "Cambia")
                    Accessible.name: root.t("Change the shortcut for the next language", "Cambia la scorciatoia per la prossima lingua")
                    onClicked: kcm.openPage("kcm_keys")
                }
            }
            Hint {
                visible: !root.several && kcm.switchKeys.length > 0
                font: Kirigami.Theme.defaultFont
                text: root.t("There is one language only, but a key is still kept to change it.", "La lingua è una sola, ma un tasto è ancora riservato per cambiarla.")
            }
            Pick {
                name: root.several && kcm.nextKeys.length > 0 ? root.t("It can also be done with", "Si può fare anche con") : root.t("Go to the next one with", "Passa alla prossima con")
                from: root.switchOptions
                now: kcm.switchKeys
                locked: root.optionsLocked
                note: kcm.switchKeys === "grp:caps_toggle" ? root.t("For the capitals, press %1 together with it.", "Per bloccare le maiuscole premilo insieme a %1.").arg(root.shiftName) : root.capsTask
                onChosen: value => kcm.setSwitchKeys(value)
            }
            Hint {
                visible: root.several && kcm.panelButton
                text: root.t("Or with a click on the button in the panel with the letters of the language, such as %1.", "O con un clic sul pulsante del pannello con la sigla della lingua, per esempio %1.").arg((root.inUse ?? kcm.layouts[0])?.label ?? "")
            }
            UndoStrip { page: root; place: "switch" }
        }

        // held down
        Card {
            id: heldCard
            title: root.t("When you hold a key down", "Quando tieni premuto un tasto")
            readonly property var delays: [150, 200, 250, 300, 400, 500, 600, 750, 1000, 1500, 2000]
            readonly property var rates: [3, 5, 8, 12, 18, 25, 33, 40, 50, 70]
            readonly property var delayNames: [root.t("Very short", "Brevissima"), root.t("Short", "Breve"), root.t("Normal", "Normale"), root.t("Long", "Lunga"), root.t("Very long", "Lunghissima")]
            readonly property var rateNames: [root.t("Very slow", "Lentissima"), root.t("Slow", "Lenta"), root.t("Normal", "Normale"), root.t("Fast", "Veloce"), root.t("Very fast", "Velocissima")]
            function delayWord(value) {
                return delayNames[value <= 200 ? 0 : value <= 450 ? 1 : value <= 700 ? 2 : value <= 1000 ? 3 : 4];
            }
            function rateWord(value) {
                return rateNames[value < 6 ? 0 : value < 15 ? 1 : value <= 30 ? 2 : value <= 45 ? 3 : 4];
            }
            FontMetrics { id: letters; font: Kirigami.Theme.defaultFont }
            function widest(texts) {
                return letters.font, Math.ceil(Math.max(...texts.map(text => letters.advanceWidth(text)))) + 2;
            }
            readonly property real nameWidth: widest([wait.text, speed.text]) + 14
            readonly property real wordWidth: widest([...delayNames, ...rateNames])

            readonly property bool repeating: kcm.held === "repeat"
            Trouble { page: root; place: "held" }
            // (three ways, if the third one has been chosen elsewhere: to go back to it)
            Pick {
                visible: !!root.odd.held
                name: root.t("The key", "Il tasto")
                titled: false
                from: root.withOdd("held", [{ value: "repeat", text: root.t("Repeats", "Si ripete") }, { value: "nothing", text: root.t("Writes once", "Scrive una volta") }])
                now: kcm.held
                locked: kcm.locked.includes("KeyRepeat")
                note: kcm.held === "accent" ? root.t("It offers the letter with its accents, as on a phone", "Propone la lettera con i suoi accenti, come sul telefono") : ""
                onChosen: value => kcm.setHeld(value)
            }
            SwitchRow {
                id: repeats
                visible: !root.odd.held
                text: root.t("Repeat it until you let go", "Ripetilo finché non lo lasci")
                ring: true
                on: kcm.held === "repeat"
                switchEnabled: !kcm.locked.includes("KeyRepeat")
                onToggled: on => kcm.setHeld(on ? "repeat" : "nothing")
                Connections {
                    target: kcm
                    function onSettle() {
                        repeats.settle();
                    }
                }
            }
            StepRow {
                id: wait
                visible: heldCard.repeating
                page: root
                text: root.t("Wait before", "Attesa prima")
                steps: heldCard.delays
                now: kcm.delay
                usual: 600
                locked: kcm.locked.includes("RepeatDelay")
                words: heldCard.delayWord
                nameWidth: heldCard.nameWidth
                wordWidth: heldCard.wordWidth
                onPicked: value => kcm.setDelay(value)
            }
            StepRow {
                id: speed
                visible: heldCard.repeating
                page: root
                text: root.t("Speed", "Velocità")
                steps: heldCard.rates
                now: kcm.rate
                usual: 25
                locked: kcm.locked.includes("RepeatRate")
                words: heldCard.rateWord
                nameWidth: heldCard.nameWidth
                wordWidth: heldCard.wordWidth
                onPicked: value => kcm.setRate(value)
            }
            Hint {
                readonly property var past: [...(kcm.delay < heldCard.delays[0] || kcm.delay > heldCard.delays[heldCard.delays.length - 1] ? [root.t("a wait of %1 seconds", "un'attesa di %1 secondi").arg((kcm.delay / 1000).toLocaleString(Qt.locale(), "f", 1))] : []),
                                             ...(kcm.rate < heldCard.rates[0] || kcm.rate > heldCard.rates[heldCard.rates.length - 1] ? [root.t("%1 letters a second", "%1 lettere al secondo").arg(kcm.rate.toLocaleString(Qt.locale(), "f", kcm.rate % 1 ? 1 : 0))] : [])]
                visible: heldCard.repeating && past.length > 0
                text: root.t("Chosen elsewhere: %1, more than these sliders go. It stays until you move them.", "Scelto altrove: %1, oltre dove arrivano questi cursori. Resta finché non li muovi.").arg(past.join(root.t(" and ", " e ")))
            }
            Hint { visible: ["KeyRepeat", "RepeatDelay", "RepeatRate"].some(key => kcm.locked.includes(key)); text: root.fixed }
            Field {
                visible: heldCard.repeating
                placeholderText: root.t("Hold a key down here to feel it", "Tieni premuto un tasto qui per sentire com'è")
                Accessible.name: root.t("A place to try a key held down", "Uno spazio per provare un tasto tenuto premuto")
            }
        }

        // what few look for, folded: the accents, Caps Lock, the digits, where the language holds
        Card {
            id: special
            property bool open
            readonly property string set: [kcm.composeKey.length > 0 ? root.t("Special characters: %1", "Caratteri speciali: %1").arg(root.word(root.composeOptions, kcm.composeKey)) : "",
                                           kcm.capsLock.length > 0 ? root.capsName + ": " + root.word(root.capsOptions, kcm.capsLock) : ""].filter(part => part).join(" · ")
            QQC2.AbstractButton {
                id: fold
                Layout.fillWidth: true
                Layout.margins: -8
                padding: 8
                hoverEnabled: true
                text: root.t("Special keys and more", "Tasti speciali e altro")
                Accessible.role: Accessible.Button
                Accessible.name: text
                Accessible.description: about.text + ", " + (special.open ? root.t("open", "aperto") : root.t("closed", "chiuso"))
                Keys.onReturnPressed: click()
                Keys.onEnterPressed: click()
                onClicked: special.open = !special.open
                background: Rectangle {
                    radius: 10
                    color: fold.hovered || fold.down ? Qt.alpha(root.look.dark ? "white" : root.look.accent, 0.08) : "transparent"
                    border.width: fold.visualFocus ? 2 : 0
                    border.color: Qt.alpha(root.look.text, 0.7)
                }
                contentItem: RowLayout {
                    spacing: 12
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 1
                        QQC2.Label { text: fold.text; font.weight: Font.DemiBold }
                        Hint {
                            id: about
                            text: special.set.length > 0 && !special.open ? special.set
                                : root.several ? root.t("Signs made out of two keys, Caps Lock, the number pad, where a language holds", "Segni fatti con due tasti, Bloc Maiusc, tastierino, dove vale una lingua")
                                : root.t("Signs made out of two keys, Caps Lock, the number pad", "Segni fatti con due tasti, Bloc Maiusc, tastierino")
                        }
                    }
                    Kirigami.Icon { implicitWidth: 16; implicitHeight: 16; source: special.open ? "arrow-up-symbolic" : "arrow-down-symbolic"; isMask: true; color: root.look.hint }
                }
            }
            ColumnLayout {
                visible: special.open
                Layout.fillWidth: true
                spacing: 12

                // the accents
                Trouble { page: root; place: "compose" }
                Pick {
                    name: root.t("Key for accents and signs made out of two others", "Tasto per accenti e segni composti da altri due")
                    from: root.composeOptions
                    now: kcm.composeKey
                    locked: root.optionsLocked
                    // (on many keyboards the right Alt is the only way to @ and to the brackets)
                    note: kcm.composeKey.length === 0 && kcm.altGrSigns.length > 0 && !root.optionsLocked
                        ? root.t("Better not the right Alt: in %2 it writes %1, and it would no longer.", "Meglio non Alt destro: in %2 scrive %1, e non lo farebbe più.").arg(root.signs).arg(kcm.altGrName)
                        : kcm.composeKey !== "compose:caps" ? root.capsTask : ""
                    onChosen: value => kcm.setComposeKey(value)
                }
                Notice {
                    id: lostSigns
                    visible: root.noAltGr
                    onVisibleChanged: if (visible) root.reveal(lostSigns)
                    text: root.t("The right Alt no longer writes its own signs: in %2 you cannot write %1", "Alt destro non scrive più i suoi segni: in %2 non puoi scrivere %1").arg(root.signs).arg(kcm.altGrName)
                    QQC2.Button {
                        visible: !root.optionsLocked
                        icon.name: "edit-undo-symbolic"
                        // (chosen a moment ago, or before)
                        readonly property bool fresh: kcm.undoable.place === "compose"
                        text: fresh ? root.t("Undo", "Annulla") : root.t("Turn it off", "Toglilo")
                        Accessible.description: lostSigns.text
                        Keys.onReturnPressed: click()
                        Keys.onEnterPressed: click()
                        onClicked: fresh ? kcm.undo() : kcm.setComposeKey("")
                    }
                }
                UndoStrip { page: root; place: "compose"; covered: root.noAltGr }
                Hint {
                    visible: samples.visible
                    text: root.t("Press it, let it go, then two keys in a row:", "Premilo, lascialo, poi due tasti di fila:")
                }
                Flow {
                    id: samples
                    visible: kcm.composeKey.length > 0
                    Layout.fillWidth: true
                    spacing: 8
                    Accessible.role: Accessible.StaticText
                    Accessible.name: examples.model.map(one => one[0] + " " + one[1] + " → " + one[2]).join(", ")
                    Repeater {
                        id: examples
                        model: [["'", "e", "é"], ["`", "E", "È"], ["n", "~", "ñ"], ["=", "e", "€"]]
                        delegate: Rectangle {
                            required property var modelData
                            width: words.implicitWidth + 22
                            height: words.implicitHeight + 10
                            radius: height / 2
                            color: root.look.controlColor
                            border.color: root.look.veil
                            Row {
                                id: words
                                anchors.centerIn: parent
                                spacing: 7
                                QQC2.Label { text: modelData[0] + "  " + modelData[1]; textFormat: Text.PlainText; color: root.look.hint; Accessible.ignored: true }
                                QQC2.Label { text: "→"; color: root.look.hint; Accessible.ignored: true }
                                QQC2.Label { text: modelData[2]; textFormat: Text.PlainText; font.weight: Font.DemiBold; Accessible.ignored: true }
                            }
                        }
                    }
                }

                Divider {}
                Trouble { page: root; place: "caps" }
                Pick {
                    visible: kcm.capsLockTakenBy === ""
                    name: root.t("The key %1 is for", "Il tasto %1 serve per").arg(root.capsName)
                    from: root.capsOptions
                    now: kcm.capsLock
                    locked: root.optionsLocked
                    onChosen: value => kcm.setCapsLock(value)
                }
                RowLayout {
                    visible: kcm.capsLockTakenBy !== ""
                    Layout.fillWidth: true
                    spacing: 12
                    Hint {
                        font: Kirigami.Theme.defaultFont
                        text: kcm.capsLockTakenBy === "other" ? root.t("%1 has another task, chosen in “%2”.", "%1 ha un altro compito, scelto in «%2».").arg(root.capsName).arg(root.advancedName)
                                                              : root.capsTask + "."
                    }
                    QQC2.Button {
                        visible: kcm.capsLockTakenBy !== "other" && !root.optionsLocked
                        text: root.t("Back to capitals", "Torna alle maiuscole")
                        Keys.onReturnPressed: click()
                        Keys.onEnterPressed: click()
                        onClicked: kcm.capsLockTakenBy === "compose" ? kcm.setComposeKey("") : kcm.setSwitchKeys("")
                    }
                }
                UndoStrip { page: root; place: "caps" }

                Divider {}
                Trouble { page: root; place: "numLock" }
                Pick {
                    name: root.t("Digits of the number pad (Num Lock), when you log in", "Cifre del tastierino (Bloc Num), quando accedi")
                    from: [{ value: "0", text: root.t("On", "Accese") }, { value: "1", text: root.t("Off", "Spente") }, { value: "2", text: root.t("As they were", "Com'erano") }]
                    now: String(kcm.numLock)
                    locked: kcm.locked.includes("NumLock")
                    onChosen: value => kcm.setNumLock(Number(value))
                }
                ColumnLayout {
                    visible: root.several
                    Layout.fillWidth: true
                    spacing: 12
                    Divider {}
                    Trouble { page: root; place: "mode" }
                    Pick {
                        name: root.t("The language you change to holds", "La lingua a cui passi vale")
                        from: root.modeOptions
                        now: kcm.switchMode
                        locked: kcm.locked.includes("switchMode")
                        note: kcm.switchMode === "Window" ? root.t("Each window keeps its own, and a new one starts from the first.", "Ogni finestra tiene la sua, e una nuova parte dalla prima.") : ""
                        onChosen: value => kcm.setSwitchMode(value)
                    }
                }
                UndoStrip { page: root; place: "mode" }
            }
        }

        Card {
            GoRow {
                page: root
                symbol: "input-keyboard-symbolic"
                hint: root.t("Which keys do what, everywhere and in each program", "Quali tasti fanno cosa, ovunque e in ogni programma")
                text: root.t("Shortcuts", "Scorciatoie")
                onClicked: kcm.openPage("kcm_keys")
            }
            GoRow {
                page: root
                symbol: "zoom-in-symbolic"
                hint: root.t("Keys one at a time, slower, or that do not repeat by mistake", "Tasti uno alla volta, più lenti, o che non si ripetono per sbaglio")
                text: root.t("Easier to use", "Accessibilità")
                onClicked: kcm.openPage("kcm_ngaccess")
            }
            GoRow {
                page: root
                hint: root.t("The model of the keyboard, a shortcut for each language, all the options of the keys", "Il modello di tastiera, una scorciatoia per ogni lingua, tutte le opzioni dei tasti")
                text: root.advancedName
                onClicked: kcm.openPage("kcm_keyboard")
            }
        }
    }

    // "@ # € [ ]", the commonest
    // (each apart from the others: the Arabic ones would turn the order round)
    readonly property string signs: kcm.altGrSigns.slice(0, 8).map(sign => "\u2068" + sign + "\u2069").join(" ") + (kcm.altGrSigns.length > 8 ? " …" : "")
}
