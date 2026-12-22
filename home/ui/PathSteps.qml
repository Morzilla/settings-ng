/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Where one is on a guided path

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

RowLayout {
    id: row
    required property var page

    Layout.fillWidth: true
    spacing: Kirigami.Units.largeSpacing
    Accessible.role: Accessible.StaticText
    Accessible.focusable: true
    Accessible.name: !page ? "" : page.t("Step %1 of %2: %3", "Passo %1 di %2: %3").arg(page.step + 1).arg(page.steps.length).arg(page.steps[page.step])

    Connections {
        target: row.page
        function onArrived() {
            row.forceActiveFocus(Qt.OtherFocusReason);
            row.Accessible.announce(row.Accessible.name);
        }
    }

    Repeater {
        model: row.page?.steps ?? []
        delegate: RowLayout {
            id: item
            required property int index
            required property string modelData
            readonly property bool current: index === (row.page?.step ?? 0)
            readonly property bool past: index < (row.page?.step ?? 0) || (row.page?.done ?? false)
            spacing: 8
            Rectangle {
                implicitWidth: 26
                implicitHeight: 26
                radius: 13
                color: item.current || item.past ? (row.page?.accent ?? "transparent") : row.page?.cardColor ?? "transparent"
                border.width: item.current || item.past ? 0 : 1
                border.color: row.page?.hint ?? "transparent"
                opacity: item.past && !item.current ? 0.75 : 1
                QQC2.Label {
                    anchors.centerIn: parent
                    text: item.past ? "✓" : item.index + 1
                    font.weight: Font.DemiBold
                    color: item.current || item.past ? (row.page?.accentText ?? "transparent") : row.page?.hint ?? "transparent"
                    Accessible.ignored: true
                }
            }
            QQC2.Label {
                // (on a narrow window only the current step keeps its name)
                visible: item.current || (row.page?.wide ?? false)
                text: item.modelData
                font.weight: item.current ? Font.DemiBold : Font.Normal
                color: item.current ? Kirigami.Theme.textColor : row.page?.hint ?? "transparent"
                Accessible.ignored: true
            }
            Rectangle {
                visible: item.index < (row.page?.steps.length ?? 0) - 1
                implicitWidth: Kirigami.Units.gridUnit
                implicitHeight: 1
                color: row.page?.hint ?? "transparent"
                opacity: 0.5
            }
        }
    }
}
