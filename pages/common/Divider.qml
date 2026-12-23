/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The line between two rows of a card

import QtQuick
import QtQuick.Layouts

Rectangle {
    id: line
    Layout.fillWidth: true
    implicitHeight: 1
    color: look.veil
    Look { id: look; around: line }
}
