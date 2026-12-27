/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A pretend folder, to feel how it is opened now

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

QQC2.AbstractButton {
    id: folder
    required property NgPage page
    property bool oneClick
    // "", "picked", "open"
    property string how

    // Ctrl was down when it was pressed: it is only picked, as in Dolphin
    property bool held
    PointHandler { onActiveChanged: if (active) folder.held = (point.modifiers & Qt.ControlModifier) !== 0 }
    onCanceled: held = false
    function press(opens) {
        if (opens && !held) {
            open();
        } else if (how !== "open") {
            how = "picked";
            close.restart();
        }
        held = false;
    }
    function open() {
        how = "open";
        close.restart();
    }
    Layout.fillWidth: true
    Layout.fillHeight: true
    Layout.preferredWidth: 1
    padding: 6
    hoverEnabled: true
    text: how === "open" ? page.t("It opened", "Si è aperta") : how === "picked" ? oneClick ? page.t("Picked, not opened", "Scelta, non aperta") : page.t("Picked: once more", "Scelta: ancora uno") : page.t("Try it here", "Provalo qui")
    Accessible.name: page.t("A folder to try it on", "Una cartella per provare")
    Accessible.description: text
    onClicked: press(oneClick || visualFocus)
    onDoubleClicked: press(true)
    Keys.onReturnPressed: open()
    Keys.onEnterPressed: open()
    onOneClickChanged: how = ""
    Timer { id: close; interval: 2200; onTriggered: folder.how = "" }
    readonly property var look: folder.page.look

    background: Rectangle {
        radius: 12
        color: folder.hovered ? Qt.alpha(look.dark ? "white" : look.accent, look.dark ? 0.08 : 0.07) : "transparent"
        border.color: look.veil
        Ring { visible: folder.visualFocus; ink: look.text }
    }
    contentItem: ColumnLayout {
        spacing: 4
        Item { Layout.fillHeight: true }
        Rectangle {
            Layout.alignment: Qt.AlignHCenter
            implicitWidth: 72
            implicitHeight: 64
            radius: 10
            color: folder.how === "picked" ? Qt.alpha(look.edge, 0.28) : "transparent"
            border.width: folder.how === "picked" ? 1 : 0
            border.color: look.edge
            Kirigami.Icon {
                anchors.centerIn: parent
                width: 48
                height: 48
                source: folder.how === "open" ? "folder-open" : "folder"
                scale: folder.how === "open" ? 1.15 : 1
                Behavior on scale { NumberAnimation { duration: Kirigami.Units.shortDuration; easing.type: Easing.OutBack } }
            }
        }
        QQC2.Label {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            text: folder.text
            color: folder.how === "open" ? look.text : look.hint
            font.weight: folder.how === "open" ? Font.DemiBold : Font.Normal
            wrapMode: Text.Wrap
        }
        Item { Layout.fillHeight: true }
    }
}
