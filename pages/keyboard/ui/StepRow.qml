/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A length or a speed: its name, a slider, what it comes to in words, and the way back to the usual one. "steps": the
// values it goes through; one set elsewhere between two of them, or past the ends, stays as it is until it is moved.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

ColumnLayout {
    id: row
    required property NgPage page
    property string text
    property var steps: []
    property real now
    property real usual
    property bool locked
    // the word for a value
    property var words: value => ""
    property real nameWidth
    property real wordWidth
    signal picked(real value)

    // (with large letters the name goes above)
    readonly property bool tight: width - nameWidth - wordWidth - 28 - 36 < 150
    readonly property int step: {
        let best = 0;
        for (let i = 1; i < steps.length; ++i) {
            if (Math.abs(steps[i] - now) < Math.abs(steps[best] - now)) {
                best = i;
            }
        }
        return best;
    }

    Layout.fillWidth: true
    spacing: 4

    QQC2.Label { visible: row.tight; Layout.fillWidth: true; text: row.text; wrapMode: Text.Wrap }
    RowLayout {
        spacing: 12
        QQC2.Label { visible: !row.tight; Layout.preferredWidth: row.nameWidth; text: row.text }
        QQC2.Slider {
            id: slider
            Layout.fillWidth: true
            enabled: !row.locked
            from: 0
            to: row.steps.length - 1
            stepSize: 1
            snapMode: QQC2.Slider.SnapAlways
            Kirigami.StyleHints.tickMarkStepSize: -1
            // (one scrolls the page with the pointer over it: that changes nothing)
            wheelEnabled: false
            Accessible.name: row.text
            Accessible.description: word.text
            onMoved: row.picked(row.steps[Math.round(value)])
            Binding {
                target: slider
                property: "value"
                value: row.step
                when: !slider.pressed
                restoreMode: Binding.RestoreNone
            }
            // (the style shows no focus of its own)
            Rectangle {
                visible: slider.visualFocus
                anchors.fill: parent
                anchors.margins: -4
                radius: height / 2
                color: "transparent"
                border.width: 2
                border.color: Qt.alpha(row.page.look.text, 0.7)
            }
        }
        QQC2.ToolButton {
            // (not "visible": the sliders keep one length)
            opacity: enabled ? 1 : 0
            enabled: !row.locked && Math.abs(row.now - row.usual) > 0.001
            implicitWidth: 28
            implicitHeight: 28
            icon.name: "edit-undo-symbolic"
            icon.width: 16
            icon.height: 16
            Accessible.name: QQC2.ToolTip.text + ": " + row.text
            QQC2.ToolTip.text: row.page.t("As it comes", "Come in origine")
            QQC2.ToolTip.visible: hovered && enabled
            onClicked: {
                if (visualFocus) {
                    slider.forceActiveFocus(Qt.TabFocusReason);
                }
                row.picked(row.usual);
            }
        }
        QQC2.Label {
            id: word
            Layout.preferredWidth: row.wordWidth
            text: row.words(row.now)
            horizontalAlignment: Text.AlignRight
        }
    }
}
