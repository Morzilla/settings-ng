/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The four corrections of the colours, to choose by eye: the same five colours as each of them shows them. Out of the way
// until one asks for them, or a correction is on

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import QtQuick.Shapes
import org.kde.kirigami as Kirigami
import "colours.mjs" as Colours

ColumnLayout {
    id: kinds
    required property var page
    readonly property bool on: kcm.values.colours ?? false
    property bool opened
    readonly property bool shown: on || opened || kcm.question.what === "colours"
    readonly property int kind: kcm.values.kind ?? 0
    readonly property real strength: kcm.values.strength ?? 1
    readonly property bool still: !on && (kcm.cannot.colours !== undefined || (kcm.question.what ?? "").length > 0) || kcm.cannot.kind !== undefined
    // red, orange, green, blue, purple: the ones that are mixed up most
    readonly property var wedges: [[0.84, 0.18, 0.16], [0.93, 0.60, 0.13], [0.30, 0.62, 0.22], [0.16, 0.42, 0.85], [0.58, 0.27, 0.70]]
    readonly property var names: [
        { text: page.t("Red", "Il rosso"), note: "Protanopia" },
        { text: page.t("Green", "Il verde"), note: "Deuteranopia" },
        { text: page.t("Blue and yellow", "Il blu e il giallo"), note: "Tritanopia" },
        { text: page.t("Only greys", "Solo grigi"), note: page.t("Without colours", "Senza colori") },
    ]

    Layout.fillWidth: true
    spacing: 8
    QQC2.Button {
        visible: !kinds.shown
        Layout.minimumHeight: 36
        text: kinds.page.t("Choose the colours", "Scegli i colori")
        onClicked: {
            const reason = visualFocus ? Qt.TabFocusReason : Qt.OtherFocusReason;
            kinds.opened = true;
            Qt.callLater(() => all.itemAt(kinds.kind)?.forceActiveFocus(reason));
        }
    }
    QQC2.Label {
        visible: kinds.shown
        Layout.fillWidth: true
        text: kinds.page.t("Which colour is hard for you? Choose the picture where the five slices are easiest to tell apart.", "Quale colore vedi male? Scegli la figura in cui distingui meglio i cinque spicchi.")
        wrapMode: Text.Wrap
    }
    GridLayout {
        id: grid
        visible: kinds.shown
        Layout.fillWidth: true
        columns: kinds.page.narrow ? 2 : 4
        columnSpacing: 8
        rowSpacing: 8
        uniformCellWidths: true
        Accessible.role: Accessible.Grouping
        Accessible.name: kinds.page.t("Which colour is hard for you", "Quale colore vedi male")
        Repeater {
            id: all
            model: kinds.names
            Choice {
                id: choice
                required property int index
                required property var modelData
                around: kinds.page
                text: modelData.text
                note: modelData.note
                chosen: kinds.on && index === kinds.kind
                enabled: !kinds.still
                dimmed: kinds.still
                // (as large as it takes to tell the colours, no more)
                ratio: Math.min(0.62, 104 / Math.max(1, width - 12))
                step: by => all.itemAt(index + by)?.forceActiveFocus(Qt.TabFocusReason)
                onClicked: {
                    kinds.page.used = true;
                    kcm.setKind(index);
                }
                Rectangle {
                    anchors.fill: parent
                    radius: 8
                    color: kinds.page.look.veil
                    Shape {
                        id: pie
                        anchors.centerIn: parent
                        width: Math.min(parent.width, parent.height) - 14
                        height: width
                        preferredRendererType: Shape.CurveRenderer
                        component Slice: ShapePath {
                            property int at
                            readonly property var seen: Colours.sample(kinds.wedges[at], choice.index, kinds.strength, kinds.on ? kinds.kind : -1)
                            strokeWidth: 0
                            strokeColor: "transparent"
                            fillColor: Qt.rgba(seen[0], seen[1], seen[2], 1)
                            startX: pie.width / 2
                            startY: pie.height / 2
                            PathAngleArc {
                                moveToStart: false
                                centerX: pie.width / 2
                                centerY: pie.height / 2
                                radiusX: pie.width / 2
                                radiusY: pie.height / 2
                                startAngle: -90 + at * 72
                                sweepAngle: 72
                            }
                            PathLine { x: pie.width / 2; y: pie.height / 2 }
                        }
                        Slice { at: 0 }
                        Slice { at: 1 }
                        Slice { at: 2 }
                        Slice { at: 3 }
                        Slice { at: 4 }
                    }
                }
            }
        }
    }
    Hint {
        color: kinds.page.look.hint
        // (the correction at work cannot be undone for every colour: the vivid ones go beyond what a screen can show)
        visible: kinds.on
        text: kinds.kind === 3 ? kinds.page.t("With only greys on the screen the pictures are grey too: to compare them, turn the correction off first.", "Con lo schermo in grigio anche le figure sono grigie: per confrontarle spegni prima la correzione.")
                               : kinds.page.t("To compare them well, turn the correction off first.", "Per confrontarle bene spegni prima la correzione.")
    }
}
