/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// One of a few things to choose among, whatever it looks like: "chosen" says how things are, and pressing it changes that only
// if something comes of it. The button's own "checkable" and "checked" are used, because it writes them over
// "Accessible.checked" as soon as somebody listens to the page.

import QtQuick
import QtQuick.Controls as QQC2

QQC2.AbstractButton {
    id: one
    property bool chosen
    // (it may look like the others and not be one of them)
    property bool choosable: true
    checkable: choosable
    checked: choosable && chosen
    Accessible.role: Accessible.RadioButton
    Accessible.name: text
    // (a screen reader may ask for the change instead of a click)
    Accessible.onToggleAction: click()
    // (a click turns "checked" by itself, and that is not for it to say)
    onClicked: checked = Qt.binding(() => choosable && chosen)
}
