/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The sign of what a corner does

import QtQuick
import org.kde.kirigami as Kirigami

Kirigami.Icon {
    property string action
    readonly property var drawn: ["none", "desktop", "lock", "search", "activities", "launcher", "overview", "grid"]
    implicitWidth: 18
    implicitHeight: 18
    isMask: true
    source: Qt.resolvedUrl("glyphs/" + (drawn.includes(action) ? action : ["all", "current", "class", "switch", "switch2"].includes(action) ? "overview" : "other") + ".svg")
}
