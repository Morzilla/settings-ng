/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Settings NG, Look: light or dark, the accent colour, the themes, the wallpaper, and the names of the rest. Whatever is
// changed here is applied at once, and the bar at the bottom takes it back. To get and remove themes there is KDE's page.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Dialogs
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

NgPage {
    id: root

    readonly property var own: kcm.accentSource === "theme" ? undefined : kcm.accent
    // the theme whose details are open
    property string opened

    function themeOf(id) {
        return kcm.themes.find(theme => theme.id === id) ?? ({});
    }
    readonly property var colours: [
        ["#e93a9a", t("Pink", "Rosa")], ["#e93d58", t("Red", "Rosso")], ["#e9643a", t("Orange", "Arancione")], ["#e8cb2d", t("Yellow", "Giallo")],
        ["#3dd425", t("Green", "Verde")], ["#00d3b8", t("Teal", "Verde acqua")], ["#3daee9", t("Blue", "Azzurro")], ["#b875dc", t("Lilac", "Lilla")],
        ["#926ee4", t("Purple", "Viola")], ["#686b6f", t("Grey", "Grigio")]
    ]
    // the parts of a theme, in words
    readonly property var partNames: ({
        colours: t("colours", "colori"), style: t("buttons and fields", "pulsanti e campi"), icons: t("icons", "icone"),
        frames: t("window frames", "cornici delle finestre"), panel: t("panel style", "stile del pannello"), pointer: t("pointer", "puntatore"),
        fonts: t("typeface", "carattere"), wallpaper: t("wallpaper", "sfondo"), start: t("start picture", "schermata di avvio")
    })
    function listOf(parts) {
        const names = Object.keys(partNames).filter(part => parts.includes(part)).map(part => partNames[part]);
        return names.length > 1 ? names.slice(0, -1).join(", ") + t(" and ", " e ") + names[names.length - 1] : names.join("");
    }
    readonly property bool listed: colours.some(colour => Qt.colorEqual(colour[0], kcm.accent))
    readonly property bool ownColour: kcm.accentSource === "own" && !listed

    // (what other pages and programs changed meanwhile)
    onVisibleChanged: if (visible) kcm.refresh()

    Connections {
        target: kcm
        property string doing
        function onBusyChanged() {
            // (what was tried is in use: the bar at the bottom says so)
            if (kcm.busy.length === 0 && doing === "theme" && kcm.failure.length === 0) {
                root.closeDetails();
            }
            doing = kcm.busy;
        }
    }
    signal cardWanted(id: string)
    // What was opened is brought into view, whole, and the card it belongs to with it if there is room for both
    function reveal(card, details) {
        revealing.card = card;
        revealing.details = details;
        revealing.restart();
    }
    Timer {
        id: revealing
        property Item card
        property Item details
        // (once it is laid out, and after the page has followed the keyboard)
        interval: 90
        onTriggered: {
            const view = root.flickable;
            if (!card || !details?.visible) {
                return;
            }
            const margin = Kirigami.Units.gridUnit * 1.5;
            const top = card.mapToItem(view.contentItem, 0, 0).y - margin;
            const bottom = details.mapToItem(view.contentItem, 0, details.height).y + margin;
            const last = Math.max(0, view.contentHeight + view.bottomMargin - view.height);
            let y = Math.max(view.contentY, bottom - view.height);
            if (bottom - top <= view.height || y === view.contentY) {
                y = Math.min(y, top);
            }
            slide.to = Math.max(0, Math.min(last, y));
            slide.restart();
        }
    }
    NumberAnimation { id: slide; target: root.flickable; property: "contentY"; duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic }
    // the keyboard goes back to the card it came from
    function closeDetails() {
        const id = opened;
        opened = "";
        cardWanted(id);
    }

    ColorDialog {
        id: dialog
        title: root.t("Accent colour", "Colore principale")
        onAccepted: kcm.setAccent("own", selectedColor)
    }

    footer: Item {
        id: bar
        readonly property var last: kcm.undoable[0] ?? null
        readonly property bool owes: kcm.owed.why !== undefined
        // the wallpaper that is not back yet, and what to do for it
        readonly property string owedText: {
            if (!owes) {
                return "";
            }
            const why = kcm.owed.why;
            return root.t("The wallpaper you had is still to be put back", "Lo sfondo di prima è ancora da rimettere")
                + (why === "shell" ? root.t(": the desktop is not answering. It goes back by itself when the desktop answers, if this page is open.", ": la scrivania non risponde. Torna da solo quando la scrivania risponde, se questa pagina è aperta.")
                 : why === "activity" ? (kcm.owed.name ? root.t(": it belongs to the activity “%1”. Go there, then press “Try again”.", ": è quello dell'attività «%1». Vai lì, poi premi «Riprova».").arg(kcm.owed.name)
                                                      : root.t(": it belongs to another activity. Go there, then press “Try again”.", ": è quello di un'altra attività. Vai lì, poi premi «Riprova»."))
                 : why === "screen" ? root.t(": its screen is not connected.", ": il suo schermo non è collegato.") : ".")
                + (kcm.owed.kept ? "" : root.t(" Leave this page open until then: this could not be saved.", " Fino ad allora lascia aperta questa pagina: non si è potuto salvarlo."));
        }
        visible: last !== null || kcm.failure.length > 0 || owes
        implicitHeight: visible ? strip.implicitHeight + 20 : 0
        Rectangle {
            id: strip
            anchors.fill: parent
            anchors.leftMargin: Kirigami.Units.gridUnit * 1.5
            anchors.rightMargin: Kirigami.Units.gridUnit * 1.5
            anchors.topMargin: 6
            anchors.bottomMargin: 14
            implicitHeight: words.implicitHeight + 20
            radius: 14
            color: Qt.alpha(tone, root.look.dark ? 0.20 : 0.14)
            border.color: Qt.alpha(tone, 0.45)
            readonly property color tone: kcm.failure.length > 0 || bar.owes ? root.look.bad : root.look.accent
            Accessible.role: Accessible.AlertMessage
            Accessible.name: message.text
            RowLayout {
                id: words
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 8
                spacing: 6
                QQC2.Label {
                    id: message
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    textFormat: Text.PlainText
                    text: {
                        if (kcm.failure === "undo") {
                            return root.t("It could not be taken back: a file cannot be written. Nothing was changed. Try again.", "Non si è potuto tornare indietro: un file non si può scrivere. Non è cambiato niente. Riprova.");
                        }
                        if (kcm.failure === "half") {
                            return root.t("Only a part was taken back: a file cannot be written. Press “Undo” to finish.", "Si è tornati indietro solo in parte: un file non si può scrivere. Premi «Annulla» per finire.");
                        }
                        if (kcm.failure === "journal") {
                            return root.t("Nothing was changed: how it is now could not be saved, and there would be no undo. The disk may be full.", "Non è cambiato niente: non si è potuto salvare com'è adesso, e non si potrebbe annullare. Forse il disco è pieno.");
                        }
                        if (kcm.failure === "desktop") {
                            return root.t("Nothing was changed: the desktop is not answering, and it is the one that makes the panels.", "Non è cambiato niente: la scrivania non risponde, ed è lei che crea i pannelli.");
                        }
                        if (kcm.failure === "denied") {
                            return root.t("Who manages this computer does not allow it.", "Chi gestisce questo computer non lo permette.");
                        }
                        if (kcm.failure.length > 0) {
                            return root.t("It could not be applied.", "Non si è potuto applicare.");
                        }
                        if (bar.last === null) {
                            return bar.owedText;
                        }
                        const what = bar.last?.kind === "accent" ? root.t("Accent colour changed.", "Colore principale cambiato.")
                                   : bar.last?.name ? root.t("“%1” is in use.", "Ora usi «%1».").arg(bar.last.name)
                                   : root.t("The theme follows day and night.", "Il tema segue il giorno e la notte.");
                        const own = bar.last?.kind === "mode" && bar.last.replaced.length > 0
                            ? root.t(" Also replaced, though you had chosen it: %1.", " Sostituito anche ciò che avevi scelto tu: %1.").arg(root.listOf(bar.last.replaced)) : "";
                        return what + own + (bar.last?.layout ? root.t(" The panels you had do not come back.", " I pannelli di prima non tornano.") : "")
                            + (bar.last?.unknown ? root.t(" Nor does the wallpaper of a screen that did not say which one it had.", " E nemmeno lo sfondo di uno schermo che non ha detto quale aveva.") : "")
                            + (bar.owes ? " " + bar.owedText : "");
                    }
                }
                QQC2.Button {
                    visible: kcm.undoable.length > 1
                    enabled: kcm.busy.length === 0
                    flat: true
                    text: root.t("Undo all", "Annulla tutto")
                    QQC2.ToolTip.text: root.t("As it was before the last %1 changes", "Com'era prima delle ultime %1 modifiche").arg(kcm.undoable.length)
                    QQC2.ToolTip.visible: hovered
                    Accessible.description: QQC2.ToolTip.text
                    onClicked: kcm.undo(kcm.undoable.length)
                }
                QQC2.Button {
                    visible: bar.owes && kcm.failure.length === 0
                    enabled: kcm.busy.length === 0
                    text: root.t("Try again", "Riprova")
                    onClicked: kcm.putWallpaper()
                }
                QQC2.Button {
                    visible: bar.last !== null
                    enabled: kcm.busy.length === 0
                    icon.name: "edit-undo-symbolic"
                    text: root.t("Undo", "Annulla")
                    onClicked: kcm.undo(1)
                }
                QQC2.ToolButton {
                    icon.name: "window-close-symbolic"
                    Accessible.name: kcm.failure.length > 0 ? root.t("Close", "Chiudi") : root.t("Keep it like this", "Va bene così")
                    QQC2.ToolTip.text: Accessible.name
                    QQC2.ToolTip.visible: hovered
                    onClicked: kcm.keep()
                }
            }
        }
    }

    ColumnLayout {
        spacing: Kirigami.Units.largeSpacing

        // light, dark, automatic
        Card {
            title: root.t("Light or dark", "Chiaro o scuro")
            RowLayout {
                Layout.fillWidth: true
                spacing: 10
                Choice {
                    around: root
                    text: root.t("Light", "Chiaro")
                    chosen: kcm.mode === "light"
                    busy: chosen && kcm.busy === "mode"
                    ratio: 0.52
                    onClicked: if (!chosen) kcm.setMode("light")
                    Sketch { anchors.fill: parent; colours: root.themeOf(kcm.lightTheme).colours ?? {}; accent: root.own }
                }
                Choice {
                    around: root
                    text: root.t("Dark", "Scuro")
                    chosen: kcm.mode === "dark"
                    busy: chosen && kcm.busy === "mode"
                    ratio: 0.52
                    onClicked: if (!chosen) kcm.setMode("dark")
                    Sketch { anchors.fill: parent; colours: root.themeOf(kcm.darkTheme).colours ?? {}; accent: root.own }
                }
                Choice {
                    around: root
                    id: auto
                    text: root.t("Automatic", "Automatico")
                    chosen: kcm.mode === "auto"
                    busy: chosen && kcm.busy === "mode"
                    ratio: 0.52
                    onClicked: if (!chosen) kcm.setMode("auto")
                    Sketch { id: day; anchors.fill: parent; colours: root.themeOf(kcm.lightTheme).colours ?? {}; accent: root.own }
                    Item {
                        anchors { top: parent.top; bottom: parent.bottom; right: parent.right }
                        width: Math.round(parent.width / 2)
                        clip: true
                        Sketch { anchors.right: parent.right; width: day.width; height: day.height; colours: root.themeOf(kcm.darkTheme).colours ?? {}; accent: root.own }
                    }
                }
            }
            LinkRow {
                visible: kcm.mode === "auto"
                hint: {
                    const at = kcm.next.at;
                    if (!at) {
                        return root.t("The theme changes at dawn and at dusk.", "Il tema cambia all'alba e al tramonto.");
                    }
                    const time = at.toLocaleTimeString(Qt.locale(), Locale.ShortFormat);
                    return (kcm.next.dark ? root.t("It turns dark at about %1, as soon as you pause for a moment.", "Diventa scuro verso le %1, appena ti fermi un momento.")
                                          : root.t("It turns light at about %1, as soon as you pause for a moment.", "Diventa chiaro verso le %1, appena ti fermi un momento.")).arg(time);
                }
                text: root.t("Change the times", "Cambia gli orari")
                onClicked: kcm.openHours()
            }
            Hint {
                visible: kcm.mode === "auto" && kcm.ownParts.length > 0
                text: root.t("The next change also replaces what you have chosen yourself: %1.", "Il prossimo cambio sostituisce anche ciò che hai scelto tu: %1.").arg(root.listOf(kcm.ownParts))
            }
            GridLayout {
                visible: kcm.mode === "auto"
                Layout.fillWidth: true
                columns: 2
                columnSpacing: 12
                Repeater {
                    model: [false, true]
                    delegate: RowLayout {
                        id: side
                        required property bool modelData
                        readonly property var choices: kcm.themes.filter(theme => theme.whole && theme.dark === modelData)
                        readonly property string current: modelData ? kcm.darkTheme : kcm.lightTheme
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        spacing: 10
                        QQC2.Label { text: side.modelData ? root.t("At night", "Di notte") : root.t("By day", "Di giorno") }
                        QQC2.ComboBox {
                            id: box
                            Layout.fillWidth: true
                            model: side.choices
                            textRole: "name"
                            valueRole: "id"
                            enabled: kcm.busy.length === 0
                            // (one scrolls the page with the pointer over it: that chooses nothing)
                            wheelEnabled: false
                            currentIndex: side.choices.findIndex(theme => theme.id === side.current)
                            displayText: currentIndex < 0 ? root.t("Choose a theme", "Scegli un tema") : currentText
                            Accessible.name: side.modelData ? root.t("Theme at night", "Tema di notte") : root.t("Theme by day", "Tema di giorno")
                            onActivated: kcm.setThemeFor(side.modelData, currentValue)
                        }
                    }
                }
            }
        }

        // the accent colour
        Card {
            title: root.t("Accent colour", "Colore principale")
            subtitle: root.t("Selections, switches and links", "Selezioni, interruttori e link")
            Notice {
                visible: kcm.lostScheme.length > 0
                text: root.t("The colours in use, “%1”, are no longer installed: choose a theme first.", "I colori in uso, «%1», non sono più installati: scegli prima un tema.").arg(kcm.lostScheme)
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 10
                enabled: kcm.lostScheme.length === 0
                Source {
                    around: root
                    text: root.t("The theme's own", "Quello del tema")
                    note: root.t("It changes with the theme", "Cambia insieme al tema")
                    faded: kcm.lostScheme.length > 0
                    colour: kcm.lostScheme.length > 0 ? "#808080" : kcm.themeAccent
                    chosen: kcm.accentSource === "theme"
                    onClicked: if (!chosen) kcm.setAccent("theme")
                }
                Source {
                    around: root
                    text: root.t("From the wallpaper", "Dallo sfondo")
                    note: !kcm.wallpaper.kind ? root.t("The desktop is not answering", "La scrivania non risponde") : root.t("It changes with the wallpaper", "Cambia insieme allo sfondo")
                    enabled: kcm.wallpaper.kind ? true : false
                    faded: !enabled || kcm.lostScheme.length > 0
                    colour: chosen ? kcm.accent : kcm.wallpaper.kind === "colour" ? kcm.wallpaper.colour : drops.palette.length > 0 ? drops.dominant : "#808080"
                    chosen: kcm.accentSource === "wallpaper"
                    onClicked: if (!chosen) kcm.setAccent("wallpaper")
                    // (not from the picture shown: inside the program's window it never gives its colours)
                    Kirigami.ImageColors { id: drops; source: kcm.wallpaperTiny }
                }
            }
            Flow {
                Layout.fillWidth: true
                Layout.leftMargin: -4
                spacing: 8
                enabled: kcm.lostScheme.length === 0
                opacity: enabled ? 1 : 0.45
                Repeater {
                    model: root.colours
                    delegate: Swatch {
                        required property var modelData
                        text: modelData[1]
                        colour: modelData[0]
                        chosen: kcm.accentSource === "own" && Qt.colorEqual(kcm.accent, modelData[0])
                        onClicked: if (!chosen) kcm.setAccent("own", modelData[0])
                    }
                }
                Swatch {
                    text: root.t("A colour of your own…", "Un colore tuo…")
                    wheel: true
                    chosen: root.ownColour
                    colour: kcm.accent
                    onClicked: {
                        dialog.selectedColor = kcm.accent;
                        dialog.open();
                    }
                }
            }
        }

        // the themes
        Card {
            id: gallery
            readonly property int columns: Math.max(2, Math.floor(width / 200))
            readonly property int few: columns * 2
            property bool all: false
            // the one in use when the page opens first, then by name: the cards do not move while one tries them
            property string first
            Component.onCompleted: first = kcm.theme
            readonly property var sorted: [...kcm.themes.filter(theme => theme.id === first), ...kcm.themes.filter(theme => theme.id !== first)]
            // (the one in use is always there: in the last place, when another control or Plasma has changed it)
            readonly property var shown: {
                if (all || sorted.length <= few || sorted.slice(0, few).some(theme => theme.id === kcm.theme) || !root.themeOf(kcm.theme).id) {
                    return all ? sorted : sorted.slice(0, few);
                }
                return [...sorted.slice(0, few - 1), root.themeOf(kcm.theme)];
            }
            title: root.t("Themes", "Temi")
            subtitle: root.t("Colours, icons, frames and more in one go", "Colori, icone, cornici e altro in un colpo solo")

            Empty {
                visible: kcm.themes.length === 0
                icon: "preferences-desktop-theme-global-symbolic"
                text: root.t("No theme is installed", "Nessun tema installato")
                hint: root.t("You can get some with “Get or remove themes”, at the bottom.", "Puoi scaricarne con «Scarica o rimuovi temi», in fondo.")
            }
            Repeater {
                model: Math.ceil(gallery.shown.length / gallery.columns)
                delegate: ColumnLayout {
                    id: line
                    required property int index
                    readonly property var row: gallery.shown.slice(index * gallery.columns, (index + 1) * gallery.columns)
                    readonly property var open: row.find(theme => theme.id === root.opened) ?? null
                    Layout.fillWidth: true
                    spacing: 10
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10
                        Repeater {
                            model: gallery.columns
                            delegate: Choice {
                                around: root
                                id: card
                                required property int index
                                readonly property var theme: line.row[index] ?? null
                                // (an empty place keeps the others as wide)
                                opacity: theme ? 1 : 0
                                enabled: theme !== null
                                text: theme?.name ?? ""
                                note: theme && !theme.whole ? root.t("Broken or incomplete", "Rotto o incompleto") : ""
                                chosen: theme !== null && theme.id === kcm.theme
                                dimmed: theme !== null && !theme.whole
                                busy: kcm.busy === "theme" && root.opened === theme?.id
                                onClicked: {
                                    keyed = visualFocus;
                                    root.opened = root.opened === theme.id ? "" : theme.id;
                                    if (root.opened.length > 0) {
                                        root.reveal(card, details);
                                    }
                                    if (keyed && root.opened.length > 0) {
                                        Qt.callLater(() => details.takeFocus());
                                    }
                                }
                                Accessible.role: Accessible.Button
                                open: theme !== null && root.opened === theme.id
                                Accessible.description: [chosen ? root.t("In use", "In uso") : note, open ? root.t("Details open", "Dettagli aperti") : ""].filter(text => text.length > 0).join(", ")
                                property bool keyed
                                Connections {
                                    target: root
                                    function onCardWanted(id) {
                                        if (card.keyed && card.theme?.id === id) {
                                            card.keyed = false;
                                            card.forceActiveFocus(Qt.TabFocusReason);
                                        }
                                    }
                                }
                                Sketch { anchors.fill: parent; visible: picture.status !== Image.Ready; colours: card.theme?.colours ?? {} }
                                Kirigami.ShadowedImage {
                                    id: picture
                                    anchors.fill: parent
                                    radius: 8
                                    source: card.theme?.preview ?? ""
                                    // (near the size it is shown at: from much larger it would be all edges)
                                    sourceSize.width: Math.ceil(width * Screen.devicePixelRatio / 100) * 100
                                    asynchronous: true
                                    fillMode: Image.PreserveAspectCrop
                                    visible: status === Image.Ready
                                }
                            }
                        }
                    }
                    ThemeDetails {
                        id: details
                        visible: line.open !== null
                        page: root
                        theme: line.open ?? {}
                        onClosed: root.closeDetails()
                    }
                }
            }
            QQC2.Button {
                visible: gallery.sorted.length > gallery.few
                Layout.alignment: Qt.AlignHCenter
                flat: true
                icon.name: gallery.all ? "arrow-up-symbolic" : "arrow-down-symbolic"
                text: gallery.all ? root.t("Show fewer", "Mostrane meno") : root.t("Show all %1", "Mostrali tutti e %1").arg(gallery.sorted.length)
                onClicked: gallery.all = !gallery.all
            }
        }

        // the wallpaper
        Card {
            RowLayout {
                Layout.fillWidth: true
                spacing: 14
                Item {
                    implicitWidth: 128
                    implicitHeight: 72
                    Rectangle {
                        anchors.fill: parent
                        radius: 8
                        color: kcm.wallpaper.kind === "colour" ? kcm.wallpaper.colour : root.look.veil
                        border.color: root.look.veil
                        Kirigami.Icon {
                            visible: kcm.wallpaper.kind !== "colour" && walled.status !== Image.Ready
                            anchors.centerIn: parent
                            width: 26
                            height: 26
                            source: "preferences-desktop-wallpaper-symbolic"
                            isMask: true
                            color: root.look.hint
                        }
                    }
                    Kirigami.ShadowedImage {
                        id: walled
                        anchors.fill: parent
                        radius: 8
                        source: kcm.wallpaper.picture ?? ""
                        sourceSize.width: Math.ceil(width * Screen.devicePixelRatio)
                        asynchronous: true
                        fillMode: Image.PreserveAspectCrop
                        visible: status === Image.Ready
                    }
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 1
                    QQC2.Label { Layout.fillWidth: true; text: root.t("Wallpaper", "Sfondo"); font.weight: Font.DemiBold }
                    Hint {
                        font: Kirigami.Theme.defaultFont
                        wrapMode: Text.NoWrap
                        elide: Text.ElideMiddle
                        text: kcm.wallpaper.kind ? kcm.wallpaper.name ?? "" : root.t("The desktop is not answering", "La scrivania non risponde")
                    }
                }
                QQC2.Button { text: root.t("Change…", "Cambia…"); Accessible.name: root.t("Change the wallpaper", "Cambia lo sfondo"); onClicked: kcm.openPage("kcm_wallpaper") }
            }
        }

        // the rest, by name
        Card {
            title: root.t("One piece at a time", "Un pezzo alla volta")
            GridLayout {
                Layout.fillWidth: true
                columns: 2
                rowSpacing: 10
                columnSpacing: 10
                uniformCellWidths: true
                Piece { text: root.t("Colours", "Colori"); value: kcm.pieces.colours; glyph: "palette-symbolic"; tint: "#b8862b"; onClicked: kcm.openPage("kcm_colors") }
                Piece { text: root.t("Buttons and fields", "Pulsanti e campi"); value: kcm.pieces.style; glyph: "insert-button-symbolic"; tint: "#3f8fd9"; onClicked: kcm.openPage("kcm_style") }
                Piece { text: root.t("Icons", "Icone"); value: kcm.pieces.icons; glyph: "view-list-icons-symbolic"; tint: "#c2509a"; onClicked: kcm.openPage("kcm_icons") }
                Piece { text: root.t("Pointer", "Puntatore"); value: kcm.pieces.pointer; glyph: "input-mouse-symbolic"; tint: "#5a6b8c"; onClicked: kcm.openPage("kcm_cursortheme") }
                Piece { text: root.t("Typeface", "Carattere"); value: kcm.pieces.fonts; glyph: "preferences-desktop-font-symbolic"; tint: "#d9772f"; onClicked: kcm.openPage("kcm_fonts") }
                Piece { text: root.t("Window frames", "Cornici delle finestre"); value: kcm.pieces.frames; glyph: "window-symbolic"; tint: "#4a55c9"; onClicked: kcm.openPage("kcm_kwindecoration") }
                Piece { text: root.t("Panel style", "Stile del pannello"); value: kcm.pieces.panel; glyph: "preferences-desktop-plasma-theme-symbolic"; tint: "#6a5ad8"; onClicked: kcm.openPage("kcm_desktoptheme") }
                Piece { text: root.t("Start picture", "Schermata di avvio"); value: kcm.pieces.start || root.t("None", "Nessuna"); glyph: "system-run-symbolic"; tint: "#2f9e6a"; onClicked: kcm.openPage("kcm_splashscreen") }
            }
        }

        Card {
            GoRow {
                page: root
                symbol: "preferences-desktop-theme-global-symbolic"
                hint: root.t("Get themes from the internet, remove one, save yours", "Scaricare temi da internet, toglierne uno, salvare il tuo")
                text: root.t("Get or remove themes", "Scarica o rimuovi temi")
                onClicked: kcm.openPage("kcm_lookandfeel")
            }
        }
    }
}
