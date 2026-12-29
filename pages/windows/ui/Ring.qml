/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Where the keyboard is: a ring around a thing, not to be taken for the edge of the chosen one

import QtQuick

Rectangle {
    required property color ink
    anchors.fill: parent
    anchors.margins: -3
    radius: (parent?.radius ?? 0) + 3
    color: "transparent"
    border.width: 1
    border.color: Qt.alpha(ink, 0.7)
}
