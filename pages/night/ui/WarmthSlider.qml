/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// How warm the screen gets, from a little to a lot, on a track that has the colours a white page takes. While it moves
// the screen shows them; what is chosen is written a moment later.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

ColumnLayout {
    id: warmth
    required property var page
    property bool fixed
    readonly property alias pressed: slider.pressed
    // in kelvin: under this the colours are lost, over the other nothing is seen
    readonly property int warmest: 2000
    readonly property int coolest: 6000
    // what is set, as it was before the handle was taken
    property int before: kcm.warmth
    readonly property bool beyond: before < warmest || before > coolest
    Binding on before { value: kcm.warmth; when: !slider.pressed; restoreMode: Binding.RestoreNone }
    readonly property int kelvin: slider.pressed ? coolest - slider.value * 100 : kcm.warmth
    readonly property string word: {
        const t = page.t;
        return kelvin > 5400 ? t("Very little", "Pochissimo") : kelvin > 4700 ? t("A little", "Poco") : kelvin > 3700 ? t("Medium", "Media") : kelvin > 2800 ? t("Warm", "Calda") : t("Very warm", "Molto calda");
    }

    // KWin's own table (colortemperature.h, by Ingo Thies): how much green and blue is left of a white
    readonly property var table: [[0.9711, 0.9431], [0.9454, 0.8940], [0.9020, 0.8147], [0.8686, 0.7369], [0.8285, 0.6482], [0.7799, 0.5464], [0.7198, 0.4286], [0.6437, 0.2882], [0.5436, 0.0868]]
    function white(i) {
        // (it is an amount of light, and a colour here is written for the eye)
        return Qt.rgba(1, Math.pow(table[i][0], 1 / 2.2), Math.pow(table[i][1], 1 / 2.2), 1);
    }

    Layout.fillWidth: true
    spacing: 4

    QQC2.Slider {
        id: slider
        Layout.fillWidth: true
        implicitHeight: 34
        enabled: !warmth.fixed
        padding: 0
        from: 0
        to: (warmth.coolest - warmth.warmest) / 100
        stepSize: 1
        snapMode: QQC2.Slider.SnapAlways
        // (one scrolls the page with the pointer over it: that changes nothing)
        wheelEnabled: false
        opacity: enabled ? 1 : 0.5
        Accessible.name: warmth.page.t("How warm", "Quanto calda")
        Accessible.description: warmth.word
        onPressedChanged: {
            kcm.hold(pressed);
            // (a touch alone shows the colour there is)
            if (pressed && !warmth.beyond) {
                kcm.tryWarmth(warmth.coolest - value * 100);
            } else if (!pressed) {
                Qt.callLater(() => still = false);
            }
        }
        onMoved: if (!still) {
            kcm.tryWarmth(warmth.coolest - value * 100);
        }
        // the handle is held and has not been dragged: the slider would already go to the step under the pointer, which is
        // not the warmth that is set if the pointer is not on the very middle
        property bool still
        PointHandler {
            onActiveChanged: if (active) {
                slider.still = Math.abs(point.pressPosition.x - slider.handle.x - slider.handle.width / 2) <= slider.handle.width / 2;
            }
            onPointChanged: if (active && Math.abs(point.position.x - point.pressPosition.x) > 3) {
                slider.still = false;
            }
        }
        Binding {
            target: slider
            property: "value"
            value: (warmth.coolest - Math.max(warmth.warmest, Math.min(warmth.coolest, kcm.warmth))) / 100
            when: !slider.pressed
            restoreMode: Binding.RestoreNone
        }

        background: Rectangle {
            y: Math.round((slider.height - height) / 2)
            width: slider.width
            height: 20
            radius: height / 2
            border.color: warmth.page.look.dark ? Qt.rgba(1, 1, 1, 0.25) : Qt.rgba(0.35, 0.25, 0.1, 0.35)
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.03; color: warmth.white(0) }
                GradientStop { position: 0.125; color: warmth.white(1) }
                GradientStop { position: 0.25; color: warmth.white(2) }
                GradientStop { position: 0.375; color: warmth.white(3) }
                GradientStop { position: 0.5; color: warmth.white(4) }
                GradientStop { position: 0.625; color: warmth.white(5) }
                GradientStop { position: 0.75; color: warmth.white(6) }
                GradientStop { position: 0.875; color: warmth.white(7) }
                GradientStop { position: 0.97; color: warmth.white(8) }
            }
            // (the style draws no focus on a slider of another shape)
            Rectangle {
                visible: slider.visualFocus
                anchors.fill: parent
                anchors.margins: -5
                radius: height / 2
                color: "transparent"
                border.width: 2
                border.color: Qt.alpha(warmth.page.look.text, 0.7)
            }
        }
        handle: Rectangle {
            x: Math.round(slider.visualPosition * (slider.width - width))
            y: Math.round((slider.height - height) / 2)
            width: 30
            height: 30
            radius: 15
            color: "#fdfcfa"
            border.color: Qt.rgba(0.25, 0.18, 0.08, 0.4)
            Rectangle {
                readonly property real place: slider.visualPosition * 8
                readonly property int step: Math.min(7, Math.floor(place))
                anchors.centerIn: parent
                width: slider.pressed ? 24 : 20
                height: width
                radius: width / 2
                color: Kirigami.ColorUtils.linearInterpolation(warmth.white(step), warmth.white(step + 1), place - step)
                border.color: Qt.rgba(0.35, 0.25, 0.1, 0.25)
                Behavior on width { NumberAnimation { duration: Kirigami.Units.shortDuration } }
            }
        }
    }
    RowLayout {
        Hint { text: warmth.page.t("Less warm", "Meno calda") }
        Hint { text: warmth.page.t("Warmer", "Più calda"); horizontalAlignment: Text.AlignRight }
    }
}
