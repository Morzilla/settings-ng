/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A thing that is on or off: its switch, and all around it the way to its page. "on" is how things are, "toggled" what one
// asks for: if nothing comes of it, the switch goes back to how things are.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami

Item {
    id: pill
    required property var page
    property string name
    property string hint
    // the hint is of something that went wrong: all of it is to be read
    property bool wrong
    property string glyph
    property color tint
    property bool on
    property bool switchable: true
    readonly property var look: page.paint
    signal toggled(bool on)
    signal opened()

    function takeFocus(reason) {
        toggle.forceActiveFocus(reason);
    }
    function settle() {
        toggle.checked = Qt.binding(() => pill.on);
    }

    Layout.fillWidth: true
    Layout.fillHeight: true // (as high as the one beside it)
    implicitWidth: 220
    implicitHeight: Math.max(54, row.implicitHeight + 14)

    QQC2.AbstractButton {
        id: whole
        objectName: pill.objectName + "Open"
        anchors.fill: parent
        hoverEnabled: true
        onClicked: pill.opened()
        Keys.onReturnPressed: click()
        Keys.onEnterPressed: click()
        Accessible.name: pill.page.t("%1: open its page", "%1: apri la sua pagina").arg(pill.name)
        Accessible.description: pill.hint
        background: Item {
            Rectangle {
                anchors.fill: parent
                radius: 27
                color: whole.hovered ? pill.look.hover : pill.look.panel
                border.color: pill.look.line
            }
            Glow {
                anchors.fill: parent
                radius: 27
                from: pill.look.litFrom
                to: pill.look.litTo
                border.color: pill.look.litEdge
                opacity: pill.on ? 1 : 0
                Behavior on opacity { NumberAnimation { duration: Kirigami.Units.longDuration } }
            }
            FocusRing { shown: whole.visualFocus; around: 27 }
        }
    }
    RowLayout {
        id: row
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: 10
        anchors.rightMargin: 12
        spacing: 11
        HomeTile {
            size: 34
            round: true
            icon: pill.glyph
            tint: pill.on ? pill.tint : pill.look.off
            Behavior on tint { ColorAnimation { duration: Kirigami.Units.longDuration } }
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            QQC2.Label { Layout.fillWidth: true; text: pill.name; color: pill.look.ink; textFormat: Text.PlainText; font.weight: Font.DemiBold; elide: Text.ElideRight }
            QQC2.Label {
                id: words
                Layout.fillWidth: true
                visible: text.length > 0
                text: pill.hint
                textFormat: Text.PlainText
                font: pill.look.small
                color: pill.on ? pill.look.ink : pill.look.soft
                wrapMode: Text.Wrap
                maximumLineCount: pill.wrong ? 5 : 2
                elide: Text.ElideRight
                QQC2.ToolTip.visible: truncated && (whole.hovered || whole.visualFocus || toggle.visualFocus)
                QQC2.ToolTip.text: text
                QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
            }
        }
        T.Switch {
            id: toggle
            objectName: pill.objectName + "Switch"
            implicitWidth: 40
            implicitHeight: 22
            checked: pill.on
            enabled: pill.switchable
            opacity: enabled ? 1 : 0.45
            hoverEnabled: true
            Accessible.name: pill.name
            Accessible.description: pill.hint
            Keys.onReturnPressed: click()
            Keys.onEnterPressed: click()
            onToggled: {
                pill.toggled(checked);
                pill.settle();
            }
            indicator: Item {
                anchors.fill: parent
                Rectangle { anchors.fill: parent; radius: height / 2; color: pill.look.track }
                Glow {
                    anchors.fill: parent
                    radius: height / 2
                    from: pill.look.solidFrom
                    to: pill.look.solidTo
                    opacity: toggle.checked ? 1 : 0
                    Behavior on opacity { NumberAnimation { duration: Kirigami.Units.shortDuration } }
                }
                Rectangle {
                    x: 2 + toggle.visualPosition * (parent.width - width - 4)
                    y: 2
                    width: 18
                    height: 18
                    radius: 9
                    color: pill.look.knob
                    border.color: Qt.rgba(0.04, 0.08, 0.2, 0.10)
                    Behavior on x { enabled: !toggle.pressed; NumberAnimation { duration: Kirigami.Units.shortDuration; easing.type: Easing.InOutQuad } }
                }
                FocusRing { shown: toggle.visualFocus; around: 11 }
            }
        }
    }
}
