/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A window that opens and closes in the time the animations take now: pressed, or when that time has changed

import QtQuick
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami

QQC2.AbstractButton {
    id: sample
    required property NgPage page
    // how many times as long as usual; 0: none
    property real factor: 1
    function play() {
        show.restart();
    }
    implicitWidth: 170
    implicitHeight: 96
    padding: 0
    hoverEnabled: true
    text: page.t("See it", "Fammi vedere")
    Accessible.description: page.t("A window that opens as fast as they do now", "Una finestra che si apre alla velocità di adesso")
    QQC2.ToolTip.text: text
    QQC2.ToolTip.visible: hovered
    QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
    onClicked: play()
    Keys.onReturnPressed: click()
    Keys.onEnterPressed: click()

    // (KWin's own takes 200 ms)
    readonly property int time: Math.round(200 * factor)
    property real shown: 1
    SequentialAnimation {
        id: show
        NumberAnimation { target: sample; property: "shown"; to: 0; duration: sample.time }
        PauseAnimation { duration: 450 }
        NumberAnimation { target: sample; property: "shown"; to: 1; duration: sample.time; easing.type: Easing.OutCubic }
    }

    background: Item { Ring { visible: sample.visualFocus; ink: picture.look.text; radius: picture.radius + 3 } }
    contentItem: MiniScreen {
        id: picture
        around: sample.page
        panel: true
        border.color: sample.hovered ? Qt.alpha(look.text, 0.45) : look.veil
        MiniWindow {
            screen: picture
            tint: "#8a5ad8"
            x: parent.width * 0.27
            y: parent.height * 0.14
            width: parent.width * 0.46
            height: parent.height * 0.60
            opacity: sample.shown
            scale: 0.72 + 0.28 * sample.shown
        }
        Rectangle {
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.margins: 6
            width: 24
            height: 24
            radius: 12
            color: Qt.alpha(picture.look.edge, sample.hovered ? 0.5 : 0.32)
            Kirigami.Icon { anchors.centerIn: parent; anchors.horizontalCenterOffset: 1; width: 13; height: 13; source: "media-playback-start-symbolic"; isMask: true; color: picture.look.text }
        }
    }
}
