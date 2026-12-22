/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A speed: its name, a slider, how fast it is in a word, and the way back to the usual one. "steps": the values it
// goes through, slowest first, the usual one in the middle. While it is held it shows where the hand is, whatever the
// device answers meanwhile.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

ColumnLayout {
    id: row
    required property var page
    required property string kind
    required property string property
    required property var steps
    // the word for a value
    required property var words
    readonly property string text: page.nameOf(property)
    readonly property var its: kcm[kind]
    readonly property real now: its.values[property] ?? 0
    readonly property real standard: its.standard[property] ?? 0
    readonly property bool mixed: its.mixed[property] ?? false
    readonly property bool usual: !mixed && Math.abs(now - standard) < 0.001
    // (with large letters the name goes above)
    readonly property bool tight: width - page.nameWidth - page.wordWidth - 28 - 36 < 150

    // (another program may have set one between two steps)
    readonly property int step: {
        let best = 0;
        for (let i = 1; i < steps.length; ++i) {
            if (Math.abs(steps[i] - now) < Math.abs(steps[best] - now)) {
                best = i;
            }
        }
        return best;
    }

    // what the hand is moving is the speed of the devices it began with: if one goes, or one comes, it lets go
    readonly property string which: its.which ?? ""
    property bool lost
    onWhichChanged: {
        if (slider.pressed) {
            const focused = slider.activeFocus;
            lost = true;
            Qt.callLater(() => {
                lost = false;
                slider.value = row.step;
                if (focused) {
                    slider.forceActiveFocus();
                }
            });
        }
    }

    visible: its.can[property] ?? false
    Layout.fillWidth: true
    spacing: 4

    QQC2.Label { visible: row.tight; Layout.fillWidth: true; text: row.text; wrapMode: Text.Wrap }
    RowLayout {
        spacing: 12
        QQC2.Label { visible: !row.tight; Layout.preferredWidth: row.page.nameWidth; text: row.text }
        QQC2.Slider {
            id: slider
            Layout.fillWidth: true
            enabled: !row.lost
            from: 0
            to: row.steps.length - 1
            stepSize: 1
            snapMode: QQC2.Slider.SnapAlways
            // (a mark at every step would be a string of beads: none is needed)
            Kirigami.StyleHints.tickMarkStepSize: -1
            // (one scrolls the page with the pointer over it: that changes nothing)
            wheelEnabled: false
            Accessible.name: row.text
            Accessible.description: value_.text
            onMoved: if (!row.lost) kcm.set(row.kind, row.property, row.steps[Math.round(value)])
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
            opacity: row.usual ? 0 : 1
            enabled: !row.usual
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
                kcm.set(row.kind, row.property, row.standard);
            }
        }
        QQC2.Label {
            id: value_
            Layout.preferredWidth: row.page.wordWidth
            text: slider.pressed ? row.words(row.steps[Math.round(slider.value)]) : row.mixed ? row.page.t("Different", "Diverse") : row.words(row.now)
            horizontalAlignment: Text.AlignRight
        }
    }
}
