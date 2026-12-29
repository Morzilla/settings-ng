/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A thing that goes from nothing to all: its name, whose it is, how much, and a track thick enough to be taken anywhere

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

ColumnLayout {
    id: thing
    required property var page
    property string name
    property string whose
    // its name for a screen reader: of two that are called the same, whose it is as well
    property string spoken: name
    // how much there is now (it may be more than all: a volume can), and how to say it if not in per cent
    property int percent
    property string amount: percent + "%"
    property string glyph
    // it is there, and does nothing now (muted)
    property bool still
    // (another measure than from nothing to all)
    property int from: 0
    property int to: 100
    property int step: 5
    // where it may stop: anywhere, or only at the steps
    property bool steps
    property var said: value => value + "%"
    readonly property alias dragging: slider.pressed
    readonly property var look: page.paint
    signal moved(int percent)

    spacing: 6

    RowLayout {
        Layout.fillWidth: true
        spacing: 6
        QQC2.Label { id: title; text: thing.name; color: thing.look.ink; font.weight: Font.DemiBold; textFormat: Text.PlainText }
        QQC2.Label {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignBaseline
            text: thing.whose
            textFormat: Text.PlainText
            font: thing.look.small
            color: thing.look.soft
            elide: Text.ElideRight
            QQC2.ToolTip.visible: truncated && over.hovered
            QQC2.ToolTip.text: text
            HoverHandler { id: over }
        }
        QQC2.Label { text: slider.pressed ? thing.said(Math.round(slider.value)) : thing.amount; color: thing.look.ink; font.weight: Font.DemiBold; textFormat: Text.PlainText }
    }
    QQC2.Slider {
        id: slider
        objectName: thing.objectName + "Slider"
        Layout.fillWidth: true
        implicitHeight: 30
        padding: 0
        leftPadding: 3 // (the handle keeps inside the track)
        rightPadding: 3
        from: thing.from
        to: thing.to
        stepSize: thing.step // (of the keys: the pointer goes anywhere)
        snapMode: thing.steps ? QQC2.Slider.SnapAlways : QQC2.Slider.NoSnap
        // (one scrolls the page with the pointer over it: that changes nothing)
        wheelEnabled: false
        Accessible.name: thing.spoken
        Accessible.description: [thing.whose, thing.amount].filter(s => s).join(", ")
        onMoved: thing.moved(Math.round(value))
        Binding {
            target: slider
            property: "value"
            value: Math.min(thing.to, thing.percent)
            when: !slider.pressed
            restoreMode: Binding.RestoreNone
        }

        background: Rectangle {
            implicitHeight: 30
            radius: height / 2
            color: thing.look.track
            Glow {
                width: (slider.mirrored ? parent.width - slider.handle.x : slider.handle.x + slider.handle.width) + 3
                height: parent.height
                x: slider.mirrored ? parent.width - width : 0
                radius: height / 2
                rotation: slider.mirrored ? 180 : 0
                opacity: thing.still ? 0.35 : 1
                from: thing.look.solidFrom
                to: thing.look.solidTo
                Behavior on opacity { NumberAnimation { duration: Kirigami.Units.longDuration } }
            }
            FocusRing { shown: slider.visualFocus; around: parent.radius }
        }
        handle: Rectangle {
            x: slider.leftPadding + Math.round(slider.visualPosition * (slider.availableWidth - width))
            y: Math.round((slider.height - height) / 2)
            width: 24
            height: 24
            radius: 12
            color: thing.look.knob
            border.color: Qt.rgba(0.04, 0.08, 0.2, slider.pressed ? 0.35 : 0.12)
            Kirigami.Icon { anchors.centerIn: parent; width: 14; height: 14; source: thing.glyph; isMask: true; color: thing.look.knobInk }
        }
    }
}
