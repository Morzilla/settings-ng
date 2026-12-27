/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Settings NG, Using windows: how one opens things, what windows, desktops, corners and Alt+Tab do, how much moves and what is seen of it. All of
// it acts at once and can be taken back; what few people look for is on KDE's pages, at the foot.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

NgPage {
    id: root

    // (here the small text is at least 4.5 to 1 also on the light cards)
    readonly property real hintPaleness: look.dark ? 0.12 : 0.05
    // the height of a line of text: what goes beside what depends on how large the letters are
    readonly property real line: letters.height
    FontMetrics { id: letters; font: Kirigami.Theme.defaultFont }
    // room for two things side by side
    readonly property bool wide: width >= line * 60
    readonly property var values: kcm.values
    readonly property var hindered: kcm.hindered
    readonly property bool gone: kcm.kwin === "away" || kcm.kwin === "none"
    // the desktop whose name is open; "": none
    property string opened
    // the corner one looks at: the first that does something, or the top left one
    property int place: 7

    function locked(what) {
        return kcm.locked.includes(what);
    }
    readonly property string fixedWords: t("Set by who manages this computer", "Fissato da chi gestisce questo computer")
    function listed(name) {
        return kcm.actions.find(one => one.id === name);
    }

    // --- the words for what there is to choose, here and on the bar at the foot

    readonly property var titleClicks: [
        { id: "Maximize", text: t("Fills the screen", "Riempie lo schermo") },
        { id: "Minimize", text: t("Is minimised", "Si riduce a icona") },
        { id: "Nothing", text: t("Nothing", "Niente") },
    ]
    readonly property var placements: [
        { id: "Centered", text: t("In the middle", "Al centro") },
        { id: "Smart", text: t("Where there is room", "Dove c'è posto") },
        { id: "UnderMouse", text: t("Under the pointer", "Sotto il puntatore") },
        { id: "Maximizing", text: t("Filling the screen", "A tutto schermo") },
    ]
    readonly property var focuses: [
        { id: "ClickToFocus", text: t("With a click", "Con un clic") },
        { id: "FocusFollowsMouse", text: t("By going over it", "Passandoci sopra") },
    ]
    readonly property bool byPointer: values.focus !== "ClickToFocus"
    // (one of the others, chosen on KDE's page, is there as long as it is the one in use)
    function withCurrent(some, value, id) {
        const all = some.some(one => one.id === value) ? some : [...some, { id: value, text: t("Another way", "In un altro modo") }];
        return all.map((one, at) => ({ value: at, text: one.text, id: one.id }));
    }
    function wordIn(some, value) {
        return some.find(one => one.id === value)?.text ?? t("another way", "in un altro modo");
    }
    readonly property var places: [t("Top edge", "Bordo in alto"), t("Top right corner", "Angolo in alto a destra"), t("Right edge", "Bordo a destra"), t("Bottom right corner", "Angolo in basso a destra"),
                                   t("Bottom edge", "Bordo in basso"), t("Bottom left corner", "Angolo in basso a sinistra"), t("Left edge", "Bordo a sinistra"), t("Top left corner", "Angolo in alto a sinistra")]
    readonly property var deeds: ({
        none: t("Nothing", "Niente"),
        overview: t("See the open windows", "Vedi le finestre aperte"),
        grid: t("See all the desktops", "Vedi tutte le scrivanie"),
        desktop: t("Show the desktop", "Mostra la scrivania"),
        lock: t("Lock the screen", "Blocca lo schermo"),
        search: t("Search", "Cerca"),
        launcher: t("Programs menu", "Menu dei programmi"),
        activities: t("Activities", "Attività"),
        all: t("Windows of all the desktops", "Finestre di ogni scrivania"),
        current: t("Windows of this desktop", "Finestre di questa scrivania"),
        class: t("Windows of this program", "Finestre di questo programma"),
        switch: t("Next window", "Finestra seguente"),
        switch2: t("Next window, second list", "Finestra seguente, secondo elenco"),
    })
    function deed(action) {
        return deeds[action] ?? (listed(action)?.name || t("Something else", "Qualcos'altro"));
    }
    readonly property var offered: ["none", "overview", "grid", "desktop", "lock", "search", "launcher"]
    readonly property var layoutNames: ({
        thumbnail_grid: t("Grid", "Griglia"),
        big_icons: t("Large icons", "Icone grandi"),
        compact: t("List", "Elenco"),
        sidebar: t("At the side", "Di lato"),
        coverswitch: t("Carousel", "Giostra"),
        flipswitch: t("Pile", "Pila"),
    })
    function layoutName(id) {
        return layoutNames[id] ?? (kcm.layouts.find(one => one.id === id)?.name ?? id);
    }

    // --- the keys

    // (the arrows of the same keys are drawn together, and those of other keys below them)
    function joined(lists) {
        const sets = [];
        for (const one of lists.filter(one => (one ?? []).length > 0)) {
            const start = one.slice(0, -1);
            const end = one[one.length - 1];
            const same = sets.find(set => set.start.join() === start.join());
            same ? same.ends.push(end) : sets.push({ start: start, ends: [end] });
        }
        return sets.map(set => [...set.start, set.ends.join(" ")]);
    }
    readonly property var walkKeys: joined([...(map.columns > 1 ? [kcm.keys.left, kcm.keys.right] : []), ...(map.filled > 1 ? [kcm.keys.up, kcm.keys.down] : [])])

    // (the bar at the foot takes room from the page: what one has just pressed is not to end up behind it)
    readonly property real room: flickable?.height ?? 0
    property real roomBefore
    function stayInSight(lost) {
        const y = focused && flickable ? focused.mapToItem(flickable, 0, 0).y : -1;
        if (y >= 0 && y < room + lost) {
            showFocused();
        }
    }
    onRoomChanged: {
        const lost = roomBefore - room;
        roomBefore = room;
        if (lost > 0) {
            stayInSight(lost);
        }
    }
    onByPointerChanged: stayInSight(0)

    // --- where the keyboard goes back to

    property Item before
    onFocusedChanged: {
        let one = focused;
        while (one && one !== bar) {
            one = one.parent;
        }
        if (focused && !one && focused.activeFocusOnTab) {
            before = focused;
        }
    }

    Component.onCompleted: {
        const used = [7, 1, 5, 3, 0, 2, 4, 6].find(at => kcm.corners[at]?.action !== "none");
        place = used ?? 7;
    }

    footer: UndoBar {
        id: bar
        page: root
        words: ({
            titleClick: value => root.wordIn(root.titleClicks, value),
            placement: value => root.wordIn(root.placements, value),
            focus: value => root.wordIn(root.focuses, value).toLowerCase(),
            place: at => root.places[at] ?? "",
            action: id => root.deed(id),
            layout: id => root.layoutName(id),
            speed: factor => (speed.words[speed.steps.findIndex(one => one <= factor + 0.001)] ?? "").replace(/,.*/, ""),
        })
        onLeaving: root.before?.forceActiveFocus(Qt.TabFocusReason)
    }

    ColumnLayout {
        spacing: Kirigami.Units.largeSpacing

        Notice {
            visible: root.gone
            tint: root.look.warning
            text: kcm.kwin === "away" ? root.t("KWin, which looks after the windows, is not answering. Desktops come back here as soon as it does.", "KWin, che si occupa delle finestre, non risponde. Le scrivanie tornano qui appena risponde.")
                                      : root.t("Windows, desktops and corners work only with KWin, which this session does not use: you will find them ready when it does.", "Finestre, scrivanie e angoli funzionano solo con KWin, che questa sessione non usa: li troverai pronti quando lo userai.")
        }

        // --- opening things

        Card {
            title: root.t("Opening files and folders", "Aprire file e cartelle")
            Trouble { page: root; place: "open" }
            GridLayout {
                Layout.fillWidth: true
                columns: 3
                uniformCellWidths: true
                columnSpacing: 10
                Choice {
                    id: one
                    around: root
                    ratio: Math.min(0.42, 150 / Math.max(1, width))
                    text: root.t("One click", "Un clic")
                    chosen: root.values.oneClick === true
                    enabled: !root.locked("oneClick")
                    dimmed: !enabled && !chosen
                    step: () => two.forceActiveFocus(Qt.TabFocusReason)
                    onClicked: kcm.set("oneClick", true)
                    ClickPicture { around: root; clicks: 1; anchors.fill: parent }
                }
                Choice {
                    id: two
                    around: root
                    ratio: one.ratio
                    text: root.t("Two clicks", "Due clic")
                    chosen: root.values.oneClick === false
                    enabled: !root.locked("oneClick")
                    dimmed: !enabled && !chosen
                    step: () => one.forceActiveFocus(Qt.TabFocusReason)
                    onClicked: kcm.set("oneClick", false)
                    ClickPicture { around: root; clicks: 2; anchors.fill: parent }
                }
                TryFolder { page: root; oneClick: root.values.oneClick === true }
            }
            Hint {
                color: root.look.hint
                text: root.locked("oneClick") ? root.fixedWords
                    : root.values.oneClick ? root.t("To pick something without opening it, hold Ctrl while you click.", "Per scegliere qualcosa senza aprirlo, tieni premuto Ctrl mentre fai clic.")
                                           : root.t("The first click picks it, the second opens it.", "Il primo clic lo sceglie, il secondo lo apre.")
            }
        }

        // --- windows

        Card {
            id: windows
            title: root.t("Windows", "Finestre")
            Trouble { page: root; place: "windows" }
            GridLayout {
                Layout.fillWidth: true
                columns: root.wide ? 2 : 1
                uniformCellWidths: true
                columnSpacing: 20
                rowSpacing: 16
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignTop
                    spacing: 16
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10
                        PictureSwitch {
                            id: top
                            page: root
                            text: root.t("Drag a window to the top to fill the screen", "Trascina una finestra in alto per riempire lo schermo")
                            on: root.values.top === true
                            locked: root.locked("top")
                            onTurned: on => kcm.set("top", on)
                            DragPicture { around: root; anchors.fill: parent; on: top.on; playing: top.lively }
                        }
                        PictureSwitch {
                            id: side
                            page: root
                            text: root.t("Drag it to a side for half the screen", "Trascinala di lato per metà schermo")
                            on: root.values.side === true
                            locked: root.locked("side")
                            onTurned: on => kcm.set("side", on)
                            DragPicture { around: root; anchors.fill: parent; side: true; on: side.on; playing: side.lively }
                        }
                    }
                    Chips {
                        page: root
                        name: root.t("Double click on the title", "Doppio clic sul titolo")
                        options: root.withCurrent(root.titleClicks, root.values.titleClick)
                        value: options.findIndex(one => one.id === root.values.titleClick)
                        locked: root.locked("titleClick")
                        onPicked: value => kcm.set("titleClick", options[value].id)
                    }
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignTop
                    spacing: 16
                    Chips {
                        page: root
                        name: root.t("New windows open", "Le finestre nuove si aprono")
                        options: root.withCurrent(root.placements, root.values.placement)
                        value: options.findIndex(one => one.id === root.values.placement)
                        locked: root.locked("placement")
                        onPicked: value => kcm.set("placement", options[value].id)
                    }
                    ColumnLayout {
                        // (what is chosen here is to be read with what comes of it)
                        readonly property bool shownWhole: true
                        spacing: 12
                        Chips {
                            page: root
                            name: root.t("You choose the window to type in", "Scegli la finestra in cui scrivere")
                            options: root.withCurrent(root.focuses, root.values.focus)
                            value: options.findIndex(one => one.id === root.values.focus)
                            locked: root.locked("focus")
                            noteColor: root.look.hint
                            note: root.byPointer ? root.t("What you type goes to the window under the pointer: moving the mouse by accident is enough to change it.", "Quello che scrivi va alla finestra sotto il puntatore: basta spostare il mouse per sbaglio e cambia.")
                                                 : root.t("The window you clicked keeps what you type, wherever the pointer goes.", "La finestra su cui hai fatto clic riceve quello che scrivi, ovunque vada il puntatore.")
                            onPicked: value => kcm.set("focus", options[value].id)
                        }
                        SwitchRow {
                            visible: root.byPointer
                            ring: true
                            text: root.t("The window under the pointer also comes in front", "La finestra sotto il puntatore viene anche davanti")
                            hint: root.locked("raise") ? root.fixedWords : ""
                            hintColor: root.look.hint
                            on: root.values.raise === true
                            switchEnabled: !root.locked("raise")
                            onToggled: on => { kcm.set("raise", on); settle(); }
                        }
                    }
                }
            }
        }

        // --- desktops

        Card {
            id: desks
            readonly property bool fixed: root.locked("desktops")
            readonly property bool many: kcm.desktops.length > 1
            // the next number of rows, more or less, that leaves none of them empty; 0: there is none
            function rowsFrom(by) {
                const count = kcm.desktops.length;
                for (let rows = map.filled + by; rows >= 1 && rows <= count; rows += by) {
                    if (Math.ceil(count / Math.ceil(count / rows)) === rows) {
                        return rows;
                    }
                }
                return 0;
            }
            visible: kcm.kwin !== "none"
            title: root.t("Desktops", "Scrivanie")
            subtitle: kcm.desktops.length > 1 ? String(kcm.desktops.length) : ""
            spacing: 14
            Trouble { page: root; place: "desktops" }
            Empty {
                visible: kcm.desktops.length === 0
                busy: kcm.kwin === "asking"
                icon: "preferences-desktop-virtual"
                text: busy ? root.t("Looking", "Sto guardando") : root.t("Desktops cannot be seen now", "Adesso le scrivanie non si vedono")
                hint: busy ? "" : root.t("Only KWin knows them, and it is not answering.", "Le conosce solo KWin, che non risponde.")
            }
            GridLayout {
                id: around
                // (what is said of the desktops goes beside them, unless they take all the room)
                readonly property real need: map.columns * 150 + (map.columns - 1) * map.gap
                readonly property bool beside: width - need >= root.line * 18
                visible: kcm.desktops.length > 0
                Layout.fillWidth: true
                columns: beside ? 2 : 1
                columnSpacing: 20
                rowSpacing: 14
                DeskMap {
                    id: map
                    page: root
                    Layout.alignment: Qt.AlignTop
                    Layout.fillWidth: true
                    Layout.maximumWidth: around.beside ? around.need : -1
                    Layout.minimumWidth: around.beside ? around.need : 0
                    desktops: kcm.desktops
                    rows: kcm.rows
                    picked: root.opened
                    locked: desks.fixed || root.gone
                    onAsked: id => { if (!panel.leave()) return; root.opened = id; if (id.length > 0) Qt.callLater(panel.start); }
                }
                Item {
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignTop
                    // (beside the desktops there is room for the one or the other: nothing moves when one is opened)
                    implicitHeight: around.beside ? Math.max(said.implicitHeight, panel.implicitHeight) : panel.visible ? panel.implicitHeight : said.implicitHeight
                    DeskPanel {
                        id: panel
                        anchors.left: parent.left
                        anchors.right: parent.right
                        page: root
                        desktops: kcm.desktops
                        picked: root.opened
                        onClosed: id => { root.opened = ""; map.takeFocus(id); }
                        onRemoved: id => {
                            const at = kcm.desktops.findIndex(one => one.id === id);
                            root.opened = "";
                            kcm.removeDesktop(id);
                            map.takeFocus((kcm.desktops[at] ?? kcm.desktops[at - 1])?.id ?? "");
                        }
                    }
                    ColumnLayout {
                        id: said
                        visible: !panel.visible
                        anchors.left: parent.left
                        anchors.right: parent.right
                        spacing: 6
                        QQC2.Label {
                            visible: !desks.many
                            Layout.fillWidth: true
                            text: root.t("With another desktop you keep work apart from the rest: each has its own windows, and you go from one to the other when you like.", "Con un'altra scrivania tieni il lavoro separato dal resto: ognuna ha le sue finestre, e passi dall'una all'altra quando vuoi.")
                            wrapMode: Text.Wrap
                        }
                        Hint {
                            visible: !desks.fixed
                            color: root.look.hint
                            font: Kirigami.Theme.defaultFont
                            text: root.gone ? root.t("They cannot be changed until KWin answers.", "Non si possono cambiare finché KWin non risponde.") : desks.many ? root.t("Press one to change its name or remove it.", "Premine una per cambiarle nome o toglierla.") : root.t("Press it to change its name.", "Premila per cambiarle nome.")
                        }
                        KeyLine { visible: desks.many && sets.length > 0; Layout.topMargin: 8; page: root; sets: root.walkKeys; text: root.t("Go from one to the next", "Passi dall'una all'altra") }
                        KeyLine { visible: desks.many && names.length > 0; Layout.topMargin: 4; page: root; names: root.listed("grid")?.on !== false ? kcm.keys.grid ?? [] : []; text: root.t("See them all, and drag them into the order you like", "Le vedi tutte, e le trascini nell'ordine che vuoi") }
                    }
                }
            }
            RowLayout {
                visible: kcm.desktops.length > 0 && !desks.fixed
                Layout.fillWidth: true
                spacing: 12
                QQC2.Button {
                    id: add
                    icon.name: "list-add-symbolic"
                    text: root.t("Add a desktop", "Aggiungi una scrivania")
                    enabled: kcm.desktops.length < kcm.mostDesktops && !root.gone
                    Keys.onReturnPressed: click()
                    Keys.onEnterPressed: click()
                    onClicked: { if (!panel.leave()) return; root.opened = ""; kcm.addDesktop(); }
                }
                Hint { color: root.look.hint; text: kcm.desktops.length >= kcm.mostDesktops ? root.t("%1 are the most there can be", "Più di %1 non ce ne stanno").arg(kcm.mostDesktops) : "" }
                QQC2.Label { id: rowsWords; visible: desks.many; text: map.filled === 1 ? root.t("In one row", "Su una fila") : root.t("In %1 rows", "Su %1 file").arg(map.filled) }
                QQC2.Button {
                    visible: rowsWords.visible
                    icon.name: "list-remove-symbolic"
                    enabled: desks.rowsFrom(-1) > 0 && !root.gone
                    Accessible.name: root.t("One row less", "Una fila in meno")
                    QQC2.ToolTip.text: Accessible.name
                    QQC2.ToolTip.visible: hovered
                    Keys.onReturnPressed: click()
                    Keys.onEnterPressed: click()
                    onClicked: kcm.setRows(desks.rowsFrom(-1))
                }
                QQC2.Button {
                    visible: rowsWords.visible
                    icon.name: "list-add-symbolic"
                    enabled: desks.rowsFrom(1) > 0 && !root.gone
                    Accessible.name: root.t("One row more", "Una fila in più")
                    QQC2.ToolTip.text: Accessible.name
                    QQC2.ToolTip.visible: hovered
                    Keys.onReturnPressed: click()
                    Keys.onEnterPressed: click()
                    onClicked: kcm.setRows(desks.rowsFrom(1))
                }
            }
            Hint { visible: desks.fixed; color: root.look.hint; text: root.fixedWords }
        }

        // --- corners and edges

        Card {
            id: edges
            readonly property var its: kcm.corners[root.place] ?? {}
            title: root.t("Corners and edges", "Angoli e bordi")
            subtitle: root.t("Take the pointer there, and something happens", "Ci porti il puntatore, e succede qualcosa")
            spacing: 14
            Trouble { page: root; place: "corners" }
            GridLayout {
                id: spread
                Layout.fillWidth: true
                readonly property bool narrow: edges.width < 264 + 18 + 32 + root.line * 20
                columns: narrow ? 1 : 2
                columnSpacing: 18
                rowSpacing: 14
                ColumnLayout {
                    Layout.alignment: Qt.AlignTop | Qt.AlignHCenter
                    Layout.fillWidth: false
                    spacing: 8
                    EdgeMap {
                        page: root
                        corners: kcm.corners
                        names: root.places
                        words: root.deed
                        picked: root.place
                        onAsked: place => root.place = place
                    }
                    Hint {
                        visible: root.values.overFull !== true
                        color: root.look.hint
                        Layout.preferredWidth: 264
                        Layout.fillWidth: false
                        horizontalAlignment: Text.AlignHCenter
                        text: root.t("Corners and edges do nothing while a window fills the whole screen.", "Angoli e bordi non funzionano mentre una finestra occupa tutto lo schermo.")
                    }
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignTop
                    spacing: 8
                    QQC2.Label { Layout.fillWidth: true; text: root.places[root.place] ?? ""; font.weight: Font.DemiBold; elide: Text.ElideRight }
                    ActionGrid {
                        page: root
                        name: root.places[root.place] ?? ""
                        value: edges.its.action ?? "none"
                        locked: edges.its.locked === true
                        crowded: (edges.its.others ?? 0) > 0
                        options: {
                            const known = kcm.actions;
                            const ids = root.offered.filter(id => known.some(one => one.id === id));
                            const all = ids.includes(value) ? ids : [...ids, value];
                            return all.map(id => ({ id: id, text: root.deed(id), off: id !== value && known.some(one => one.id === id && (!one.on || one.locked)) }));
                        }
                        onPicked: id => kcm.setCorner(root.place, id)
                    }
                    Hint {
                        visible: text.length > 0
                        color: root.look.hint
                        text: edges.its.locked ? root.fixedWords
                            : (edges.its.others ?? 0) > 0 ? root.t("More than one thing is set for this place: choosing one here leaves only that.", "Per questo punto è impostata più di una cosa: se ne scegli una qui, resta solo quella.")
                            : (edges.its.asleep ?? "").length > 0 && edges.its.action === "none" ? root.t("“%1” is set here, but it does not work now.", "Qui è impostato «%1», che però adesso non funziona.").arg(root.deed(edges.its.asleep)) : ""
                    }
                    Hint { visible: root.place % 2 === 0 && root.values.atEdges === 2; color: root.look.hint; text: root.t("On the edges you also go to the desktop beside: this was chosen in “Advanced corners”.", "Dai bordi passi anche alla scrivania accanto: è stato scelto in «Angoli avanzati».") }
                    Hint { visible: root.place % 2 === 0; color: root.look.hint; text: root.t("If the panel hides itself on this edge, the panel comes out instead.", "Se su questo bordo il pannello si nasconde, esce lui al suo posto.") }
                }
            }
        }

        // --- Alt+Tab

        Card {
            id: tabs
            readonly property bool strict: root.values.focus === "FocusUnderMouse" || root.values.focus === "FocusStrictlyUnderMouse"
            readonly property bool fixed: root.locked("layout") || root.values.layoutShown === false && root.locked("layoutShown")
            title: root.t("From one window to the next", "Da una finestra all'altra")
            spacing: 14
            Trouble { page: root; place: "tabs" }
            KeyLine { page: root; names: kcm.keys.tab ?? []; text: root.t("Hold the first key and press the last until you are on the one you want", "Tieni premuto il primo tasto e premi l'ultimo finché arrivi a quella che vuoi") }
            Notice {
                visible: tabs.strict || root.values.layoutShown === false
                tint: root.look.accent
                icon: "dialog-information-symbolic"
                text: tabs.strict ? root.t("The windows are not shown now, because the one to type in is always the one under the pointer.", "Adesso le finestre non si vedono, perché quella in cui scrivi è sempre quella sotto il puntatore.")
                    : tabs.fixed ? root.t("Nothing is shown while you change: it was set by who manages this computer.", "Mentre cambi non si vede niente: l'ha fissato chi gestisce questo computer.")
                                 : root.t("Nothing is shown now while you change. Choose a picture to see the windows.", "Adesso mentre cambi non si vede niente. Scegli un disegno per vedere le finestre.")
                QQC2.Button {
                    visible: tabs.strict && !root.locked("focus")
                    text: root.t("Show them", "Falle vedere")
                    Accessible.description: root.t("You choose the window to type in by going over it, and it stays the one until you go over another", "Scegli la finestra in cui scrivere passandoci sopra, e resta quella finché non passi su un'altra")
                    Keys.onReturnPressed: click()
                    Keys.onEnterPressed: click()
                    onClicked: { kcm.set("focus", "FocusFollowsMouse"); lists.itemAt(0)?.forceActiveFocus(visualFocus ? Qt.TabFocusReason : Qt.OtherFocusReason); }
                }
            }
            GridLayout {
                Layout.fillWidth: true
                columns: Math.max(3, Math.min(width >= root.line * 41 ? 6 : 3, kcm.layouts.length))
                uniformCellWidths: true
                columnSpacing: 10
                rowSpacing: 10
                Repeater {
                    id: lists
                    property Item holder
                    // (none: nothing is shown, or the one that was set is not there any more)
                    readonly property int current: root.values.layoutShown === false ? -1 : kcm.layouts.findIndex(one => one.id === root.values.layout)
                    model: kcm.layouts.length
                    delegate: Choice {
                        id: list
                        required property int index
                        readonly property var its: kcm.layouts[index] ?? {}
                        around: root
                        text: root.layoutName(its.id ?? "")
                        chosen: index === lists.current
                        enabled: !tabs.fixed && !tabs.strict
                        dimmed: !enabled && !chosen
                        Layout.maximumWidth: 270
                        // (Tab goes past them, as with the other choices of one among many)
                        activeFocusOnTab: lists.holder ? lists.holder === list : index === Math.max(0, lists.current)
                        onActiveFocusChanged: lists.holder = activeFocus ? list : lists.holder === list ? null : lists.holder
                        step: by => lists.itemAt(index + by)?.forceActiveFocus(Qt.TabFocusReason)
                        onClicked: kcm.set("layout", its.id)
                        SwitcherPicture { around: root; layout: list.its.id ?? ""; anchors.fill: parent }
                    }
                }
            }
            Notice {
                visible: kcm.untried.length > 0 && kcm.untried === root.values.layout
                text: root.t("This list does not open: with Alt+Tab you may see nothing. Better to choose another.", "Questo elenco non si apre: con Alt+Tab potresti non vedere niente. Meglio sceglierne un altro.")
            }
            RowLayout {
                visible: root.locked("layout") || kcm.canTry && !tabs.strict && !tabs.fixed
                Layout.fillWidth: true
                spacing: 12
                Hint { color: root.look.hint; text: root.locked("layout") ? root.fixedWords : root.t("The sample has pretend windows: Tab goes on, Esc closes it.", "La prova ha finestre finte: Tab va avanti, Esc la chiude.") }
                QQC2.Button {
                    visible: kcm.canTry && !tabs.strict && lists.current >= 0
                    icon.name: "media-playback-start-symbolic"
                    text: root.t("Try “%1”", "Prova «%1»").arg(root.layoutName(root.values.layout ?? ""))
                    Keys.onReturnPressed: click()
                    Keys.onEnterPressed: click()
                    onClicked: kcm.tryLayout(root.values.layout)
                }
            }
            Divider {}
            GridLayout {
                Layout.fillWidth: true
                columns: width >= root.line * 42 ? 2 : 1
                uniformCellWidths: true
                columnSpacing: 32
                rowSpacing: 14
                SwitchRow {
                    Layout.alignment: Qt.AlignTop
                    Layout.preferredWidth: 1
                    ring: true
                    text: root.t("Show minimised windows too", "Mostra anche le finestre ridotte a icona")
                    hint: root.locked("minimized") ? root.fixedWords : root.values.minimized === 2 ? root.t("Now only those: it was chosen in “Advanced Alt+Tab”", "Adesso solo quelle: è stato scelto in «Alt+Tab avanzato»") : ""
                    hintColor: root.look.hint
                    on: root.values.minimized !== 1
                    switchEnabled: !root.locked("minimized") && !tabs.strict
                    onToggled: on => { kcm.set("minimized", on ? 0 : 1); settle(); }
                }
                SwitchRow {
                    Layout.alignment: Qt.AlignTop
                    Layout.preferredWidth: 1
                    ring: true
                    text: root.t("Show those of the other desktops too", "Mostra anche quelle delle altre scrivanie")
                    spoken: root.t("Show the windows of the other desktops too", "Mostra anche le finestre delle altre scrivanie")
                    hint: root.locked("otherDesktops") ? root.fixedWords : root.values.otherDesktops === 2 ? root.t("Now only those: it was chosen in “Advanced Alt+Tab”", "Adesso solo quelle: è stato scelto in «Alt+Tab avanzato»")
                        : kcm.desktops.length === 1 ? root.t("Now there is only this one", "Adesso c'è solo questa") : ""
                    hintColor: root.look.hint
                    on: root.values.otherDesktops !== 1
                    switchEnabled: !root.locked("otherDesktops") && !tabs.strict
                    onToggled: on => { kcm.set("otherDesktops", on ? 0 : 1); settle(); }
                }
            }
        }

        // --- how much moves

        Card {
            id: motion
            title: root.t("Movement and effects", "Movimento ed effetti")
            spacing: 14
            Trouble { page: root; place: "motion" }
            RowLayout {
                Layout.fillWidth: true
                spacing: 18
                MotionPicture { id: sample; page: root; factor: root.values.animations ?? 1; Layout.alignment: Qt.AlignTop }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    QQC2.Label { Layout.fillWidth: true; text: root.t("Animations: %1", "Animazioni: %1").arg(speed.word.toLowerCase()); wrapMode: Text.Wrap }
                    SpeedSlider {
                        id: speed
                        page: root
                        factor: root.values.animations ?? 1
                        locked: root.locked("animations")
                        onChosen: factor => { kcm.set("animations", factor); sample.play(); }
                    }
                    Hint { visible: root.locked("animations"); color: root.look.hint; text: root.fixedWords }
                }
            }
            GridLayout {
                id: effects
                readonly property bool narrow: width < root.line * 42
                Layout.fillWidth: true
                columns: narrow ? 1 : 3
                uniformCellWidths: true
                columnSpacing: 10
                rowSpacing: 10
                Repeater {
                    model: [
                        { what: "wobbly", text: root.t("Wobbling windows", "Finestre che ondeggiano"), hint: root.t("When you move them, as if made of jelly", "Quando le sposti, come fossero di gelatina") },
                        { what: "dim", text: root.t("Darker windows behind", "Finestre dietro più scure"), hint: root.t("The one you are using stands out", "Quella che stai usando risalta") },
                        { what: "blur", text: root.t("Blur behind the glass", "Sfocatura dietro al vetro"), hint: root.t("Without it, what is behind panels and windows is seen sharp", "Senza, quello che sta dietro a pannelli e finestre si vede nitido") },
                    ]
                    delegate: PictureSwitch {
                        id: effect
                        required property var modelData
                        page: root
                        flat: effects.narrow
                        most: 96
                        text: modelData.text
                        hint: modelData.hint
                        on: root.values[modelData.what] === true
                        locked: root.hindered[modelData.what] === "locked"
                        hindrance: root.hindered[modelData.what] === "computer" ? root.t("This computer cannot show it now", "Questo computer adesso non riesce a mostrarlo") : ""
                        onTurned: on => kcm.set(modelData.what, on)
                        EffectPicture { around: root; anchors.fill: parent; kind: effect.modelData.what; on: effect.on; playing: effect.lively }
                    }
                }
            }
        }

        // --- the rest

        Card {
            title: root.t("For the rest", "Per il resto")
            GridLayout {
                Layout.fillWidth: true
                columns: root.wide ? 2 : 1
                uniformCellWidths: true
                columnSpacing: 32
                rowSpacing: 16
                Repeater {
                    model: [
                        { title: root.t("More options for what is here", "Altre opzioni di quello che c'è qui"), pages: [
                            { page: "kcm_kwinoptions", text: root.t("Advanced windows", "Finestre avanzate"), hint: root.t("The other clicks on the title, how windows stick to each other", "Gli altri clic sul titolo, come le finestre si attaccano tra loro") },
                            { page: "kcm_kwin_virtualdesktops", text: root.t("Advanced desktops", "Scrivanie avanzate"), hint: root.t("What you see when you change, from the last to the first again", "Cosa si vede quando cambi, e se dall'ultima torni alla prima") },
                            { page: "kcm_kwinscreenedges", text: root.t("Advanced corners", "Angoli avanzati"), hint: root.t("How long the pointer waits, windows of one program", "Quanto deve aspettare il puntatore, le finestre di un programma") },
                            { page: "kcm_kwintabbox", text: root.t("Advanced Alt+Tab", "Alt+Tab avanzato"), hint: root.t("In what order, and a second list with keys of its own", "In che ordine, e un secondo elenco con tasti suoi") },
                            { page: "kcm_kwin_effects", text: root.t("All the effects", "Tutti gli effetti"), hint: root.t("How windows open and close, and the details of each effect", "Come le finestre si aprono e si chiudono, i dettagli di ogni effetto") },
                        ] },
                        { title: root.t("Something else", "Altre cose"), pages: [
                            { page: "kcm_kwinrules", symbol: "window-symbolic", text: root.t("Window rules", "Regole delle finestre"), hint: root.t("For one window or one program: always here, always this large", "Per una finestra o un programma: sempre qui, sempre grande così") },
                            { page: "kcm_kwin_scripts", symbol: "system-run-symbolic", text: root.t("Window scripts", "Script per le finestre"), hint: root.t("Small additions that move or arrange them", "Piccole aggiunte che le spostano o le sistemano") },
                            { page: "kcm_activities", glyph: "activities", text: root.t("Activities", "Attività"), hint: root.t("Different windows for different things to do", "Finestre diverse per cose diverse da fare") },
                            { page: "kcm_keys", symbol: "input-keyboard-symbolic", text: root.t("Keyboard shortcuts", "Scorciatoie da tastiera"), hint: root.t("The keys for windows and desktops", "I tasti per finestre e scrivanie") },
                            { page: "kcm_workspace", symbol: "input-mouse-symbolic", text: root.t("Clicks and scrolling", "Clic e scorrimento"), hint: root.t("Clicks in the scroll bar, middle click, small hints", "Clic nella barra di scorrimento, tasto centrale, suggerimenti") },
                        ] },
                    ]
                    delegate: ColumnLayout {
                        id: group
                        required property var modelData
                        Layout.alignment: Qt.AlignTop
                        Layout.fillWidth: true
                        spacing: 10
                        QQC2.Label { Layout.fillWidth: true; text: group.modelData.title; wrapMode: Text.Wrap }
                        Repeater {
                            model: group.modelData.pages
                            delegate: GoRow {
                                required property var modelData
                                page: root
                                symbol: modelData.symbol ?? ""
                                glyph: modelData.glyph ?? ""
                                hint: modelData.hint
                                text: modelData.text
                                onClicked: kcm.openPage(modelData.page)
                            }
                        }
                    }
                }
            }
        }
    }
}
