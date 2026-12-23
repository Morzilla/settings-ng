/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The coloured square with a glyph that stands for a thing; not "lit": the thing is off

import QtQuick
import org.kde.kirigami as Kirigami

Rectangle {
    id: tile
    property string icon
    property color tint: "#3f8fd9"
    property bool lit: true
    property int size: 38
    implicitWidth: size
    implicitHeight: size
    radius: Math.round(size * 0.29)
    color: lit ? tint : look.veil
    Look { id: look; around: tile }
    Kirigami.Icon {
        anchors.centerIn: parent
        width: Math.round(tile.size * 0.55)
        height: width
        source: tile.icon
        isMask: true
        color: tile.lit ? "white" : look.hint
    }
}
