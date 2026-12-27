/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The desktop that is picked: its name to change, and the button that takes it away, with where its windows would go

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Rectangle {
    id: panel
    required property NgPage page
    property var desktops: []
    property string picked
    readonly property int at: desktops.findIndex(one => one.id === picked)
    readonly property var its: desktops[at] ?? {}
    readonly property string name: its.name ?? ""
    // where KWin takes the windows: to the one that takes its place, or to the last left
    readonly property string heir: (desktops[at + 1] ?? desktops[at - 1])?.name ?? ""
    readonly property bool shownWhole: true
    signal removed(string id)
    signal closed(string id)

    function start() {
        forget();
        field.forceActiveFocus(Qt.TabFocusReason);
        field.selectAll();
    }
    // False: it was typed and not taken, and it is still there to try again
    function save() {
        // (what was typed is of the one it was typed for, which may be gone)
        const its = field.touched ? desktops.find(one => one.id === field.owner) : undefined;
        if (!its || field.text.trim() === its.name) {
            forget();
            return true;
        }
        field.touched = false;
        field.touched = !kcm.renameDesktop(its.id, field.text);
        return !field.touched;
    }
    // before going to another: a name that was not taken stays here, and one with it
    function leave() {
        if (save()) {
            return true;
        }
        field.forceActiveFocus();
        return false;
    }
    function forget() {
        field.touched = false;
        field.owner = picked;
        field.text = name;
        kcm.keepName();
    }
    // (going to the button that removes it is not a way to say the name is good)
    readonly property bool inside: field.activeFocus || remove.activeFocus
    onInsideChanged: if (!inside) Qt.callLater(gone)
    function gone() {
        if (!inside) {
            save();
        }
    }
    onPickedChanged: { save(); forget(); }
    onNameChanged: {
        // (KWin did not answer, and had taken it all the same: it is not one to try again, least of all after its undo)
        const typed = field.text.trim().replace(/\s+/g, " ");
        if (field.touched && field.owner === picked && (typed === name || typed.length === 0)) {
            forget();
        } else if (!field.touched) {
            field.text = name;
        }
    }

    visible: at >= 0
    implicitHeight: inner.implicitHeight + 24
    radius: 10
    color: page.look.controlColor
    border.color: page.look.veil

    GridLayout {
        id: inner
        anchors.fill: parent
        anchors.margins: 12
        columns: width < panel.page.line * 21 ? 1 : 2
        columnSpacing: 12
        rowSpacing: 6
        Hint { Layout.columnSpan: inner.columns; color: panel.page.look.hint; text: panel.page.t("Name of desktop %1", "Nome della scrivania %1").arg(panel.at + 1) }
        QQC2.TextField {
            id: field
            property string owner
            property bool touched
            Layout.fillWidth: true
            maximumLength: Math.max(60, panel.name.length) // (a longer one it has already is not cut)
            placeholderText: panel.page.t("KDE's own name", "Il nome di KDE")
            // (a light scheme's own colours for these are too close to each other)
            selectionColor: Qt.alpha(panel.page.look.accent, 0.3)
            selectedTextColor: panel.page.look.text
            Accessible.name: panel.page.t("Name of desktop %1", "Nome della scrivania %1").arg(panel.at + 1)
            onTextEdited: { touched = true; kcm.keepName(owner, text); }
            onAccepted: if (panel.save()) panel.closed(panel.its.id)
            Keys.onEscapePressed: { panel.forget(); panel.closed(panel.its.id); }
        }
        QQC2.Button {
            id: remove
            visible: panel.desktops.length > 1
            icon.name: "edit-delete-symbolic"
            text: panel.page.t("Remove this desktop", "Togli questa scrivania")
            Accessible.description: fate.text
            Keys.onReturnPressed: click()
            Keys.onEnterPressed: click()
            Keys.onEscapePressed: { panel.forget(); panel.closed(panel.its.id); }
            onClicked: { panel.forget(); panel.removed(panel.its.id); }
        }
        Hint {
            id: fate
            visible: panel.desktops.length > 1
            Layout.columnSpan: inner.columns
            horizontalAlignment: inner.columns === 1 ? Text.AlignLeft : Text.AlignRight
            color: panel.page.look.hint
            text: panel.page.t("If you remove it, its windows go to “%1”", "Se la togli, le sue finestre vanno su «%1»").arg(panel.heir)
            wrapMode: Text.NoWrap
            elide: Text.ElideRight
        }
    }
}
