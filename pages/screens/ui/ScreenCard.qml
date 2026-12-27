/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The chosen screen: whether it is used, how large things are on it, how many dots, which way up, how smooth

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Card {
    id: card
    required property var page
    readonly property var its: page.its
    readonly property var can: its.can ?? {}
    readonly property bool several: kcm.screens.length > 1
    readonly property bool on: its.on ?? false
    readonly property bool hdr: (can.hdr ?? false) && (its.hdr ?? false)
    readonly property bool copy: (its.copyOf ?? "").length > 0
    readonly property bool last: on && kcm.screens.filter(one => one.on).length < 2
    readonly property var size: its.sizes?.[its.size] ?? {}
    readonly property var best: its.sizes?.find(one => one.best)
    // (the sizes of the same shape as the screen's own come first; the others leave black bands)
    readonly property var alike: (its.sizes ?? []).filter(one => !best || one.shape === best.shape && one.shape.length > 0 || one.best || one.index === its.size)
    readonly property var unlike: (its.sizes ?? []).filter(one => !alike.includes(one))
    property bool sizesOpen
    property bool unlikeOpen
    property bool otherOpen
    readonly property var usual: [100, 125, 150, 175, 200]

    function sizeText(one) {
        return one.width ? one.width + " × " + one.height : "";
    }
    // the resolutions with the same width and height are told apart by nothing: there are none
    function chipsOf(sizes) {
        return sizes.map(one => ({ value: one.index, text: sizeText(one), spoken: one.width + page.t(" by ", " per ") + one.height + (one.best ? ", " + page.t("recommended", "consigliata") : "") }));
    }
    function smooth(hertz) {
        return hertz < 49 ? page.t("Jerky", "A scatti") : hertz < 59 ? page.t("A little jerky", "Un po' a scatti") : hertz < 70 ? page.t("Normal", "Normale")
            : hertz < 98 ? page.t("Smoother", "Più fluido") : hertz < 140 ? page.t("Very smooth", "Molto fluido") : page.t("Smoothest", "Fluidissimo");
    }
    // (59.94 and 60 are the same for the eye: only one of them is offered, unless the other is the one in use)
    readonly property var paces: {
        const all = (its.rates ?? []).map((hertz, index) => ({ hertz: hertz, index: index }));
        return all.filter(one => one.index === its.rate || !all.some(other => Math.round(other.hertz) === Math.round(one.hertz) && (other.hertz > one.hertz || other.hertz === one.hertz && other.index < one.index)));
    }
    // (the others are not for the eye: a film of 59.94 pictures a second, a television that takes only one of them)
    readonly property var nearly: (its.rates ?? []).map((hertz, index) => ({ hertz: hertz, index: index })).filter(one => !paces.some(other => other.index === one.index))
    property bool nearlyOpen
    function hertzText(hertz) {
        const twins = paces.filter(one => Math.round(one.hertz) === Math.round(hertz)).length > 1;
        return twins ? hertzWhole(hertz) : Number(hertz).toLocaleString(Qt.locale(), "f", 0) + " Hz";
    }
    // (as many figures as it takes to tell it from the others)
    function hertzWhole(hertz) {
        const close = (its.rates ?? []).some(other => other !== hertz && Math.abs(other - hertz) <= 0.01);
        return Number(hertz).toLocaleString(Qt.locale(), "f", close ? 3 : 2) + " Hz";
    }

    // (how smooth it is, if there is nothing to choose)
    readonly property string pace: paces.length === 1 ? ", " + hertzText(paces[0].hertz) : ""

    onItsChanged: if ((its.name ?? "") !== shown) { shown = its.name ?? ""; sizesOpen = false; unlikeOpen = false; otherOpen = false; nearlyOpen = false; turning.open = false; }
    property string shown

    title: page.titleOf(its)
    subtitle: [page.factsOf(its), several && its.main ? page.t("main screen", "principale") : ""].filter(part => part).join(" · ")
    spacing: 16

    Light { visible: card.on; page: card.page }
    GoRow {
        visible: card.on
        page: card.page
        symbol: "weather-clear-night-symbolic"
        hint: card.several ? card.page.t("Warmer colours in the evening, on every screen", "Colori più caldi la sera, su tutti gli schermi") : card.page.t("Warmer colours in the evening, to rest the eyes", "Colori più caldi la sera, per riposare gli occhi")
        text: card.page.t("Night light", "Luce notturna")
        onClicked: kcm.openPage("kcm_ngnight")
    }
    Notice {
        visible: card.on && card.copy
        icon: "edit-copy-symbolic"
        tint: card.page.look.accent
        text: card.page.t("It shows the same picture as %1.", "Mostra la stessa immagine di %1.").arg(card.page.titleOf(card.page.screenOf(card.its.copyOf ?? "")))
        QQC2.Button {
            text: card.page.t("Give it its own desktop", "Dagli un desktop suo")
            Keys.onReturnPressed: click()
            Keys.onEnterPressed: click()
            onClicked: kcm.set(card.its.name, "copyOf", "")
        }
    }

    // how large
    ColumnLayout {
        visible: card.on && !card.copy
        spacing: 8
        ColumnLayout {
            spacing: 1
            QQC2.Label { Layout.fillWidth: true; text: card.page.t("Size of texts and windows", "Dimensione di testi e finestre") }
            Hint { text: card.page.t("The larger things are, the fewer fit.", "Più le cose sono grandi, meno ce ne stanno.") }
        }
        GridLayout {
            id: scales
            Layout.fillWidth: true
            columns: card.page.narrow ? 3 : 6
            columnSpacing: 8
            rowSpacing: 8
            uniformCellWidths: true
            Accessible.role: Accessible.Grouping
            Accessible.name: card.page.t("Size of texts and windows", "Dimensione di testi e finestre")
            Repeater {
                model: 5
                delegate: Choice {
                    required property int index
                    readonly property int per: card.usual[index]
                    around: card.page
                    ratio: card.page.narrow ? 0.5 : 0.72
                    text: per + "%"
                    note: [card.page.t("Small", "Piccole"), card.page.t("Medium", "Comode"), card.page.t("Large", "Grandi"), card.page.t("Larger", "Più grandi"), card.page.t("Largest", "Enormi")][index]
                    chosen: card.its.scale === per
                    onClicked: {
                        anySize.forget();
                        if (!chosen) {
                            kcm.set(card.its.name, "scale", per);
                        }
                    }
                    SizeSample { anchors.fill: parent; dark: card.page.look.dark; size: parent.parent.parent.per ?? 100 }
                }
            }
            Choice {
                id: other
                readonly property bool own: !card.usual.includes(card.its.scale ?? 100)
                around: card.page
                ratio: card.page.narrow ? 0.5 : 0.72
                text: own ? card.its.scale + "%" : card.page.t("Another", "Un'altra")
                note: own ? card.page.t("Your own", "La tua") : card.page.t("You choose", "Scegli tu")
                chosen: own
                open: card.otherOpen
                Accessible.description: note + ". " + (open ? card.page.t("Open below", "Aperto qui sotto") : "")
                onClicked: card.otherOpen = !card.otherOpen
                SizeSample { anchors.fill: parent; visible: other.own; dark: card.page.look.dark; size: card.its.scale ?? 100 }
                Kirigami.Icon { visible: !other.own; anchors.centerIn: parent; width: 26; height: 26; source: "adjustlevels"; fallback: "configure-symbolic"; isMask: true; color: card.page.look.hint }
            }
        }
        RowLayout {
            visible: card.otherOpen
            spacing: 12
            ThickSlider {
                id: anySize
                objectName: "anySize"
                property int asked: -1
                // (another screen may be chosen before it is done)
                property string whom
                page: card.page
                name: card.page.t("Another size", "Un'altra misura")
                whose: card.page.t("it changes when you let go", "cambia quando lasci")
                glyph: "zoom-in-symbolic"
                from: 50
                to: 300
                steps: true
                percent: asked >= 0 && whom === card.its.name ? asked : card.its.scale ?? 100
                onMoved: percent => { whom = card.its.name; asked = percent; if (!dragging) calm.restart(); }
                onDraggingChanged: if (!dragging && asked >= 0) calm.restart()
                // (one has chosen otherwise before it was asked for)
                function forget() {
                    if (whom === card.its.name) {
                        calm.stop();
                        asked = -1;
                    }
                }
                Timer {
                    id: calm
                    interval: 500
                    onTriggered: {
                        if (anySize.asked >= 0 && !anySize.dragging) {
                            kcm.set(anySize.whom, "scale", anySize.asked);
                            anySize.asked = -1;
                        }
                    }
                }
            }
            // (to the last per cent, or written)
            QQC2.SpinBox {
                Layout.alignment: Qt.AlignBottom
                from: 50
                to: 300
                editable: true
                value: anySize.percent
                textFromValue: value => value + "%"
                valueFromText: text => parseInt(text) || anySize.percent
                Accessible.name: card.page.t("Another size, per cent", "Un'altra misura, per cento")
                onValueModified: { anySize.whom = card.its.name; anySize.asked = value; calm.restart(); }
            }
        }
        Hint {
            // (a window of the settings, and most dialogs, want about as much)
            visible: Math.min(card.its.width ?? 9999, card.its.height ?? 9999) < 600
            color: card.page.look.warning
            text: card.page.t("Little fits on this screen with things this large: some windows may not fit whole.", "Con le cose così grandi su questo schermo ci sta poco: qualche finestra potrebbe non entrarci tutta.")
        }
    }

    // how many dots
    ColumnLayout {
        // (the two that are closed stay close to each other)
        Layout.topMargin: -4
        Layout.bottomMargin: -8
        visible: card.on && (card.its.sizes ?? []).length > 0
        spacing: 8
        Fold {
            page: card.page
            text: card.page.t("Resolution: %1", "Risoluzione: %1").arg(card.sizeText(card.size) + card.pace)
            hint: !card.best ? "" : card.size.best ? card.page.t("The recommended one: the sharpest on this screen", "È quella consigliata: la più nitida su questo schermo")
                                                   : card.page.t("The recommended one is %1", "Quella consigliata è %1").arg(card.sizeText(card.best))
            open: card.sizesOpen
            visible: card.its.sizes?.length > 1
            onToggledOpen: open => card.sizesOpen = open
        }
        QQC2.Label { visible: card.its.sizes?.length === 1; text: card.page.t("Resolution: %1, the only one it has", "Risoluzione: %1, l'unica che ha").arg(card.sizeText(card.size) + card.pace); Layout.fillWidth: true; wrapMode: Text.Wrap }
        RowLayout {
            visible: card.best !== undefined && !card.size.best
            QQC2.Button {
                text: card.page.t("Go to the recommended one", "Torna a quella consigliata")
                Keys.onReturnPressed: click()
                Keys.onEnterPressed: click()
                onClicked: kcm.set(card.its.name, "size", card.best.index)
            }
        }
        Chips {
            visible: card.sizesOpen && card.its.sizes?.length > 1
            page: card.page
            titled: false
            name: card.page.t("Resolution", "Risoluzione")
            options: visible ? card.chipsOf(card.alike) : []
            value: card.its.size ?? 0
            note: card.page.t("To have things larger, change their size above: they stay sharp. A lower resolution makes them blurred.", "Per avere le cose più grandi cambia la dimensione qui sopra: restano nitide. Con una risoluzione più bassa si sfocano.")
            onPicked: value => kcm.set(card.its.name, "size", value)
        }
        Fold {
            visible: card.sizesOpen && card.unlike.length > 0
            page: card.page
            text: card.page.t("Of another shape", "Di un'altra forma")
            hint: card.unlike.length === 1 ? card.page.t("One, with black bands at the sides", "Una, con le bande nere ai lati") : card.page.t("%1, with black bands at the sides", "%1, con le bande nere ai lati").arg(card.unlike.length)
            open: card.unlikeOpen
            onToggledOpen: open => card.unlikeOpen = open
        }
        Chips {
            visible: card.sizesOpen && card.unlikeOpen && card.unlike.length > 0
            page: card.page
            titled: false
            name: card.page.t("Resolution of another shape", "Risoluzione di un'altra forma")
            options: visible ? card.chipsOf(card.unlike) : []
            value: card.its.size ?? 0
            onPicked: value => kcm.set(card.its.name, "size", value)
        }
    }

    Turning { id: turning; Layout.topMargin: -8; Layout.bottomMargin: -4; visible: card.on; page: card.page }

    Chips {
        visible: card.on && card.paces.length > 1
        page: card.page
        name: card.page.t("Smoothness", "Fluidità")
        options: card.paces.map(one => ({ value: one.index, text: card.smooth(one.hertz) + " · " + card.hertzText(one.hertz), spoken: card.smooth(one.hertz) + ", " + card.hertzText(one.hertz) }))
        value: card.its.rate ?? 0
        note: card.its.internal ? card.page.t("How many times a second the picture is drawn again. More is easier on the eyes, and uses the battery a little more.", "Quante volte al secondo si ridisegna l'immagine. Di più riposa gli occhi, e consuma un po' di batteria in più.")
                                : card.page.t("How many times a second the picture is drawn again. More is easier on the eyes, and uses a little more power.", "Quante volte al secondo si ridisegna l'immagine. Di più riposa gli occhi, e consuma un po' di più.")
        onPicked: value => kcm.set(card.its.name, "rate", value)
    }
    Fold {
        Layout.topMargin: card.paces.length > 1 ? -8 : -4
        Layout.bottomMargin: -4
        visible: card.on && card.nearly.length > 0
        page: card.page
        text: card.page.t("Nearly the same smoothness", "Fluidità quasi uguali")
        hint: card.page.t("%1: for films, or a television that wants it so", "%1: per i film, o per un televisore che la vuole così").arg(card.nearly.map(one => card.hertzWhole(one.hertz)).join(", "))
        open: card.nearlyOpen
        onToggledOpen: open => card.nearlyOpen = open
    }
    Chips {
        visible: card.on && card.nearlyOpen && card.nearly.length > 0
        page: card.page
        titled: false
        name: card.page.t("Nearly the same smoothness", "Fluidità quasi uguali")
        options: visible ? card.nearly.map(one => ({ value: one.index, text: card.hertzWhole(one.hertz) })) : []
        value: card.its.rate ?? 0
        onPicked: value => kcm.set(card.its.name, "rate", value)
    }

    SwitchRow {
        ring: true
        visible: card.on && (card.can.hdr ?? false)
        text: card.page.t("Brighter lights and richer colours (HDR)", "Luci più vive e colori più ricchi (HDR)")
        hint: card.page.t("For films and games made for it; the rest looks as usual.", "Per i film e i giochi che lo usano; il resto si vede come sempre.")
        on: card.hdr
        onToggled: on => kcm.set(card.its.name, "hdr", on)
    }
    LinkRow {
        visible: card.on && card.hdr && card.its.hdrSource !== 1
        hint: card.page.t("How bright the brightest lights are, tried by eye", "Quanto sono forti le luci più forti, provate a occhio")
        text: card.page.t("Adjust HDR…", "Regola l'HDR…")
        onClicked: kcm.startHdrCalibrator(card.its.name)
    }
    SwitchRow {
        ring: true
        visible: card.on && !(card.can.hdr ?? false) && (card.can.edr ?? false)
        text: card.page.t("Brighter lights in films (EDR)", "Luci più vive nei film (EDR)")
        hint: card.page.t("This screen has no HDR, but can come close to it. It uses more battery meanwhile.", "Questo schermo non ha l'HDR, ma può avvicinarsi. Intanto consuma più batteria.")
        on: card.its.edr === 1
        onToggled: on => kcm.set(card.its.name, "edr", on ? 1 : 0)
    }

    // its part among the others
    RowLayout {
        visible: card.several && card.on && !card.copy && !(card.its.main ?? false)
        spacing: 12
        ColumnLayout {
            spacing: 1
            QQC2.Label { text: card.page.t("Main screen", "Schermo principale"); Layout.fillWidth: true; wrapMode: Text.Wrap }
            Hint { text: card.page.t("The one with the panel; new windows usually open there.", "Quello con il pannello; di solito le finestre nuove si aprono lì.") }
        }
        QQC2.Button {
            text: card.page.t("Make it the main one", "Rendilo principale")
            Keys.onReturnPressed: click()
            Keys.onEnterPressed: click()
            onClicked: kcm.set(card.its.name, "main", true)
        }
    }
    SwitchRow {
        ring: true
        visible: card.several
        text: card.page.t("Use this screen", "Usa questo schermo")
        hint: card.its.internal && kcm.lidClosed ? card.page.t("The computer is closed: it comes on when you open it.", "Il portatile è chiuso: si accende quando lo apri.")
            : card.last ? card.page.t("It is the only one on: to turn it off, turn on another one first.", "È l'unico acceso: per spegnerlo, accendine prima un altro.")
            : card.on && !(card.can.off ?? true) ? card.page.t("This one cannot be turned off from here.", "Questo non si può spegnere da qui.")
            : card.on ? "" : card.page.t("It is off: nothing of the desktop is on it.", "È spento: sopra non c'è niente del desktop.")
        on: card.on
        switchEnabled: !(card.on && (card.last || !(card.can.off ?? true)))
        onToggled: on => kcm.set(card.its.name, "on", on)
    }
}
