/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Which device an app plays on, or listens to: a list of them, from a button on its line

import QtQuick
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami

QQC2.ToolButton {
    id: button
    required property var page
    // the devices: "Index" and "Description"
    property var devices
    property int now
    property bool listens
    property string whose
    signal picked(int device)

    implicitWidth: 34
    implicitHeight: 34
    icon.name: listens ? "audio-headset-symbolic" : "audio-headphones-symbolic"
    down: pressed || list.visible
    Accessible.name: whose + ": " + does
    Accessible.role: Accessible.ButtonMenu
    readonly property string place: {
        for (let i = 0; i < all.count; ++i) {
            if (all.objectAt(i)?.checked) {
                return all.objectAt(i).text;
            }
        }
        return "";
    }
    readonly property string does: listens ? page.t("Choose the microphone", "Scegli il microfono") : page.t("Choose where it is heard", "Scegli dove si sente")
    Accessible.description: place
    QQC2.ToolTip.text: place.length > 0 ? does + "\n" + page.t("Now: %1", "Adesso: %1").arg(place) : does
    QQC2.ToolTip.visible: hovered && !list.visible
    QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
    Keys.onReturnPressed: click()
    Keys.onEnterPressed: click()
    onClicked: list.visible ? list.close() : list.popup(button, 0, button.height)

    QQC2.Menu {
        id: list
        Instantiator {
            id: all
            model: button.devices
            delegate: QQC2.MenuItem {
                required property var model
                text: model.Description
                checkable: true
                autoExclusive: true
                checked: model.Index === button.now
                onTriggered: button.picked(model.Index)
            }
            onObjectAdded: (index, item) => list.insertItem(index, item)
            onObjectRemoved: (index, item) => list.removeItem(item)
        }
    }
}
