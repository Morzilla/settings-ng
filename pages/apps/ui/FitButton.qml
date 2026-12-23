/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A button with the name of an app in it, which may be of any length: where it does not fit, fewer words

import QtQuick
import QtQuick.Controls as QQC2

QQC2.Button {
    id: button
    property string words
    property string fewer
    property real room
    readonly property bool fits: Math.ceil(full.advanceWidth) + leftPadding + rightPadding + 12 <= room

    text: fits ? words : fewer
    Accessible.name: words
    QQC2.ToolTip.text: words
    QQC2.ToolTip.visible: !fits && hovered
    Keys.onReturnPressed: click()
    Keys.onEnterPressed: click()
    TextMetrics { id: full; text: button.words; font: button.font }
}
