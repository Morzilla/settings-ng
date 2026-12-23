/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The apps for something, one to choose: in one or two columns. The arrows go from one to the other, Space or Enter
// chooses; Tab goes past them.

import QtQuick
import QtQuick.Layouts

GridLayout {
    id: list
    required property NgPage page
    property string name
    // as NgApps gives them
    property var apps: []
    property bool locked
    // for one kind of file only: nothing to say about what each app opens
    property bool plain
    // the one in use only stands in for one that is gone: it can be chosen too
    property bool standsIn
    signal picked(string id)

    // (the one the keyboard is on)
    property Item holder
    readonly property int current: apps.findIndex(app => app.chosen)
    function takeFocus() {
        all.itemAt(Math.max(0, current))?.forceActiveFocus(Qt.TabFocusReason);
    }
    function noteOf(app) {
        const twins = apps.filter(other => other.name === app.name);
        const parts = [];
        if (twins.length > 1) {
            const alone = twins.filter(other => other.origin === app.origin).length === 1;
            parts.push(app.origin === "flatpak" && alone ? page.t("The one from Flatpak", "Quella installata con Flatpak")
                     : app.origin === "snap" && alone ? page.t("The one from Snap", "Quella installata con Snap")
                     : app.origin === "user" && alone ? page.t("The one installed only for you", "Quella installata solo per te")
                     : alone ? page.t("The one of the system", "Quella del sistema") : app.file.replace(/\.desktop$/, ""));
        }
        if (!plain && app.misses?.length > 0) {
            parts.push(app.opens.length === 0 ? page.t("Opens none of these", "Non apre nessuno di questi")
                     : app.opens.length <= app.misses.length ? page.t("Opens only %1", "Apre solo %1").arg(page.listOf(app.opens, 3))
                                                             : page.t("Does not open %1", "Non apre %1").arg(page.listOf(app.misses, 3, true)));
        }
        return parts.join(" · ");
    }

    Layout.fillWidth: true
    columns: width >= 480 && apps.length > 1 ? 2 : 1
    columnSpacing: 8
    rowSpacing: 8
    uniformCellWidths: true
    Accessible.role: Accessible.Grouping
    Accessible.name: name

    Repeater {
        id: all
        model: list.apps.length
        delegate: AppRow {
            id: row
            required property int index
            readonly property var app: list.apps[index] ?? {}
            function go(by) {
                all.itemAt(index + by)?.forceActiveFocus(Qt.TabFocusReason);
            }
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredWidth: 1
            page: list.page
            text: app.name ?? ""
            symbol: app.icon ?? ""
            chosen: app.chosen === true
            locked: list.locked
            note: app.name !== undefined ? list.noteOf(app) : ""
            activeFocusOnTab: list.holder ? list.holder === row : index === Math.max(0, list.current)
            onActiveFocusChanged: list.holder = activeFocus ? row : list.holder === row ? null : list.holder
            Keys.onRightPressed: go(1)
            Keys.onLeftPressed: go(-1)
            Keys.onDownPressed: go(list.columns)
            Keys.onUpPressed: go(-list.columns)
            onClicked: if (!chosen || list.standsIn) list.picked(app.id)
        }
    }
}
