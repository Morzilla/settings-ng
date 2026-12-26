/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// How long the animations take, from four times the usual to nothing: the steps of KDE's page. Written when the handle is
// let go, or at each press of a key.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

ColumnLayout {
    id: speed
    required property NgPage page
    property real factor: 1
    property bool locked
    signal chosen(real factor)

    readonly property var steps: [4, 2, 1.5, 1, 0.75, 0.5, 0]
    readonly property int usual: 3
    readonly property int step: {
        const at = steps.findIndex(one => one <= factor + 0.001);
        return at < 0 ? steps.length - 1 : at;
    }
    readonly property var words: [page.t("Very slow", "Molto lente"), page.t("Slow", "Lente"), page.t("A little slow", "Un po' lente"), page.t("Usual", "Normali"),
                                  page.t("A little fast", "Un po' veloci"), page.t("Fast", "Veloci"), page.t("None, things appear at once", "Nessuna, tutto appare di colpo")]
    readonly property string word: words[Math.round(slider.value)] ?? ""

    Layout.fillWidth: true
    spacing: 2
    QQC2.Slider {
        id: slider
        Layout.fillWidth: true
        from: 0
        to: speed.steps.length - 1
        stepSize: 1
        snapMode: QQC2.Slider.SnapAlways
        // (one scrolls the page with the pointer over it: that changes nothing)
        wheelEnabled: false
        enabled: !speed.locked
        Accessible.name: speed.page.t("Speed of the animations", "Velocità delle animazioni")
        Accessible.description: speed.word
        function tell() {
            if (Math.round(value) !== speed.step) {
                speed.chosen(speed.steps[Math.round(value)]);
            }
        }
        onMoved: if (!pressed) tell()
        onPressedChanged: if (!pressed) tell()
        Binding {
            target: slider
            property: "value"
            value: speed.step
            when: !slider.pressed
            restoreMode: Binding.RestoreNone
        }
    }
    Item {
        Layout.fillWidth: true
        implicitHeight: slow.implicitHeight
        Hint { id: slow; color: speed.page.look.hint; text: speed.page.t("Slower", "Più lente") }
        Hint { x: Math.round((parent.width - width) * speed.usual / (speed.steps.length - 1)); color: speed.page.look.hint; text: speed.page.t("Usual", "Normali") }
        Hint { anchors.right: parent.right; color: speed.page.look.hint; text: speed.page.t("None", "Nessuna") }
    }
}
