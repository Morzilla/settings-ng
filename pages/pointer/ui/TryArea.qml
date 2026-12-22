/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Where to try the pointer: a dot to reach and click, and a page to scroll. The wheel goes to this page only after a
// click in it, and until the pointer leaves: who scrolls the settings with the pointer over it goes on scrolling them.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

GridLayout {
    id: area
    required property var page
    readonly property var look: page.look
    property int hits
    property string last

    function t(en, it) {
        return page.t(en, it);
    }
    function nameOf(button, twice) {
        if (button === Qt.LeftButton) {
            return twice ? t("Double click", "Doppio clic") : t("Main click", "Clic principale");
        }
        return button === Qt.RightButton ? t("Click for the menu", "Clic del menu") : button === Qt.MiddleButton ? t("Middle click", "Clic centrale") : t("Another button", "Un altro tasto");
    }

    columns: 2
    columnSpacing: 10
    Layout.fillWidth: true

    component Pane: Rectangle {
        Layout.fillWidth: true
        Layout.preferredWidth: 1
        implicitHeight: 168
        radius: 12
        color: area.look.controlColor
        border.color: area.look.veil
    }

    // reach and click
    Pane {
        id: field
        Accessible.role: Accessible.Graphic
        Accessible.name: area.t("A dot to click", "Un pallino da centrare")
        // where the dot is, of the room there is for it
        property real across: 0.5
        property real down: 0.42
        MouseArea {
            id: hand
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
            onPressed: mouse => {
                area.last = area.nameOf(mouse.button, false);
                const dx = mouse.x - (dot.x + dot.width / 2), dy = mouse.y - (dot.y + dot.height / 2);
                if (mouse.button === Qt.LeftButton && Math.hypot(dx, dy) <= dot.width / 2 + 4) {
                    ++area.hits;
                    ring.x = dot.x;
                    ring.y = dot.y;
                    burst.restart();
                    // (far enough from here to be a movement)
                    const was = field.across;
                    field.across = (was + 0.3 + Math.random() * 0.4) % 1;
                    field.down = Math.random();
                }
            }
            onDoubleClicked: mouse => area.last = area.nameOf(mouse.button, true)
        }
        Rectangle {
            id: ring
            width: dot.width
            height: width
            radius: width / 2
            color: "transparent"
            border.color: area.look.accent
            border.width: 2
            opacity: 0
            ParallelAnimation {
                id: burst
                NumberAnimation { target: ring; property: "scale"; from: 1; to: 2.2; duration: Kirigami.Units.longDuration * 2; easing.type: Easing.OutCubic }
                NumberAnimation { target: ring; property: "opacity"; from: 0.9; to: 0; duration: Kirigami.Units.longDuration * 2 }
            }
        }
        Rectangle {
            id: dot
            width: 26
            height: 26
            radius: 13
            x: 14 + (field.width - width - 28) * field.across
            y: 14 + (field.height - height - 58) * field.down
            color: Qt.alpha(area.look.accent, 0.30)
            border.color: area.look.accent
            border.width: 2
            Rectangle { anchors.centerIn: parent; width: 8; height: 8; radius: 4; color: area.look.accent }
        }
        RowLayout {
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom; leftMargin: 14; rightMargin: 14; bottomMargin: 10 }
            Hint {
                font: Kirigami.Theme.defaultFont
                wrapMode: Text.NoWrap
                elide: Text.ElideRight
                text: area.last.length > 0 ? area.last : area.t("Click the dot", "Fai clic sul pallino")
            }
            QQC2.Label { visible: area.hits > 0; text: area.hits; color: area.look.accent; font.weight: Font.DemiBold; Accessible.name: area.t("Dots reached: %1", "Pallini centrati: %1").arg(area.hits) }
        }
    }

    // scroll
    Pane {
        id: sheet
        property bool on
        // (the end of the page is seen coming)
        readonly property real end: Math.max(0, lines.height - view.height)
        property real at
        border.color: on ? area.look.accent : area.look.veil
        border.width: on ? 2 : 1
        Accessible.role: Accessible.Graphic
        Accessible.name: area.t("A page to scroll", "Una pagina da scorrere")
        Item {
            id: view
            anchors { fill: parent; margins: 3; bottomMargin: Math.max(36, below.height + 18) }
            clip: true
            Column {
                id: lines
                x: 14
                y: 12 - sheet.at
                spacing: 9
                bottomPadding: 14
                Repeater {
                    model: 60
                    delegate: Item {
                        id: line
                        required property int index
                        readonly property bool heading: index % 6 === 0
                        width: view.width - 28
                        height: heading ? (index > 0 ? 28 : 20) : 6
                        QQC2.Label {
                            id: number
                            visible: line.heading
                            anchors.bottom: parent.bottom
                            text: line.index / 6 + 1
                            color: area.look.accent
                            font.weight: Font.DemiBold
                            Accessible.ignored: true
                        }
                        Rectangle {
                            x: line.heading ? 26 : 0
                            y: line.heading ? number.y + (number.height - height) / 2 : 0
                            width: parent.width * (line.heading ? 0.42 : [0.92, 0.8, 0.97, 0.7, 0.55][line.index % 5])
                            height: line.heading ? 8 : 6
                            radius: height / 2
                            color: Qt.alpha(area.look.text, line.heading ? 0.42 : 0.20)
                        }
                    }
                }
            }
        }
        Rectangle {
            // where one is in it
            visible: sheet.on
            anchors.right: parent.right
            anchors.rightMargin: 6
            width: 4
            height: 30
            radius: 2
            y: 8 + (view.height - height - 10) * (sheet.end > 0 ? sheet.at / sheet.end : 0)
            color: area.look.accent
        }
        MouseArea {
            id: over
            anchors.fill: parent
            hoverEnabled: true
            onClicked: sheet.on = true
            onContainsMouseChanged: if (!containsMouse) sheet.on = false
            onWheel: wheel => {
                if (!sheet.on) {
                    wheel.accepted = false;
                    return;
                }
                const by = wheel.pixelDelta.y !== 0 ? wheel.pixelDelta.y : wheel.angleDelta.y / 120 * 54;
                sheet.at = Math.max(0, Math.min(sheet.end, sheet.at - by));
            }
        }
        Hint {
            id: below
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom; leftMargin: 14; rightMargin: 14; bottomMargin: 10 }
            font: Kirigami.Theme.defaultFont
            wrapMode: Text.NoWrap
            elide: Text.ElideRight
            text: sheet.on ? area.t("Now scroll", "Ora scorri") : area.t("Click here, then scroll", "Fai clic qui, poi scorri")
        }
    }
}
