/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The lock screen in small: its picture and, if it shows one, the clock

import QtQuick
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami

Item {
    id: small
    required property var page
    readonly property var its: kcm.picture
    implicitWidth: 176
    implicitHeight: 99
    Accessible.ignored: true

    Rectangle {
        anchors.fill: parent
        radius: 10
        color: small.its.kind === "colour" ? small.its.colour : small.page.look.veil
        border.color: small.page.look.veil
    }
    Kirigami.ShadowedImage {
        id: image
        anchors.fill: parent
        radius: 10
        source: small.its.picture ?? ""
        sourceSize.width: Math.ceil(width * Screen.devicePixelRatio)
        asynchronous: true
        fillMode: Image.PreserveAspectCrop
        visible: status === Image.Ready
    }
    // (the words can be read on a light picture too)
    Rectangle { visible: image.visible; anchors.fill: parent; radius: 10; color: Qt.rgba(0, 0, 0, 0.26) }
    readonly property bool painted: image.visible || its.kind === "colour"
    Kirigami.Icon {
        visible: !small.painted
        anchors.centerIn: parent
        width: 28
        height: 28
        source: "preferences-desktop-wallpaper-symbolic"
        isMask: true
        color: small.page.look.hint
    }
    Column {
        visible: small.painted && small.its.clock === true
        anchors.horizontalCenter: parent.horizontalCenter
        y: 16
        component Words: QQC2.Label {
            anchors.horizontalCenter: parent.horizontalCenter
            color: "white"
            style: Text.Raised
            styleColor: Qt.rgba(0, 0, 0, 0.45)
        }
        Words { font.pixelSize: 26; text: Qt.formatTime(clock.now, Qt.locale().timeFormat(Locale.ShortFormat)) }
        Words { font.pixelSize: 9; text: clock.now.toLocaleDateString(Qt.locale(), Qt.locale().dateFormat(Locale.LongFormat)) }
    }
    // where one writes the password
    Rectangle {
        visible: small.painted && small.page.asks
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 14
        width: 62
        height: 11
        radius: 5.5
        color: Qt.rgba(1, 1, 1, 0.38)
        border.color: Qt.rgba(1, 1, 1, 0.6)
    }
    Timer {
        id: clock
        property date now: new Date()
        interval: 10000
        repeat: true
        running: small.visible
        onTriggered: now = new Date()
    }
}
