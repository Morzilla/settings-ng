/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// What an effect does to the windows, with it and without: they wobble while one moves them ("wobbly"), the ones behind are
// darker ("dim"), what is behind the glass is blurred ("blur")

import QtQuick
import QtQuick.Effects
import QtQuick.Shapes
import org.kde.kirigami as Kirigami

MiniScreen {
    id: picture
    property string kind
    property bool on
    property bool playing

    // --- a window that is taken away by its title, and its body that follows later

    // how far behind the body is
    property real lag: 1
    property real way: 0.5
    SequentialAnimation {
        running: picture.kind === "wobbly" && picture.playing && picture.visible && Kirigami.Units.longDuration > 1
        loops: 3
        onRunningChanged: if (!running) { picture.lag = 1; picture.way = 0.5; }
        ParallelAnimation {
            NumberAnimation { target: picture; property: "way"; from: 0.5; to: 1; duration: 420; easing.type: Easing.OutCubic }
            SequentialAnimation {
                NumberAnimation { target: picture; property: "lag"; from: 0; to: 1; duration: 160 }
                NumberAnimation { target: picture; property: "lag"; to: 0; duration: 900; easing.type: Easing.OutElastic; easing.amplitude: 1.2; easing.period: 0.4 }
            }
        }
        ParallelAnimation {
            NumberAnimation { target: picture; property: "way"; to: 0.5; duration: 420; easing.type: Easing.OutCubic }
            SequentialAnimation {
                NumberAnimation { target: picture; property: "lag"; to: -1; duration: 160 }
                NumberAnimation { target: picture; property: "lag"; to: 0; duration: 900; easing.type: Easing.OutElastic; easing.amplitude: 1.2; easing.period: 0.4 }
            }
        }
    }
    Item {
        id: jelly
        visible: picture.kind === "wobbly"
        readonly property real w: Math.min(56 * picture.unit, picture.width * 0.5)
        readonly property real h: 38 * picture.unit
        readonly property real b: picture.on ? -9 * picture.unit * picture.lag : 0
        x: (picture.width - w) / 2 + (picture.way - 0.5) * picture.width * 0.24 - b * 0.3
        y: 10 * picture.unit
        width: w
        height: h
        Shape {
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                fillColor: picture.look.dark ? "#3a3c49" : "#f3f1fa"
                // (as wide as its corners are round)
                strokeColor: fillColor
                strokeWidth: 5 * picture.unit
                joinStyle: ShapePath.RoundJoin
                startX: 0; startY: 0
                PathCubic { x: jelly.w; y: 0; control1X: jelly.w * 0.3; control1Y: jelly.b * 0.35; control2X: jelly.w * 0.7; control2Y: -jelly.b * 0.35 }
                PathCubic { x: jelly.w + jelly.b; y: jelly.h; control1X: jelly.w - jelly.b * 0.25; control1Y: jelly.h * 0.4; control2X: jelly.w + jelly.b * 1.1; control2Y: jelly.h * 0.6 }
                PathCubic { x: jelly.b; y: jelly.h; control1X: jelly.w * 0.7 + jelly.b; control1Y: jelly.h + jelly.b * 0.35; control2X: jelly.w * 0.3 + jelly.b; control2Y: jelly.h - jelly.b * 0.35 }
                PathCubic { x: 0; y: 0; control1X: jelly.b * 1.1; control1Y: jelly.h * 0.6; control2X: -jelly.b * 0.25; control2Y: jelly.h * 0.4 }
            }
        }
        Rectangle { x: 4 * picture.unit; y: 4 * picture.unit; width: 5 * picture.unit; height: width; radius: width / 2; color: "#8a5ad8" }
        Repeater {
            model: [0.62, 0.42, 0.54]
            Rectangle {
                required property int index
                required property real modelData
                readonly property real down: (index + 1.4) / 4
                x: 5 * picture.unit + jelly.b * down * down
                y: jelly.h * down + 1.5 * picture.unit
                width: jelly.w * modelData
                height: 2 * picture.unit
                radius: height / 2
                color: Qt.alpha(picture.look.text, 0.18)
            }
        }
    }
    Arrow { visible: picture.kind === "wobbly"; look: picture.look; size: 13 * picture.unit; x: jelly.x + jelly.w * 0.55; y: jelly.y + 3 * picture.unit }

    // --- one in front of another

    Item {
        id: behind
        visible: picture.kind !== "wobbly"
        anchors.fill: parent
        MiniWindow {
            id: back
            screen: picture
            tint: "#d9772f"
            x: picture.width * 0.14
            y: 7 * picture.unit
            width: picture.width * 0.50
            height: 40 * picture.unit
            lines: picture.kind !== "blur"
            // (strong enough to tell whether they are sharp or not under the glass)
            Repeater {
                model: picture.kind === "blur" ? ["#d9772f", "#2f9e6a", "#c2509a"] : []
                Rectangle { required property int index; required property color modelData; x: 4 * picture.unit; y: (13 + index * 8.5) * picture.unit; width: back.width * [0.86, 0.62, 0.76][index]; height: 4 * picture.unit; radius: height / 2; color: Qt.alpha(modelData, 0.85) }
            }
            Rectangle { visible: picture.kind === "dim"; anchors.fill: parent; radius: parent.radius; color: "#000000"; opacity: picture.on ? (picture.look.dark ? 0.5 : 0.34) : 0; Behavior on opacity { NumberAnimation { duration: Kirigami.Units.shortDuration } } }
        }
    }
    MiniWindow {
        visible: picture.kind === "dim"
        screen: picture
        tint: "#3f8fd9"
        x: picture.width * 0.38
        y: 17 * picture.unit
        width: picture.width * 0.48
        height: 37 * picture.unit
    }
    // the glass: what is under it, blurred or as it is, and a little of its own colour
    Item {
        id: glass
        visible: picture.kind === "blur"
        x: Math.round(picture.width * 0.30)
        y: Math.round(17 * picture.unit)
        width: Math.round(picture.width * 0.56)
        height: Math.round(37 * picture.unit)
        layer.enabled: visible
        layer.effect: MultiEffect { maskEnabled: true; maskSource: shape; maskThresholdMin: 0.5; maskSpreadAtMin: 1 }
        Rectangle { anchors.fill: parent; color: picture.look.dark ? "#4b5c74" : "#cddaee" }
        Item {
            anchors.fill: parent
            clip: true
            MultiEffect {
                x: -glass.x
                y: -glass.y
                width: picture.width
                height: picture.height
                source: behind
                autoPaddingEnabled: false
                blurEnabled: picture.on
                blur: 1
                blurMax: Math.max(8, Math.round(12 * picture.unit))
            }
        }
        Rectangle { anchors.fill: parent; color: Qt.alpha(picture.look.dark ? "#2b2d38" : "#ffffff", picture.look.dark ? 0.35 : 0.42) }
    }
    Item {
        id: shape
        anchors.fill: glass
        visible: false
        layer.enabled: picture.kind === "blur"
        Rectangle { anchors.fill: parent; radius: 3 * picture.unit; color: "black" }
    }
    Rectangle {
        visible: glass.visible
        anchors.fill: glass
        radius: 3 * picture.unit
        color: "transparent"
        border.color: Qt.alpha(picture.look.text, 0.35)
        Rectangle { x: 4 * picture.unit; y: 4 * picture.unit; width: 5 * picture.unit; height: width; radius: width / 2; color: "#3f8fd9" }
        Rectangle { x: 12 * picture.unit; y: 5.5 * picture.unit; width: parent.width * 0.35; height: 2 * picture.unit; radius: height / 2; color: Qt.alpha(picture.look.text, 0.6) }
    }
}
