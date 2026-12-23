/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// What a card opens: the apps that can do it, what opens with something else, and where to get more

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Rectangle {
    id: panel
    required property NgPage page
    property var use: ({})
    property string title
    // the middle of the card it belongs to
    property real pointAt
    signal closed()

    readonly property var made: (use.apps ?? []).filter(app => app.made)
    readonly property var rest: (use.apps ?? []).filter(app => !app.made)
    // (none is made for it: then all of them)
    readonly property bool split: made.length > 0 && rest.length > 0
    readonly property var others: use.others ?? []
    readonly property var strays: others.filter(other => other.able)
    // (those the one in use cannot open, or may not)
    readonly property var fixtures: others.filter(other => !other.able)
    readonly property string appName: use.app?.name ?? ""
    readonly property string useId: use.id ?? ""
    property bool wide
    // (the one in use is never out of sight)
    readonly property bool restChosen: rest.some(app => app.chosen)
    onRestChosenChanged: if (restChosen) wide = true
    onUseIdChanged: wide = restChosen

    function t(en, it) {
        return page.t(en, it);
    }
    function takeFocus() {
        (list.apps.length > 0 ? list : more).takeFocus();
    }

    Layout.fillWidth: true
    implicitHeight: inner.implicitHeight + 32
    radius: 14
    color: look.cardColor
    border.color: look.cardEdge
    Accessible.role: Accessible.Grouping
    Accessible.name: title
    Keys.onEscapePressed: closed()

    Look { id: look; around: panel }
    Tones { id: tones; around: panel.page }

    // (from the card to what it opened)
    Rectangle {
        x: panel.pointAt - width / 2
        y: -height / 2
        width: 34
        height: 4
        radius: 2
        color: tones.edge
    }

    ColumnLayout {
        id: inner
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12
        RowLayout {
            spacing: 12
            QQC2.Label { Layout.fillWidth: !back.can; text: panel.title; font.weight: Font.DemiBold; wrapMode: Text.Wrap }
            UndoRow {
                id: back
                Layout.fillWidth: can
                page: panel.page
                can: panel.use.canUndo === true
                app: panel.use.undo ?? ""
                kinds: panel.page.listOf(panel.use.undoKinds ?? [], 2)
                onUndone: kcm.undo(panel.useId)
                onEmptied: panel.takeFocus()
            }
        }
        Hint {
            visible: panel.use.locked === true
            text: panel.t("Set by who manages this computer", "Fissato da chi gestisce questo computer")
        }
        RowLayout {
            visible: Boolean(panel.use.gone)
            spacing: 12
            Hint {
                font: Kirigami.Theme.defaultFont
                text: panel.t("The app you had chosen, “%1”, is not installed any more.", "L'app che avevi scelto, «%1», non è più installata.").arg(panel.use.gone ?? "")
                      + (panel.use.standsIn ? panel.t(" For now %1 is used.", " Per ora si usa %1.").arg(panel.appName) : "")
            }
            FitButton {
                visible: panel.use.standsIn === true && panel.use.locked !== true
                room: inner.width * 0.5
                words: panel.t("Keep %1", "Tieni %1").arg(panel.appName)
                fewer: panel.t("Keep it", "Tienila")
                onClicked: kcm.choose(panel.useId, panel.use.app.id)
            }
        }
        Empty {
            visible: (panel.use.apps ?? []).length === 0
            Layout.topMargin: 0
            Layout.bottomMargin: 4
            icon: "application-x-executable-symbolic"
            text: panel.t("No app on this computer can do it", "Nessuna app di questo computer sa farlo")
            hint: panel.t("Once you install one, it appears here.", "Quando ne installi una, compare qui.")
        }
        AppList {
            id: list
            visible: apps.length > 0
            page: panel.page
            name: panel.title
            locked: panel.use.locked === true
            standsIn: panel.use.standsIn === true
            apps: panel.split ? panel.made : panel.use.apps ?? []
            onPicked: id => kcm.choose(panel.useId, id)
        }
        Trouble { page: panel.page; place: panel.useId }

        // what goes its own way: first what can be brought back, with the button that does
        GridLayout {
            visible: panel.strays.length > 0
            columns: over.beside ? 2 : 1
            columnSpacing: 12
            rowSpacing: 8
            Strays { panel: panel; others: panel.strays }
            FitButton {
                id: over
                readonly property var kinds: panel.strays.reduce((all, other) => [...all, ...other.labels], [])
                readonly property string which: kinds.length <= 2 ? panel.page.listOf(kinds, 2) : panel.t("these", "questi")
                readonly property bool beside: implicitWidth <= inner.width * 0.45
                visible: panel.use.locked !== true
                room: inner.width
                words: panel.t("Use %1 for %2 too", "Usa %1 anche per %2").arg(panel.appName).arg(which)
                fewer: panel.t("Use it for %1 too", "Usala anche per %1").arg(which)
                onClicked: kcm.choose(panel.useId, panel.use.app.id, true)
            }
        }
        Strays { visible: panel.fixtures.length > 0; panel: panel; others: panel.fixtures }
        Hint {
            visible: (panel.use.orphans ?? []).length > 0
            text: panel.t("No app opens %1.", "Nessuna app apre %1.").arg(panel.page.listOf(panel.use.orphans ?? [], 5, true))
        }
        Hint {
            visible: panel.useId === "terminal"
            text: panel.t("Programs that are already open may go on with the old one until you open them again.", "I programmi già aperti potrebbero usare ancora quello vecchio finché non li riapri.")
        }

        // apps made for something else
        ColumnLayout {
            visible: panel.split
            spacing: 10
            Kirigami.LinkButton {
                id: unfold
                activeFocusOnTab: true
                horizontalAlignment: Text.AlignLeft
                text: panel.wide ? panel.t("Hide the other apps", "Nascondi le altre app")
                                 : panel.rest.length === 1 ? panel.t("Another app can do it too", "Un'altra app sa farlo") : panel.t("%1 other apps can do it too", "Altre %1 app sanno farlo").arg(panel.rest.length)
                Accessible.name: text
                onClicked: panel.wide = !panel.wide
            }
            AppList {
                visible: panel.wide
                page: panel.page
                name: panel.t("Other apps", "Altre app")
                locked: panel.use.locked === true
                standsIn: panel.use.standsIn === true
                apps: panel.rest
                onPicked: id => kcm.choose(panel.useId, id)
            }
        }
        LinkRow {
            id: more
            function takeFocus() {
                nextItemInFocusChain(true)?.forceActiveFocus(Qt.TabFocusReason);
            }
            visible: kcm.store.length > 0 && panel.use.locked !== true
            steady: true
            hint: panel.use.app ? panel.t("Looking for another one?", "Ne cerchi un'altra?") : panel.t("You can get one.", "Puoi trovarne una.")
            text: panel.t("Look in %1", "Cerca in %1").arg(kcm.store)
            onClicked: kcm.openStore(panel.useId)
        }
    }
}
