/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Settings NG, Screens: where they stand and how they are used together, then the chosen one, and the rest folded.
// What is chosen acts at once; what may leave one without a picture asks "is it all right?" and goes back by itself.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

NgPage {
    id: root

    // (what the home's sliders are painted with)
    readonly property HomeLook paint: HomeLook { around: root }
    readonly property bool narrow: width < Kirigami.Units.gridUnit * 36
    readonly property var its: screenOf(kcm.chosen)
    readonly property bool several: kcm.screens.length > 1
    // (nothing glides into place while the page opens)
    property bool settled
    Timer { running: kcm.state === "ready"; interval: 400; onTriggered: root.settled = true }

    // from the left to the right, as they stood when they were last side by side
    property var order: []
    readonly property var beside: kcm.screens.filter(one => one.on && !one.copyOf).sort((one, other) => one.x - other.x || one.y - other.y).map(one => one.name)
    onBesideChanged: if (beside.length > 1) order = beside
    readonly property var standing: {
        const place = one => order.includes(one.name) ? order.indexOf(one.name) : 100 + one.number;
        return [...kcm.screens].sort((one, other) => place(one) - place(other));
    }

    function screenOf(name) {
        return kcm.screens.find(one => one.name === name) ?? {};
    }
    function numberOf(name) {
        return screenOf(name).number ?? 0;
    }
    function titleOf(one) {
        if (!one.name) {
            return "";
        }
        return nameOf(one) + (one.twin ? " (" + apartOf(one) + ")" : "");
    }
    function nameOf(one) {
        if (one.internal) {
            return t("Built-in screen", "Schermo integrato");
        }
        const inches = one.inches > 0 ? t("%1-inch", "%1 pollici").arg(one.inches) : "";
        return one.brand ? one.brand + (inches ? " " + inches : one.model ? " " + one.model : "") : inches ? t("%1-inch screen", "Schermo da %1 pollici").arg(one.inches) : t("External screen", "Schermo esterno");
    }
    // what tells it from another of the same name
    function apartOf(one) {
        return !one.twinModel && one.model && !nameOf(one).includes(one.model) ? one.model : one.plug ? one.plug + (one.plugNumber > 0 ? " " + one.plugNumber : "") : (one.name ?? "");
    }
    function factsOf(one) {
        const title = titleOf(one);
        return [one.model && !one.internal && !title.includes(one.model) ? one.model : "", one.plug && !title.includes("(" + one.plug) ? one.plug : ""].filter(part => part).join(" · ");
    }
    function stateOf(one) {
        return !one.on ? (one.internal && kcm.lidClosed ? t("Closed", "Chiuso") : t("Off", "Spento")) : one.copyOf ? t("Shows the same as %1", "Mostra lo stesso di %1").arg(numberOf(one.copyOf))
            : one.main ? t("The main one", "Il principale") : t("On", "Acceso");
    }

    // what appears over the page does not push it: what one was looking at stays there
    header: Ask {
        page: root
        property real before
        onHeightChanged: {
            const by = height - before;
            before = height;
            if (root.flickable) {
                const last = Math.max(0, root.flickable.contentHeight + root.flickable.bottomMargin - root.flickable.height);
                root.flickable.contentY = Math.max(0, Math.min(last, root.flickable.contentY + by));
            }
        }
    }
    footer: UndoBar { page: root }

    ColumnLayout {
        spacing: Kirigami.Units.largeSpacing

        Card {
            visible: kcm.state !== "ready"
            Empty {
                busy: kcm.state === "loading"
                icon: "video-display-symbolic"
                text: kcm.state === "loading" ? root.t("Looking at your screens…", "Guardo i tuoi schermi…") : kcm.state === "none" ? root.t("No screen is found", "Non si trova nessuno schermo")
                                                                                                          : root.t("The screens do not answer", "Gli schermi non rispondono")
                hint: kcm.state === "broken" ? root.t("It may take a moment after the computer wakes up.", "Può volerci un momento dopo che il computer si è risvegliato.") : ""
                QQC2.Button {
                    visible: kcm.state === "broken"
                    text: root.t("Try again", "Riprova")
                    onClicked: kcm.retry()
                }
            }
        }

        Card {
            visible: kcm.state === "ready"
            title: root.several ? root.t("Your screens", "I tuoi schermi") : root.t("Your screen", "Il tuo schermo")
            spacing: 12
            corner: QQC2.Button {
                visible: root.several
                icon.name: "view-visible-symbolic"
                text: root.t("Show the numbers", "Mostra i numeri")
                Accessible.description: root.t("Each screen shows its number for a few seconds", "Ogni schermo mostra il suo numero per qualche secondo")
                Keys.onReturnPressed: click()
                Keys.onEnterPressed: click()
                onClicked: kcm.identify()
            }
            Desk { id: desk; page: root }
            Hint {
                visible: root.several
                horizontalAlignment: Text.AlignHCenter
                text: desk.withKeys && desk.shown.length > 1 ? root.t("Shift and the arrows move this screen, Enter chooses it.", "Maiusc e le frecce spostano questo schermo, Invio lo sceglie.")
                    : desk.shown.length > 1
                      ? root.t("Drag them as they are on your desk: the pointer goes from one to the other where they touch.", "Trascinali come sono sulla scrivania: il puntatore passa da uno all'altro dove si toccano.")
                      : root.t("Only the screens with a desktop of their own are drawn here.", "Qui vedi solo gli schermi che hanno un desktop loro.")
            }
            GridLayout {
                // (all of them are drawn above, with their names: there is nothing to add)
                visible: root.several && (desk.shown.length < kcm.screens.length || desk.nameless)
                columns: root.narrow ? Math.min(2, kcm.screens.length) : Math.min(3, kcm.screens.length)
                columnSpacing: 8
                rowSpacing: 8
                uniformCellWidths: true
                Repeater {
                    model: kcm.screens.length
                    delegate: ScreenTab {
                        required property int index
                        page: root
                        its: kcm.screens[index] ?? {}
                    }
                }
            }
            Hint {
                visible: !root.several
                horizontalAlignment: Text.AlignHCenter
                text: root.t("Plug in another one, and here you choose how to use them together.", "Se ne colleghi un altro, qui scegli come usarli insieme.")
            }
            Notice {
                visible: kcm.lost.length > 0
                icon: "network-disconnect-symbolic"
                tint: root.look.accent
                text: root.t("The screen you were looking at was unplugged.", "Lo schermo che stavi guardando è stato scollegato.")
                QQC2.Button {
                    text: root.t("All right", "Va bene")
                    Keys.onReturnPressed: click()
                    Keys.onEnterPressed: click()
                    onClicked: kcm.choose(kcm.chosen)
                }
            }
        }

        UseCard { visible: kcm.state === "ready" && root.several; page: root }
        ScreenCard { visible: kcm.state === "ready"; page: root }
        MoreCard { visible: kcm.state === "ready"; page: root }
    }
}
