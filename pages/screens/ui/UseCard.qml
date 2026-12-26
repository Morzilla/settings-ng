/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// How the screens are used together, chosen by its picture. With more than two, or in a narrow window, "only one" is a single
// choice, and which one is chosen below it.

import QtQuick
import QtQuick.Layouts

Card {
    id: card
    required property var page
    readonly property var standing: page.standing
    readonly property bool gathered: standing.length > 2 || page.narrow
    readonly property string only: kcm.use.startsWith("only/") ? kcm.use.slice(5) : ""
    readonly property var hows: ["beside", "same", ...(gathered ? ["only"] : standing.map(one => "only/" + one.name))]
    property bool open

    title: page.t("How to use them", "Come usarli")

    GridLayout {
        columns: card.hows.length
        columnSpacing: 8
        uniformCellWidths: true
        Accessible.role: Accessible.Grouping
        Accessible.name: card.title
        Repeater {
            model: card.hows.length
            delegate: Choice {
                id: way
                required property int index
                readonly property string how: card.hows[index] ?? ""
                readonly property bool which: how === "only"
                // the one that is left on
                readonly property string stays: which ? card.only : how.slice(5)
                readonly property var its: stays ? card.page.screenOf(stays) : ({})
                around: card.page
                ratio: Math.min(0.46, 88 / Math.max(1, width))
                text: how === "beside" ? card.page.t("Side by side", "Affiancati") : how === "same" ? card.page.t("The same on all", "Uguali")
                    : its.internal ? card.page.t("Only the built-in", "Solo l'integrato")
                    : stays ? card.page.t("Only %1", "Solo %1").arg(its.plain ?? "") : card.page.t("Only one", "Solo uno")
                note: how === "beside" ? card.page.t("More room", "Più spazio") : how === "same" ? card.page.t("The same picture", "La stessa immagine")
                    : which && !stays ? card.page.t("Choose which", "Scegli quale")
                    // (what tells two of the same apart comes first, in a line of its own: the end of a long name would be cut)
                    : (its.apart ? its.apart + " · " : "") + (card.standing.length === 2 ? card.page.t("The other goes off", "L'altro si spegne") : card.page.t("The others go off", "Gli altri si spengono"))
                chosen: which ? card.only.length > 0 : kcm.use === how
                open: which && card.open
                Accessible.description: note + (open ? ". " + card.page.t("Open below", "Aperto qui sotto") : "")
                onClicked: {
                    if (which) {
                        card.open = !card.open;
                    } else if (!chosen) {
                        kcm.useAs(how);
                    }
                }
                UsePicture { anchors.fill: parent; page: card.page; how: way.which ? "only/" + (card.only || (card.standing.find(one => one.main) ?? card.standing[0])?.name) : way.how }
            }
        }
    }
    Chips {
        visible: card.gathered && card.open
        page: card.page
        name: card.page.t("Which one stays on", "Quale resta acceso")
        options: visible ? card.standing.map(one => ({ value: one.number, text: card.page.titleOf(one) })) : []
        value: card.only ? card.page.numberOf(card.only) : -1
        onPicked: value => kcm.useAs("only/" + card.standing.find(one => one.number === value).name)
    }
    Hint {
        visible: kcm.lidClosed && !card.page.its.internal && kcm.screens.some(one => one.internal && !one.on)
        text: card.page.t("The computer is closed: its own screen comes on when you open it.", "Il portatile è chiuso: il suo schermo si accende quando lo apri.")
    }
}
