/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Settings NG, Default apps: the app for each use, large, and those one can choose, unfolded in place; and what opens any
// other kind of file. What is chosen acts at once; opening the page changes nothing, and no app is ever started here.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

NgPage {
    id: root

    // the use that is open; "": none
    property string opened
    readonly property var purposes: ({
        browser: { name: t("Browser", "Browser"), title: t("What opens web pages", "Con cosa si aprono le pagine web") },
        mail: { name: t("Mail", "Posta"), title: t("What writes your mail", "Con cosa si scrive la posta") },
        pictures: { name: t("Pictures", "Immagini"), title: t("What opens pictures", "Con cosa si aprono le immagini") },
        music: { name: t("Music", "Musica"), title: t("What plays music", "Con cosa si ascolta la musica") },
        video: { name: t("Video", "Video"), title: t("What plays videos", "Con cosa si guardano i video") },
        pdf: { name: t("PDF", "PDF"), title: t("What opens PDFs", "Con cosa si aprono i PDF") },
        text: { name: t("Text", "Testo"), title: t("What opens text files", "Con cosa si aprono i file di testo") },
        files: { name: t("Files", "File e cartelle"), title: t("What opens folders", "Con cosa si aprono le cartelle") },
        terminal: { name: t("Terminal", "Terminale"), title: t("Which terminal opens", "Quale terminale si apre") }
    })
    // (addresses have no extension to call them by)
    readonly property var words: ({ https: t("https pages", "le pagine https"), http: t("http pages", "le pagine http") })
    // "JPEG, PNG e altri 3"; negative: "JPEG o PNG"
    function listOf(labels, most, negative) {
        const names = labels.map(label => words[label] ?? label);
        const and = negative ? t(" or ", " o ") : t(" and ", " e ");
        // (one more is as long as its name)
        if (names.length > most + 1) {
            return names.slice(0, most).join(", ") + t(" and %1 more", " e altri %1").arg(names.length - most);
        }
        return names.length > 1 ? names.slice(0, -1).join(", ") + and + names[names.length - 1] : names.join("");
    }
    function noteOf(use) {
        const others = use.others ?? [];
        const kinds = others.reduce((all, other) => [...all, ...other.labels], []);
        // (one app may be there twice: for what could be brought back and for what could not)
        const apps = new Set(others.map(other => other.id)).size;
        return use.gone ? t("“%1” is gone", "«%1» non c'è più").arg(use.gone)
             : others.length === 0 ? ""
             : apps === 1 && kinds.length <= 2 ? t("Mixed: %1 with %2", "Misto: %1 con %2").arg(listOf(kinds, 2)).arg(others[0].name)
             : apps === 1 ? t("Mixed: also %1", "Misto: anche %1").arg(others[0].name)
                                   : t("Mixed: %1 other apps", "Misto: altre %1 app").arg(apps);
    }

    readonly property int gap: Kirigami.Units.largeSpacing
    readonly property int columns: width >= 540 ? 3 : 2
    readonly property int openedRow: opened.length > 0 ? Math.floor(kcm.uses.findIndex(use => use.id === opened) / columns) : -1

    // A card opens or closes: what is under the pointer stays there, though a panel above it goes away; then what was
    // opened is brought into view
    function toggle(card, id, byKeys) {
        const at = card.mapToItem(root, 0, 0).y;
        opened = opened === id ? "" : id;
        settling.card = card;
        settling.at = at;
        settling.byKeys = byKeys;
        settling.restart();
    }
    // the whole of it down to "bottom", as long as "top" stays in sight
    function reveal(top, bottom) {
        const view = flickable;
        const over = bottom.mapToItem(root, 0, bottom.height).y + Kirigami.Units.gridUnit - height;
        const room = top.mapToItem(root, 0, 0).y - Kirigami.Units.gridUnit;
        if (over > 0 && room > 0) {
            slide.to = Math.min(Math.max(0, view.contentHeight + view.bottomMargin - view.height), view.contentY + Math.min(over, room));
            slide.restart();
        }
    }
    Timer {
        id: settling
        property Item card
        property real at
        property bool byKeys
        interval: 0
        onTriggered: {
            const view = root.flickable;
            const last = Math.max(0, view.contentHeight + view.bottomMargin - view.height);
            view.contentY = Math.max(0, Math.min(last, view.contentY + card.mapToItem(root, 0, 0).y - at));
            const panel = root.opened.length > 0 ? rows.itemAt(root.openedRow)?.panel : null;
            if (panel) {
                root.reveal(card, panel);
                if (byKeys) {
                    panel.takeFocus();
                }
            }
        }
    }
    NumberAnimation { id: slide; target: root.flickable; property: "contentY"; duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic }

    // (what was changed elsewhere meanwhile)
    onVisibleChanged: if (visible) kcm.refresh()

    ColumnLayout {
        spacing: root.gap

        ColumnLayout {
            id: grid
            // (the card the keyboard is on: Tab goes to one, the arrows to the others)
            property int at: 0
            function go(to) {
                if (to >= 0 && to < kcm.uses.length) {
                    rows.itemAt(Math.floor(to / root.columns))?.cardAt(to % root.columns)?.forceActiveFocus(Qt.TabFocusReason);
                }
            }
            spacing: root.gap
            Repeater {
                id: rows
                model: Math.ceil(kcm.uses.length / root.columns)
                delegate: ColumnLayout {
                    id: line
                    required property int index
                    property alias panel: panel
                    function cardAt(column) {
                        return cards.itemAt(column);
                    }
                    spacing: root.gap
                    GridLayout {
                        // (a line more or less on a card, as after a choice: what is open below stays under the pointer)
                        property real was: 0
                        onHeightChanged: {
                            const view = root.flickable;
                            if (panel.visible && was > 0 && view.contentHeight + view.bottomMargin > view.height) {
                                view.contentY = Math.max(0, view.contentY + height - was);
                            }
                            was = height;
                        }
                        columns: root.columns
                        columnSpacing: root.gap
                        uniformCellWidths: true
                        Repeater {
                            id: cards
                            model: root.columns
                            delegate: UseCard {
                                id: card
                                required property int index
                                readonly property int place: line.index * root.columns + index
                                readonly property var use: kcm.uses[place] ?? {}
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                Layout.preferredWidth: 1
                                // (the empty place at the end of the last row)
                                opacity: place < kcm.uses.length ? 1 : 0
                                enabled: place < kcm.uses.length
                                page: root
                                purpose: root.purposes[use.id]?.name ?? ""
                                text: use.app?.name ?? root.t("No app", "Nessuna app")
                                symbol: use.app?.icon ?? "application-x-executable"
                                none: use.app === undefined
                                note: root.noteOf(use)
                                // (not where the one in use could not do it anyway)
                                notable: Boolean(use.gone) || (use.others ?? []).some(other => other.able)
                                open: root.opened.length > 0 && root.opened === use.id
                                activeFocusOnTab: grid.at === place
                                onActiveFocusChanged: if (activeFocus) grid.at = place
                                Keys.onRightPressed: grid.go(place + 1)
                                Keys.onLeftPressed: grid.go(place - 1)
                                Keys.onDownPressed: grid.go(place + root.columns)
                                Keys.onUpPressed: grid.go(place - root.columns)
                                Keys.onEscapePressed: if (open) root.toggle(card, use.id, false)
                                onClicked: root.toggle(card, use.id, visualFocus)
                            }
                        }
                    }
                    UsePanel {
                        id: panel
                        readonly property int column: kcm.uses.findIndex(use => use.id === root.opened) % root.columns
                        visible: root.openedRow === line.index
                        page: root
                        use: visible ? kcm.uses.find(use => use.id === root.opened) ?? {} : {}
                        title: root.purposes[use.id]?.title ?? ""
                        pointAt: {
                            const cell = (width - (root.columns - 1) * root.gap) / root.columns;
                            return column * (cell + root.gap) + cell / 2;
                        }
                        onClosed: {
                            const card = line.cardAt(column);
                            card.forceActiveFocus(Qt.TabFocusReason);
                            root.toggle(card, root.opened, false);
                        }
                    }
                }
            }
        }

        KindCard {
            id: kindCard
            page: root
            onAnswered: Qt.callLater(() => root.reveal(kindCard, kindCard))
        }

        Card {
            LinkRow {
                steady: true
                hint: root.t("Phone numbers, maps, calendars, archives", "Numeri di telefono, mappe, calendari, archivi")
                text: root.t("Advanced default apps", "App predefinite avanzate")
                onClicked: kcm.openPage("kcm_componentchooser")
            }
            Divider {}
            LinkRow {
                steady: true
                hint: root.t("All the kinds of file, one by one, with their extensions", "Tutti i tipi di file, uno per uno, con le loro estensioni")
                text: root.t("File associations", "Associazioni dei file")
                onClicked: kcm.openPage("kcm_filetypes")
            }
        }
    }
}
