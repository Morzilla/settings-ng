/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Light, dark or by the hour: one of the three, all in a row

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Rectangle {
    id: choice
    required property var page
    property string chosen
    readonly property var look: page.paint
    signal asked(string mode)

    implicitWidth: row.implicitWidth + 6
    implicitHeight: row.implicitHeight + 6
    radius: height / 2
    color: look.line
    Accessible.role: Accessible.Grouping
    Accessible.name: page.t("Look", "Aspetto")

    RowLayout {
        id: row
        anchors.fill: parent
        anchors.margins: 3
        spacing: 2
        Repeater {
            model: [
                { mode: "light", name: choice.page.t("Light", "Chiaro"), glyph: "display-brightness-high-symbolic", other: "weather-clear-symbolic" },
                { mode: "dark", name: choice.page.t("Dark", "Scuro"), glyph: "weather-clear-night-symbolic", other: "" },
                { mode: "auto", name: choice.page.t("Auto", "Auto"), glyph: "preferences-desktop-theme-global-symbolic", other: "" }
            ]
            delegate: QQC2.AbstractButton {
                id: one
                required property var modelData
                readonly property bool chosen: choice.chosen === modelData.mode
                objectName: "look-" + modelData.mode
                Layout.fillWidth: true
                implicitWidth: inside.implicitWidth + 24
                implicitHeight: Math.max(30, inside.implicitHeight + 8)
                hoverEnabled: true
                onClicked: choice.asked(modelData.mode)
                Keys.onReturnPressed: click()
                Keys.onEnterPressed: click()
                Accessible.name: modelData.name
                Accessible.role: Accessible.RadioButton
                Accessible.checkable: true
                Accessible.checked: chosen
                background: Item {
                    Rectangle { anchors.fill: parent; radius: height / 2; visible: one.hovered && !one.chosen; color: choice.look.line }
                    Glow {
                        anchors.fill: parent
                        radius: height / 2
                        from: choice.look.litFrom
                        to: choice.look.litTo
                        border.color: choice.look.litEdge
                        opacity: one.chosen ? 1 : 0
                        Behavior on opacity { NumberAnimation { duration: Kirigami.Units.longDuration } }
                    }
                    FocusRing { shown: one.visualFocus; around: one.height / 2 }
                }
                contentItem: Item {
                    implicitWidth: inside.implicitWidth
                    implicitHeight: inside.implicitHeight
                    RowLayout {
                        id: inside
                        anchors.centerIn: parent
                        spacing: 6
                        Kirigami.Icon { implicitWidth: 14; implicitHeight: 14; source: one.modelData.glyph; fallback: one.modelData.other; isMask: true; color: choice.look.ink }
                        QQC2.Label { text: one.modelData.name; color: choice.look.ink; textFormat: Text.PlainText; font.weight: one.chosen ? Font.DemiBold : Font.Normal }
                    }
                }
            }
        }
    }
}
