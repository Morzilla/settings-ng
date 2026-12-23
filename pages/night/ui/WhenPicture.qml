/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The three ways, drawn: a sun going down, a clock with its night, a day and a night both warm

import QtQuick
import org.kde.kirigami as Kirigami

Rectangle {
    id: picture
    required property string kind

    radius: 8
    gradient: Gradient {
        orientation: picture.kind === "always" ? Gradient.Horizontal : Gradient.Vertical
        GradientStop { position: 0; color: picture.kind === "sunset" ? "#5a5aa8" : picture.kind === "own" ? "#3d4684" : "#f6c27a" }
        GradientStop { position: 0.42; color: picture.kind === "sunset" ? "#d8788c" : picture.kind === "own" ? "#555c9b" : "#eda95e" }
        GradientStop { position: picture.kind === "always" ? 0.58 : 0.71; color: picture.kind === "sunset" ? "#f7b267" : picture.kind === "own" ? "#686cab" : "#8a5130" }
        GradientStop { position: 0.72; color: picture.kind === "sunset" ? "#8d5f86" : picture.kind === "own" ? "#696dab" : "#7a462c" }
        GradientStop { position: 1; color: picture.kind === "sunset" ? "#463a6b" : picture.kind === "own" ? "#7a7cb8" : "#5c3426" }
    }

    // the sun going down in the sea
    Item {
        visible: picture.kind === "sunset"
        width: parent.width
        height: Math.round(parent.height * 0.715)
        clip: true
        Rectangle {
            id: sun
            anchors.horizontalCenter: parent.horizontalCenter
            y: picture.height * 0.4
            width: picture.height * 0.52
            height: width
            radius: width / 2
            color: "#ffe6ab"
            Rectangle { z: -1; anchors.centerIn: parent; width: parent.width * 1.55; height: width; radius: width / 2; color: Qt.rgba(1, 0.89, 0.64, 0.25) }
        }
    }
    Repeater {
        model: picture.kind === "sunset" ? [0.5, 0.34, 0.2] : []
        Rectangle {
            required property real modelData
            required property int index
            anchors.horizontalCenter: parent.horizontalCenter
            y: picture.height * (0.77 + 0.07 * index)
            width: picture.height * modelData
            height: 2
            radius: 1
            color: Qt.rgba(1, 0.87, 0.62, 0.75 - index * 0.18)
        }
    }

    // a clock: from ten to six
    Rectangle {
        id: face
        visible: picture.kind === "own"
        anchors.centerIn: parent
        width: Math.round(parent.height * 0.74)
        height: width
        radius: width / 2
        color: "#f4f1fa"
        border.width: 2
        border.color: Qt.rgba(1, 1, 1, 0.6)
        Repeater {
            model: 12
            Item {
                required property int index
                anchors.fill: parent
                rotation: index * 30
                Rectangle {
                    // (the hours of the night are marked warm)
                    readonly property bool night: parent.index >= 10 || parent.index <= 6
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: 5
                    width: night ? 4 : 3
                    height: width
                    radius: width / 2
                    color: night ? "#e08a2e" : "#a9a5c4"
                }
            }
        }
        Item {
            anchors.fill: parent
            rotation: -60
            Rectangle { anchors.horizontalCenter: parent.horizontalCenter; y: parent.height * 0.27; width: 3; height: parent.height * 0.25; radius: 1.5; color: "#3d4684" }
        }
        Item {
            anchors.fill: parent
            Rectangle { anchors.horizontalCenter: parent.horizontalCenter; y: parent.height * 0.19; width: 2; height: parent.height * 0.33; radius: 1; color: "#3d4684" }
        }
        Rectangle { anchors.centerIn: parent; width: 5; height: 5; radius: 2.5; color: "#3d4684" }
    }

    // day and night
    Repeater {
        model: picture.kind === "always" ? ["weather-clear-symbolic", "weather-clear-night-symbolic"] : []
        Kirigami.Icon {
            required property string modelData
            required property int index
            x: picture.width * (index === 0 ? 0.25 : 0.75) - width / 2
            anchors.verticalCenter: parent.verticalCenter
            width: Math.round(picture.height * 0.42)
            height: width
            source: modelData
            isMask: true
            color: index === 0 ? "#7a4a12" : "#ffe2ad"
        }
    }
}
