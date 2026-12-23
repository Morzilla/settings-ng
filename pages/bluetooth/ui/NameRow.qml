/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A name that can be changed: it turns into a field, in its place

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

RowLayout {
    id: row
    required property var page
    property string name
    property string hint
    property bool editing
    // the button that asks for the field, if it is elsewhere: this row is there only for the field, then
    property Item asker
    signal saved(string name)

    function edit() {
        field.text = name;
        editing = true;
        field.forceActiveFocus();
        field.selectAll();
    }
    function end(keep) {
        if (keep && field.text.trim() !== name) {
            saved(field.text.trim());
        }
        editing = false;
        (asker ?? change).forceActiveFocus(Qt.TabFocusReason);
    }

    visible: editing || !asker
    Layout.fillWidth: true
    implicitHeight: 40
    spacing: 8

    ColumnLayout {
        visible: !row.editing
        Layout.fillWidth: true
        spacing: 1
        QQC2.Label { Layout.fillWidth: true; text: row.name; textFormat: Text.PlainText; elide: Text.ElideRight }
        Hint { text: row.hint }
    }
    QQC2.Button {
        id: change
        visible: !row.editing
        text: row.page.t("Rename", "Cambia nome")
        Accessible.description: row.name
        onClicked: row.edit()
    }
    QQC2.TextField {
        id: field
        visible: row.editing
        Layout.fillWidth: true
        Layout.maximumWidth: Kirigami.Units.gridUnit * 20
        maximumLength: Math.max(60, row.name.length) // (a longer one it has already is not cut)
        placeholderText: row.page.t("Its own name", "Il suo nome di fabbrica")
        Accessible.name: row.hint
        onAccepted: row.end(true)
        Keys.onEscapePressed: row.end(false)
    }
    QQC2.Button { visible: row.editing; text: row.page.t("Save", "Salva"); onClicked: row.end(true) }
    QQC2.Button { visible: row.editing; flat: true; text: row.page.t("Cancel", "Annulla"); onClicked: row.end(false) }
    Item { visible: row.editing; Layout.fillWidth: true; Layout.preferredWidth: 0 }
}
