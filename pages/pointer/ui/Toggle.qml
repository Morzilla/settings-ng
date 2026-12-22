/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A property of a kind of device that is on or off; not there if none of its devices has it

import QtQuick

SwitchRow {
    id: toggle
    required property var page
    required property string kind
    required property string property
    readonly property var its: kcm[kind]
    // the line about it, unless there is something else to say
    property string note
    visible: its.can[property] ?? false
    on: its.values[property] ?? false
    ring: true
    hint: its.mixed[property] ? page.t("Not the same on all of them", "Non è uguale su tutti") : note
    onToggled: on => kcm.set(kind, property, on)
    Connections {
        target: kcm
        function onSettle() {
            toggle.settle();
        }
    }
}
