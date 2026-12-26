/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The screens, in a way of using them: as they stand, the one at the left first

import QtQuick
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami

Item {
    id: picture
    required property var page
    property string how
    readonly property var all: page.standing
    readonly property bool dark: page.look.dark
    readonly property real gap: how === "beside" ? 2 : 6

    Row {
        anchors.centerIn: parent
        spacing: picture.gap
        Repeater {
            model: picture.all.length
            delegate: Item {
                id: one
                required property int index
                readonly property var its: picture.all[index] ?? {}
                readonly property bool tall: (its.height ?? 0) > (its.width ?? 1)
                readonly property bool off: picture.how.startsWith("only/") && picture.how !== "only/" + its.name
                readonly property real most: (picture.width - picture.gap * (picture.all.length - 1)) / Math.max(1, picture.all.length)
                anchors.verticalCenter: parent.verticalCenter
                readonly property real wide: Math.min(most, picture.height * (tall ? 0.54 : its.internal ? 1.05 : 1.28))
                width: wide
                height: tall ? picture.height * 0.9 : wide / 1.6
                ScreenFace {
                    anchors.fill: parent
                    frame: 3
                    dark: picture.dark
                    off: one.off
                    panel: picture.how === "same" || (one.its.main ?? false) || picture.how === "only/" + one.its.name
                    opacity: one.off ? 0.55 : 1
                    // a window: the same on all, or one that goes from here to there
                    Rectangle {
                        visible: !one.off && !digits.visible
                        readonly property real wide: parent.width * 0.62
                        x: picture.how === "beside" ? (one.index === 0 ? parent.width - wide * 0.62 : -wide * 0.38) : (parent.width - wide) / 2
                        y: parent.height * 0.2
                        width: wide
                        height: parent.height * 0.44
                        radius: 3
                        color: picture.dark ? "#d93a4664" : "#e0eef4fd"
                        border.color: picture.dark ? "#40ffffff" : "#40324a78"
                    }
                }
                // (with two one knows them by their place)
                QQC2.Label {
                    id: digits
                    anchors.centerIn: parent
                    visible: picture.all.length > 2 && (one.off || picture.how === "beside")
                    text: one.its.number ?? ""
                    color: picture.dark || one.off ? "white" : "#1d2740"
                    font.pointSize: Kirigami.Theme.smallFont.pointSize
                    font.weight: Font.DemiBold
                    Accessible.ignored: true
                }
            }
        }
    }
}
