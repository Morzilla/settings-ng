/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The colours of Settings NG's own pages, taken from the theme around an item. A page has one, "look" (see NgPage), and all
// that is on it uses that

import QtQuick
import org.kde.kirigami as Kirigami

QtObject {
    required property Item around

    readonly property color text: around.Kirigami.Theme.textColor
    readonly property color ground: around.Kirigami.Theme.backgroundColor
    readonly property bool dark: Kirigami.ColorUtils.brightnessForColor(ground) === Kirigami.ColorUtils.Dark
    // (the accent for text, edges and marks: a dark scheme's highlight is the ground of a selection, far too dark for them)
    readonly property color accent: dark ? around.Kirigami.Theme.activeTextColor : around.Kirigami.Theme.highlightColor
    readonly property color veil: dark ? Qt.rgba(1, 1, 1, 0.12) : Qt.rgba(0.27, 0.24, 0.59, 0.13)
    readonly property color cardColor: dark ? Qt.rgba(1, 1, 1, 0.07) : Qt.rgba(1, 1, 1, 0.34)
    readonly property color cardEdge: dark ? Qt.rgba(1, 1, 1, 0.10) : Qt.rgba(1, 1, 1, 0.55)
    readonly property color controlColor: dark ? Qt.rgba(1, 1, 1, 0.10) : Qt.rgba(1, 1, 1, 0.42)
    // secondary text (a page may ask for a darker one with a "hintPaleness" of its own)
    readonly property color hint: Kirigami.ColorUtils.linearInterpolation(text, ground, around.hintPaleness ?? (dark ? 0.12 : 0.18))
    readonly property color good: around.Kirigami.Theme.positiveTextColor
    readonly property color warning: around.Kirigami.Theme.neutralTextColor
    // (the schemes' red is too dark to read on a dark card)
    readonly property color bad: dark ? Kirigami.ColorUtils.linearInterpolation(around.Kirigami.Theme.negativeTextColor, "white", 0.5) : around.Kirigami.Theme.negativeTextColor
}
