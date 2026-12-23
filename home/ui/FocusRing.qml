/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The line around what the keyboard is on

import QtQuick

Rectangle {
    id: ring
    required property bool shown
    property real around: 0 // (the corners of what it goes around)
    property real gap: 2
    anchors.fill: parent
    anchors.margins: -gap - 2
    visible: shown
    radius: around + gap + 2
    color: "transparent"
    border.width: 2
    border.color: look.dark ? look.accent : Qt.alpha(look.text, 0.75)
    Look { id: look; around: ring }
}
