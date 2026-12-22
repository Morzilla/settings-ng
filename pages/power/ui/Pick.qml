/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A choice from a short list: its name, the list, and a line below when there is something to know

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

GridLayout {
    id: pick
    required property NgPage page
    property bool stacked
    property string name
    // the name for who does not see the card it is in
    property string spoken: name
    property int value
    // { value, text }
    property var options: []
    property bool locked
    property alias note: words.text
    signal picked(int value)

    Layout.fillWidth: true
    columns: stacked ? 1 : 2
    columnSpacing: 12
    rowSpacing: 4

    QQC2.Label {
        Layout.fillWidth: true
        text: pick.name
        wrapMode: Text.Wrap
    }
    QQC2.ComboBox {
        id: box
        Layout.fillWidth: pick.stacked
        Layout.preferredWidth: pick.stacked ? -1 : 220
        model: pick.options
        textRole: "text"
        valueRole: "value"
        enabled: !pick.locked
        // (one scrolls the page with the pointer over it: that chooses nothing)
        wheelEnabled: false
        currentIndex: pick.options.findIndex(option => option.value === pick.value)
        Accessible.name: pick.spoken
        Accessible.description: note.text
        onActivated: index => {
            pick.picked(pick.options[index].value);
            // (what is shown is what is set, also when it could not be written)
            currentIndex = Qt.binding(() => pick.options.findIndex(option => option.value === pick.value));
        }
    }
    Hint {
        id: words
        visible: text.length > 0
        Layout.columnSpan: pick.columns
    }
    Hint {
        id: note
        visible: pick.locked
        Layout.columnSpan: pick.columns
        text: pick.locked ? pick.page.t("Set by who manages this computer", "Fissato da chi gestisce questo computer") : pick.note
    }
}
