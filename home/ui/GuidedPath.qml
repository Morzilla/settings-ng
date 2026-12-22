/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// What every guided path has: its texts in two languages, its colours, the step it is at. The pieces beside it
// (PathSteps, PathChoice, PathHint, PathCard) take them from here through their "page".

import QtQuick
import org.kde.kirigami as Kirigami
import org.kde.kcmutils as KCM

KCM.SimpleKCM {
    readonly property bool italian: Qt.locale().name.startsWith("it")
    function t(en, it) {
        return italian ? it : en;
    }

    readonly property bool dark: Kirigami.ColorUtils.brightnessForColor(Kirigami.Theme.backgroundColor) === Kirigami.ColorUtils.Dark
    // (the accent for text, edges and marks: a dark scheme's highlight is the ground of a selection, far too dark for them)
    readonly property color accent: dark ? Kirigami.Theme.activeTextColor : Kirigami.Theme.highlightColor
    // (on the accent; a theme's background can be see-through, and nothing would be read with it)
    readonly property color accentText: dark ? "#14202e" : "white"
    readonly property color veil: dark ? Qt.rgba(1, 1, 1, 0.12) : Qt.rgba(0.27, 0.24, 0.59, 0.13)
    readonly property color cardColor: dark ? Qt.rgba(1, 1, 1, 0.07) : Qt.rgba(1, 1, 1, 0.34)
    readonly property color cardEdge: dark ? Qt.rgba(1, 1, 1, 0.10) : Qt.rgba(1, 1, 1, 0.55)
    // (small text straight on the glass: any paler and it is lost in a light scheme)
    readonly property color hint: Kirigami.ColorUtils.linearInterpolation(Kirigami.Theme.textColor, Kirigami.Theme.backgroundColor, dark ? 0.12 : 0.08)
    readonly property color good: dark ? Qt.lighter(Kirigami.Theme.positiveTextColor, 1.6) : Kirigami.Theme.positiveTextColor
    readonly property bool wide: width > Kirigami.Units.gridUnit * 40

    property var steps: []
    property int step: 0
    property bool done: false // (the last step has been carried out)

    // The page shows something else: from its top, and with the keyboard there too (PathSteps), or it would stay on a
    // button that now does another thing, or is gone.
    signal arrived()
    function arrive() {
        flickable.contentY = 0;
        arrived();
    }
    onStepChanged: Qt.callLater(arrive)

    topPadding: Kirigami.Units.gridUnit * 1.2
    leftPadding: Kirigami.Units.gridUnit * 1.6
    rightPadding: Kirigami.Units.gridUnit * 1.6
    bottomPadding: Kirigami.Units.gridUnit
}
