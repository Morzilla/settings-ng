/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The keys to press together, drawn as keys

import QtQuick
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami

Row {
    id: caps
    required property NgPage page
    property var names: []
    spacing: 6
    Accessible.role: Accessible.StaticText
    Accessible.name: names.join(" + ")
    Repeater {
        model: caps.names.length
        delegate: Row {
            id: cap
            required property int index
            spacing: 6
            QQC2.Label { visible: cap.index > 0; anchors.verticalCenter: parent.verticalCenter; text: "+"; color: caps.page.look.hint; Accessible.ignored: true }
            // (the side of the key, below its face)
            Rectangle {
                width: Math.max(34, name.implicitWidth + 20)
                height: Math.max(34, name.implicitHeight + 14)
                radius: 8
                color: caps.page.look.veil
                border.color: Qt.alpha(caps.page.look.text, caps.page.look.dark ? 0.32 : 0.28)
                Rectangle {
                    x: 1
                    y: 1
                    width: parent.width - 2
                    height: parent.height - 5
                    radius: 7
                    color: caps.page.look.controlColor
                    QQC2.Label { id: name; anchors.centerIn: parent; text: caps.names[cap.index] ?? ""; font.weight: Font.DemiBold; Accessible.ignored: true }
                }
            }
        }
    }
}
