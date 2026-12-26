/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Which way up a screen stands. What turns is the screen, not the picture: that is always upright for who looks at it

import QtQuick
import QtQuick.Layouts
import QtQuick.Shapes

ColumnLayout {
    id: turning
    required property var page
    readonly property var its: page.its
    readonly property bool can: its.can?.autoRotate ?? false
    readonly property bool byItself: can && its.autoRotate !== 0
    property bool open
    readonly property var names: ({ 1: page.t("Upright", "Dritto"), 2: page.t("Turned to the right", "Girato a destra"), 8: page.t("Turned to the left", "Girato a sinistra"), 4: page.t("Upside down", "Capovolto") })
    spacing: 8

    Fold {
        page: turning.page
        text: turning.page.t("Orientation: %1", "Orientamento: %1").arg(turning.byItself ? turning.page.t("it turns by itself", "si gira da solo") : (turning.names[turning.its.rotation] ?? turning.page.t("mirrored", "a specchio")).toLowerCase())
        open: turning.open
        onToggledOpen: open => turning.open = open
    }
    SwitchRow {
        ring: true
        visible: turning.open && turning.can
        text: turning.page.t("Turn by itself", "Si gira da solo")
        hint: turning.page.t("When you turn the screen, the picture turns with it.", "Quando giri lo schermo, l'immagine gira con lui.")
        on: turning.byItself
        onToggled: on => kcm.set(turning.its.name, "autoRotate", on ? (kcm.tabletMode ? 1 : 2) : 0)
    }
    SwitchRow {
        ring: true
        visible: turning.open && turning.byItself && kcm.tabletMode
        text: turning.page.t("Only when used as a tablet", "Solo quando lo usi come tablet")
        on: turning.its.autoRotate === 1
        onToggled: on => kcm.set(turning.its.name, "autoRotate", on ? 1 : 2)
    }
    Hint {
        visible: turning.open && !turning.byItself
        text: turning.its.internal ? turning.page.t("Which way you have turned the screen: the picture stays upright for you.", "Da che parte hai girato lo schermo: l'immagine resta dritta per te.")
                                   : turning.page.t("Which way you have turned the monitor on your desk: the picture stays upright for you.", "Da che parte hai girato il monitor sulla scrivania: l'immagine resta dritta per te.")
    }
    GridLayout {
        visible: turning.open && !turning.byItself
        columns: turning.page.narrow ? 2 : 4
        columnSpacing: 8
        rowSpacing: 8
        uniformCellWidths: true
        Accessible.role: Accessible.Grouping
        Accessible.name: turning.page.t("Orientation", "Orientamento")
        Repeater {
            model: 4
            delegate: Choice {
                id: turn
                required property int index
                // (as libkscreen counts them: "Left" is what KDE calls 90° clockwise)
                readonly property int way: [1, 2, 8, 4][index]
                readonly property bool onSide: index === 1 || index === 2
                around: turning.page
                ratio: Math.min(0.5, 96 / Math.max(1, width))
                text: turning.names[way]
                chosen: turning.its.rotation === way
                onClicked: if (!chosen) kcm.set(turning.its.name, "rotation", way)
                ScreenFace {
                    id: face
                    anchors.centerIn: parent
                    height: parent.height * (turn.onSide ? 0.94 : 0.72)
                    width: turn.onSide ? height / 1.55 : height * 1.55
                    frame: 3
                    dark: turning.page.look.dark
                    panel: true
                    // the way it was turned
                    Rectangle {
                        visible: turn.index > 0
                        anchors.centerIn: parent
                        width: 36
                        height: 36
                        radius: 18
                        color: "#8c1d2740"
                        Shape {
                            anchors.fill: parent
                            preferredRendererType: Shape.CurveRenderer
                            transform: Scale { origin.x: 18; xScale: turn.index === 2 ? -1 : 1 }
                            // (clockwise from the top: a quarter, or half a turn)
                            ShapePath {
                                strokeColor: "white"
                                strokeWidth: 2.5
                                fillColor: "transparent"
                                capStyle: ShapePath.RoundCap
                                PathAngleArc { centerX: 18; centerY: 18; radiusX: 10; radiusY: 10; startAngle: -100; sweepAngle: turn.onSide ? 90 : 180 }
                            }
                            ShapePath {
                                strokeColor: "white"
                                strokeWidth: 1.5
                                joinStyle: ShapePath.RoundJoin
                                fillColor: "white"
                                PathSvg { path: turn.onSide ? "M24 16.5 L32 16.5 L28 22 Z" : "M20 23.5 L20 31.5 L14.5 27.5 Z" }
                            }
                        }
                    }
                }
            }
        }
    }
}
