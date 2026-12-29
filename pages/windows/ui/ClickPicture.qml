/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A folder that one click, or two, turn into its window

import QtQuick
import org.kde.kirigami as Kirigami

MiniScreen {
    id: picture
    property int clicks: 1
    Kirigami.Icon {
        id: folder
        x: parent.width * 0.23 - width / 2
        y: parent.height * 0.46 - height / 2
        width: Math.round(26 * picture.unit)
        height: width
        source: "folder"
    }
    Arrow {
        look: picture.look
        clicks: picture.clicks
        size: 15 * picture.unit
        x: folder.x + folder.width * 0.72
        y: folder.y + folder.height * 0.62
    }
    Kirigami.Icon {
        x: parent.width * 0.485 - width / 2
        anchors.verticalCenter: folder.verticalCenter
        width: 11 * picture.unit
        height: width
        source: "go-next-symbolic"
        isMask: true
        color: Qt.alpha(picture.look.text, 0.7)
    }
    MiniWindow {
        screen: picture
        tint: "#3f8fd9"
        x: parent.width * 0.58
        y: parent.height * 0.17
        width: parent.width * 0.36
        height: parent.height * 0.62
    }
}
