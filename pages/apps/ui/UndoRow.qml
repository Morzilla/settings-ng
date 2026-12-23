/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// What it was before the last change, and the button that brings it back. It keeps its place when there is nothing to undo.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

RowLayout {
    id: row
    required property NgPage page
    property bool can
    // the app that comes back and, if it comes back for these kinds only, their names
    property string app
    property string kinds
    readonly property string before: kinds.length > 0 ? page.t("%1 with %2", "%1 con %2").arg(kinds).arg(app) : app
    signal undone()
    // the keyboard was on the button, and there is nothing more to undo
    signal emptied()
    spacing: 10
    opacity: can ? 1 : 0
    Hint {
        Layout.fillWidth: true
        horizontalAlignment: Text.AlignRight
        visible: row.can
        wrapMode: Text.NoWrap
        elide: Text.ElideRight
        text: row.before.length > 0 ? row.page.t("Before: %1", "Prima: %1").arg(row.before) : ""
    }
    QQC2.Button {
        // (after a click of the mouse the focus is not "visual", though the keys are used from there on)
        property bool keyed
        function press() {
            keyed = true;
            click();
        }
        enabled: row.can
        icon.name: "edit-undo-symbolic"
        text: row.page.t("Undo", "Annulla")
        Accessible.ignored: !row.can
        Accessible.description: row.before.length > 0 ? (row.kinds.length > 0 ? row.page.t("Before: %1", "Prima: %1") : row.page.t("Back to %1", "Torna a %1")).arg(row.before) : ""
        Keys.onReturnPressed: press()
        Keys.onEnterPressed: press()
        Keys.onSpacePressed: event => { keyed = true; event.accepted = false; }
        onClicked: {
            const byKeys = visualFocus || keyed;
            keyed = false;
            row.undone();
            if (byKeys && !row.can) {
                row.emptied();
            }
        }
    }
}
