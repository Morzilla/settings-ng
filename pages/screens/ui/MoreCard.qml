/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// "For those who need more": what a screen seldom needs, closed until asked for

import QtCore
import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Dialogs
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Card {
    id: card
    required property var page
    readonly property var its: page.its
    readonly property var can: its.can ?? {}
    readonly property bool on: its.on ?? false
    readonly property bool hdr: (can.hdr ?? false) && (its.hdr ?? false)
    property bool open
    readonly property var working: kcm.screens.filter(one => one.on)
    readonly property bool any: on && [can.overscan, can.range, can.icc, can.builtIn, can.hdrIcc, can.ddc && !hdr, can.abm, can.vrr, can.sharpness, depths, vivid, sources.length > 0, beside].some(one => one)
    // whose picture it can show instead of its own
    readonly property var sources: (its.copies ?? []).length > 0 ? [] : kcm.screens.filter(one => one.on && one.name !== its.name && one.copyOf.length === 0)
    readonly property bool beside: on && !its.copyOf && kcm.screens.filter(one => one.on && one.copyOf.length === 0).length > 1
    readonly property bool depths: (can.bits ?? false) && (its.bitsOptions ?? []).length > 2
    readonly property int source: (hdr ? its.hdrSource : its.source) ?? 0
    readonly property string profile: (hdr ? its.hdrIcc : its.icc) ?? ""
    readonly property bool vivid: hdr || source !== 0

    function setSource(value) {
        // (a file is asked for first: a profile that is not there does nothing)
        if (value === 1 && profile.length === 0) {
            choose();
        } else {
            kcm.set(its.name, hdr ? "hdrSource" : "source", value);
        }
    }

    // (one takes one's time to choose: the page may show another screen by then, or HDR may be on)
    function choose() {
        picker.whom = its.name;
        picker.uuid = its.uuid;
        picker.wide = hdr;
        picker.open();
    }

    component Title: QQC2.Label { Layout.fillWidth: true; Layout.topMargin: 4; font.weight: Font.DemiBold; wrapMode: Text.Wrap }

    FileDialog {
        id: picker
        // whose profile it is, and which of its two
        property string whom
        property string uuid
        property bool wide
        // (another one may be on that plug now)
        readonly property bool there: kcm.screens.some(one => one.name === whom && one.uuid === uuid)
        onThereChanged: if (!there) close()
        title: card.page.t("Choose a colour profile", "Scegli un profilo colore")
        currentFolder: StandardPaths.standardLocations(StandardPaths.HomeLocation)[0]
        nameFilters: [card.page.t("Colour profiles (*.icc *.icm)", "Profili colore (*.icc *.icm)")]
        onAccepted: {
            if (!there) {
                return;
            }
            kcm.set(whom, wide ? "hdrIcc" : "icc", decodeURIComponent(selectedFile.toString().replace(/^file:\/\//, "")));
            kcm.set(whom, wide ? "hdrSource" : "source", 1);
        }
    }

    spacing: 14

    Fold {
        page: card.page
        title: true
        text: card.page.t("For those who need more", "Per chi ha bisogno di altro")
        hint: card.page.t("Colours, games, televisions, older programs, exact places, touch and tablets", "Colori, giochi, televisori, programmi più vecchi, posizioni esatte, tocco e tavolette")
        open: card.open
        onToggledOpen: open => card.open = open
    }

    // the chosen screen
    Later {
        shown: card.open && card.any
        sourceComponent: ColumnLayout {
            spacing: 16
            Title { visible: kcm.screens.length > 1; text: card.page.titleOf(card.its) }

            SwitchRow {
                ring: true
                visible: (card.can.ddc ?? false) && !card.hdr
                text: card.page.t("The computer sets the brightness", "La luminosità la regola il computer")
                hint: card.page.t("Through the cable (DDC/CI). Turn it off if the screen flickers or comes on slowly: then you use its own buttons.", "Attraverso il cavo (DDC/CI). Spegnilo se lo schermo lampeggia o si accende con fatica: allora userai i suoi tasti.")
                on: card.its.ddc ?? false
                onToggled: on => kcm.set(card.its.name, "ddc", on)
            }
            Chips {
                visible: ((card.hdr ? card.can.hdrIcc : card.can.icc) ?? false) || (card.can.builtIn ?? false)
                page: card.page
                name: card.page.t("Colour profile", "Profilo colore")
                options: [
                    { value: 0, text: card.page.t("None", "Nessuno"), hidden: card.hdr },
                    { value: 2, text: card.page.t("The screen's own", "Quello dello schermo"), hidden: !(card.can.builtIn ?? false) },
                    { value: 1, text: card.page.t("From a file", "Da un file"), hidden: !((card.hdr ? card.can.hdrIcc : card.can.icc) ?? false) },
                ].filter(one => !one.hidden)
                value: card.source
                note: card.source === 2 ? card.page.t("What the maker wrote in the screen: it is not always right. If colours matter to you, have it measured.", "Quello scritto dal costruttore nello schermo: non sempre è giusto. Se i colori ti servono precisi, fallo misurare.")
                                        : card.page.t("It tells the computer how this screen shows colours.", "Dice al computer come mostra i colori questo schermo.")
                onPicked: value => card.setSource(value)
            }
            LinkRow {
                visible: card.source === 1 && ((card.hdr ? card.can.hdrIcc : card.can.icc) ?? false)
                hint: card.profile.length > 0 ? card.profile : card.page.t("No file chosen", "Nessun file scelto")
                text: card.page.t("Change file…", "Cambia file…")
                onClicked: card.choose()
            }
            Chips {
                visible: card.can.icc ?? false
                page: card.page
                name: card.page.t("Precision of the colours", "Precisione dei colori")
                options: [{ value: 0, text: card.page.t("Good", "Buona") }, { value: 1, text: card.page.t("The greatest", "Massima") }]
                value: card.its.power ?? 0
                note: card.page.t("The greatest asks more of the graphics card, and may slow it down.", "La massima fa lavorare di più la scheda grafica, e può rallentarla.")
                onPicked: value => kcm.set(card.its.name, "power", value)
            }
            Chips {
                visible: card.depths
                page: card.page
                name: card.page.t("Shades of colour", "Sfumature di colore")
                options: (card.its.bitsOptions ?? []).map(bits => ({ value: bits, text: bits === 0 ? card.page.t("Automatic (%1 bit)", "Automatico (%1 bit)").arg(card.its.bitsAuto) : bits + " bit" }))
                value: card.its.bits ?? 0
                note: card.its.bitsLimit > 0 && card.its.bits === 0 ? card.page.t("Connected through a dock: automatic stays at %1 bits, which gives less trouble.", "È collegato con una base: in automatico resta a %1 bit, che danno meno problemi.").arg(card.its.bitsLimit)
                                                                    : card.page.t("Leave it automatic; fewer help if the screen goes black or flickers.", "Lascia automatico; di meno aiuta se lo schermo diventa nero o lampeggia.")
                onPicked: value => kcm.set(card.its.name, "bits", value)
            }
            ColumnLayout {
                visible: card.vivid
                spacing: 6
                Amount {
                    objectName: "gamut"
                    page: card.page
                    name: card.page.t("Livelier ordinary colours", "Colori normali più vivi")
                    glyph: "color-management-symbolic"
                    setting: "gamut"
                    now: card.its.gamut ?? 0
                }
                Hint { text: card.page.t("At zero they are as they were made.", "A zero sono come sono stati fatti.") }
            }
            ColumnLayout {
                visible: card.can.sharpness ?? false
                spacing: 6
                Amount {
                    objectName: "sharpness"
                    page: card.page
                    name: card.page.t("More sharpness", "Nitidezza in più")
                    glyph: "zoom-in-symbolic"
                    setting: "sharpness"
                    now: card.its.sharpness ?? 0
                }
                Hint { text: card.page.t("At zero the picture is as usual.", "A zero l'immagine è com'è di solito.") }
            }
            Chips {
                visible: card.can.vrr ?? false
                page: card.page
                name: card.page.t("Smoother games (adaptive sync)", "Giochi più fluidi (sincronia adattiva)")
                options: [
                    { value: 2, text: card.page.t("When it helps", "Quando serve") },
                    { value: 1, text: card.page.t("Always", "Sempre") },
                    { value: 0, text: card.page.t("Never", "Mai") },
                ]
                value: card.its.vrr ?? 0
                note: card.page.t("If the screen flickers, choose Never.", "Se lo schermo tremola, scegli Mai.")
                onPicked: value => kcm.set(card.its.name, "vrr", value)
            }
            Chips {
                visible: card.can.range ?? false
                page: card.page
                name: card.page.t("Blacks and whites", "Neri e bianchi")
                options: [{ value: 0, text: card.page.t("Automatic", "Automatico") }, { value: 1, text: card.page.t("Full", "Pieni") }, { value: 2, text: card.page.t("Limited", "Ridotti") }]
                value: card.its.range ?? 0
                note: card.page.t("For televisions (RGB range): if the blacks are grey or the details in the dark are lost, try the others.", "Per i televisori (gamma RGB): se i neri sono grigi o nel buio si perdono i dettagli, prova gli altri.")
                onPicked: value => kcm.set(card.its.name, "range", value)
            }
            RowLayout {
                visible: card.can.overscan ?? false
                spacing: 12
                ColumnLayout {
                    spacing: 1
                    QQC2.Label { Layout.fillWidth: true; text: card.page.t("Edge left empty", "Bordo lasciato vuoto"); wrapMode: Text.Wrap }
                    Hint { text: card.page.t("For televisions that cut the edges of the picture (overscan).", "Per i televisori che tagliano i bordi dell'immagine (overscan).") }
                }
                QQC2.SpinBox {
                    id: edge
                    from: 0
                    to: 100
                    value: card.its.overscan ?? 0
                    textFromValue: value => value + "%"
                    valueFromText: text => parseInt(text) || 0
                    editable: true
                    Accessible.name: card.page.t("Edge left empty, per cent", "Bordo lasciato vuoto, per cento")
                    onValueModified: kcm.set(card.its.name, "overscan", value)
                }
            }
            Chips {
                visible: (card.can.abm ?? false) && card.its.power === 0
                page: card.page
                name: card.page.t("Dim the lamp to save battery", "Abbassa la luce per risparmiare batteria")
                options: [0, 1, 2, 3, 4].map(level => ({ value: level, text: level === 0 ? card.page.t("No", "No") : level === 1 ? card.page.t("A little", "Poco") : level === 4 ? card.page.t("A lot", "Molto") : String(level),
                                                          spoken: level === 0 ? card.page.t("No", "No") : card.page.t("Level %1 of 4", "Livello %1 di 4").arg(level) }))
                value: card.its.abm ?? 0
                note: card.page.t("The lamp behind the screen gives less light and the colours make up for it, a little less true.", "La lampada dietro lo schermo fa meno luce e i colori compensano, un po' meno fedeli.")
                onPicked: value => kcm.set(card.its.name, "abm", value)
            }
            Chips {
                // ("the same on all" above goes by the main one: here one says which shows which)
                visible: card.sources.length > 0
                page: card.page
                name: card.page.t("Shows", "Mostra")
                options: [{ value: 0, text: card.page.t("A desktop of its own", "Un desktop suo") }].concat(card.sources.map(one => ({ value: one.number, text: card.page.t("The same as %1", "Lo stesso di %1").arg(one.number), spoken: card.page.t("The same as %1", "Lo stesso di %1").arg(card.page.titleOf(one)) })))
                value: card.its.copyOf ? card.page.numberOf(card.its.copyOf) : 0
                onPicked: value => kcm.set(card.its.name, "copyOf", value === 0 ? "" : kcm.screens.find(one => one.number === value).name)
            }
            GridLayout {
                id: spot
                function go(x, y) {
                    // (where it can be: they always touch)
                    kcm.place(card.its.name, kcm.landing(card.its.name, x, y, 0));
                }
                visible: card.beside
                columns: card.page.narrow ? 1 : 2
                columnSpacing: 12
                rowSpacing: 8
                ColumnLayout {
                    spacing: 1
                    QQC2.Label { Layout.fillWidth: true; text: card.page.t("Exact place", "Posizione esatta"); wrapMode: Text.Wrap }
                    Hint { text: card.page.t("In dots, from the left and from the top. The screens always touch: where one would come off, it stays on the side of the other.", "In punti, da sinistra e dall'alto. Gli schermi si toccano sempre: dove uno si staccherebbe, resta sul fianco dell'altro.") }
                }
                RowLayout {
                    Layout.fillWidth: false
                    spacing: 8
                    QQC2.SpinBox {
                        from: -99999
                        to: 99999
                        editable: true
                        value: card.its.x ?? 0
                        textFromValue: value => String(value)
                        valueFromText: text => parseInt(text) || 0
                        Accessible.name: card.page.t("Exact place, from the left", "Posizione esatta, da sinistra")
                        onValueModified: spot.go(value, card.its.y)
                    }
                    QQC2.SpinBox {
                        from: -99999
                        to: 99999
                        editable: true
                        value: card.its.y ?? 0
                        textFromValue: value => String(value)
                        valueFromText: text => parseInt(text) || 0
                        Accessible.name: card.page.t("Exact place, from the top", "Posizione esatta, dall'alto")
                        onValueModified: spot.go(card.its.x, value)
                    }
                }
            }
        }
    }

    // every screen
    Later {
        shown: card.open
        sourceComponent: ColumnLayout {
            spacing: 14
            Divider { visible: card.any }
            Title { visible: card.any; text: card.page.t("For every screen", "Per tutti gli schermi") }

            ColumnLayout {
                visible: card.working.length > 2
                spacing: 6
                QQC2.Label { Layout.fillWidth: true; text: card.page.t("Order of importance", "Ordine di importanza") }
                Hint { text: card.page.t("If the first is missing, the panel goes to the second.", "Se manca il primo, il pannello va sul secondo.") }
                Repeater {
                    model: card.working.length
                    delegate: RowLayout {
                        id: row
                        required property int index
                        readonly property var one: card.working[index] ?? {}
                        spacing: 8
                        Badge { number: row.one.number ?? 0 }
                        QQC2.Label { Layout.fillWidth: true; text: card.page.titleOf(row.one); textFormat: Text.PlainText; elide: Text.ElideRight }
                        QQC2.ToolButton {
                            icon.name: "arrow-up-symbolic"
                            enabled: row.index > 0
                            Accessible.name: card.page.t("Move %1 up", "Sposta su %1").arg(card.page.titleOf(row.one))
                            onClicked: kcm.order(row.one.name, -1)
                        }
                        QQC2.ToolButton {
                            icon.name: "arrow-down-symbolic"
                            enabled: row.index < card.working.length - 1
                            Accessible.name: card.page.t("Move %1 down", "Sposta giù %1").arg(card.page.titleOf(row.one))
                            onClicked: kcm.order(row.one.name, 1)
                        }
                    }
                }
            }
            SwitchRow {
                ring: true
                text: card.page.t("Fastest answer in full screen", "Risposta più pronta a schermo intero")
                hint: card.page.t("For games: the picture may break into strips for an instant (tearing).", "Per i giochi: per un attimo l'immagine può spezzarsi in strisce (tearing).")
                on: kcm.tearing
                onToggled: on => kcm.tearing = on
            }
            Chips {
                page: card.page
                name: card.page.t("Older programs (X11) on large sizes", "Programmi più vecchi (X11) con le cose ingrandite")
                options: [{ value: 1, text: card.page.t("They grow by themselves", "Si ingrandiscono da soli") }, { value: 0, text: card.page.t("The system enlarges them", "Li ingrandisce il sistema") }]
                value: kcm.xwaylandScales ? 1 : 0
                note: kcm.xwaylandScales ? card.page.t("Sharp; the few that cannot do it stay small.", "Nitidi; i pochi che non lo sanno fare restano piccoli.") : card.page.t("All of the right size, a little blurred.", "Tutti della misura giusta, un po' sfocati.")
                onPicked: value => kcm.xwaylandScales = value === 1
            }
            GoRow {
                page: card.page
                symbol: "input-touchscreen-symbolic"
                hint: card.page.t("Which screen answers to the fingers", "Quale schermo risponde alle dita")
                text: card.page.t("Touch screen", "Schermo a tocco")
                onClicked: kcm.openPage("kcm_touchscreen")
            }
            GoRow {
                page: card.page
                symbol: "input-tablet-symbolic"
                hint: card.page.t("Which screen a drawing tablet is on, and its pen", "Su quale schermo sta la tavoletta grafica, e la sua penna")
                text: card.page.t("Drawing tablet", "Tavoletta grafica")
                onClicked: kcm.openPage("kcm_tablet")
            }
        }
    }
}
