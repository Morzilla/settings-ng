/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The colours of the home, beside those of every page (Look): its panels carry a little of the light behind them, and what
// is on has the program's blue and violet

import QtQuick
import org.kde.kirigami as Kirigami

Look {
    // (small words lie straight on the glass here: 4.5:1 at least, measured, takes more than the hint of the other pages)
    readonly property color ink: dark ? Kirigami.ColorUtils.linearInterpolation(text, "white", 0.65) : Qt.darker(text, 1.6)
    readonly property color soft: dark ? Kirigami.ColorUtils.linearInterpolation(text, "white", 0.15) : Qt.darker(text, 1.05)
    readonly property color link: dark ? Kirigami.ColorUtils.linearInterpolation(accent, "white", 0.3) : Qt.darker(accent, 1.35)
    readonly property color panel: dark ? Qt.rgba(1, 1, 1, 0.055) : Qt.rgba(1, 1, 1, 0.30)
    readonly property color edge: dark ? Qt.rgba(1, 1, 1, 0.12) : Qt.rgba(1, 1, 1, 0.62)
    readonly property color line: dark ? Qt.rgba(1, 1, 1, 0.10) : Qt.rgba(0.16, 0.31, 0.51, 0.15)
    readonly property color track: dark ? Qt.rgba(1, 1, 1, 0.15) : Qt.rgba(0.16, 0.31, 0.51, 0.20)
    readonly property color hover: dark ? Qt.rgba(1, 1, 1, 0.10) : Qt.rgba(1, 1, 1, 0.42)
    // what lies over the page, and is read by itself
    readonly property color sheet: dark ? Qt.rgba(0.145, 0.165, 0.225, 0.97) : Qt.rgba(0.905, 0.930, 0.975, 0.97)
    // the panel of the computer, from one side to the other
    readonly property color heroFrom: dark ? Qt.rgba(0.47, 0.65, 0.88, 0.17) : Qt.rgba(1, 1, 1, 0.50)
    readonly property color heroTo: dark ? Qt.rgba(0.59, 0.51, 0.84, 0.13) : Qt.rgba(0.93, 0.92, 1, 0.34)
    // what is on, or chosen
    readonly property color litFrom: dark ? Qt.rgba(0.30, 0.54, 0.83, 0.34) : Qt.rgba(0.357, 0.604, 0.871, 0.34)
    readonly property color litTo: dark ? Qt.rgba(0.47, 0.39, 0.76, 0.34) : Qt.rgba(0.549, 0.471, 0.812, 0.32)
    readonly property color litEdge: dark ? Qt.rgba(0.63, 0.73, 0.94, 0.30) : Qt.rgba(0.31, 0.47, 0.78, 0.34)
    readonly property color solidFrom: "#5b9ade"
    readonly property color solidTo: "#8c78cf"
    readonly property color knob: dark ? Qt.rgba(0.894, 0.925, 1, 0.88) : Qt.rgba(0.933, 0.953, 1, 0.88)
    readonly property color knobInk: "#33437a"
    // the button that puts something right
    readonly property color goFrom: dark ? Qt.rgba(0.26, 0.49, 0.77, 0.68) : Qt.rgba(0.357, 0.604, 0.871, 0.66)
    readonly property color goTo: dark ? Qt.rgba(0.48, 0.39, 0.77, 0.68) : Qt.rgba(0.549, 0.471, 0.812, 0.60)
    readonly property color goEdge: dark ? Qt.rgba(0.67, 0.76, 0.96, 0.38) : Qt.rgba(0.31, 0.43, 0.75, 0.45)
    // (a thing that is off has a glyph without a colour)
    readonly property color off: dark ? Qt.rgba(1, 1, 1, 0.13) : Qt.rgba(0.27, 0.37, 0.51, 0.62)
    readonly property color well: dark ? "#4cc08a" : "#2f9e6a"
    readonly property color amber: dark ? "#f0a35e" : "#c26a1c"
    // the lines under a title: smaller than it, and still easy to read
    readonly property font small: Qt.font({ family: Kirigami.Theme.defaultFont.family, pointSize: Kirigami.Theme.defaultFont.pointSize * 0.94 })
}
