/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A colour to choose. "wheel": every colour, for the button that opens the choice of one's own

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Shapes
import org.kde.kirigami as Kirigami

QQC2.AbstractButton {
    id: swatch
    property color colour
    property bool chosen
    property bool wheel
    implicitWidth: 36
    implicitHeight: 36
    padding: 0
    hoverEnabled: true
    Accessible.role: wheel ? Accessible.Button : Accessible.RadioButton
    Accessible.name: text
    Accessible.checkable: !wheel
    Accessible.checked: chosen
    QQC2.ToolTip.text: text
    QQC2.ToolTip.visible: hovered || visualFocus
    QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
    Keys.onRightPressed: nextItemInFocusChain(true)?.forceActiveFocus(Qt.TabFocusReason)
    Keys.onLeftPressed: nextItemInFocusChain(false)?.forceActiveFocus(Qt.BacktabFocusReason)
    Keys.onReturnPressed: click()
    Keys.onEnterPressed: click()

    Look { id: look; around: swatch }

    background: Rectangle {
        radius: width / 2
        color: "transparent"
        border.width: swatch.chosen || swatch.visualFocus ? 2 : swatch.hovered ? 1 : 0
        border.color: swatch.chosen ? (swatch.wheel ? look.accent : swatch.colour) : Qt.alpha(look.text, 0.7)
    }
    contentItem: Item {
        Rectangle {
            visible: !swatch.wheel || swatch.chosen
            anchors.centerIn: parent
            width: 26
            height: 26
            radius: 13
            color: swatch.colour
            border.color: Qt.alpha(look.text, 0.18)
        }
        Shape {
            visible: swatch.wheel && !swatch.chosen
            anchors.centerIn: parent
            width: 26
            height: 26
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeWidth: -1
                fillGradient: ConicalGradient {
                    centerX: 13
                    centerY: 13
                    GradientStop { position: 0; color: "#e9576a" }
                    GradientStop { position: 0.17; color: "#e8b93d" }
                    GradientStop { position: 0.34; color: "#58c46a" }
                    GradientStop { position: 0.5; color: "#3cc0c4" }
                    GradientStop { position: 0.67; color: "#5a86ea" }
                    GradientStop { position: 0.84; color: "#b06ae0" }
                    GradientStop { position: 1; color: "#e9576a" }
                }
                PathAngleArc { centerX: 13; centerY: 13; radiusX: 13; radiusY: 13; startAngle: 0; sweepAngle: 360 }
            }
        }
        Kirigami.Icon {
            visible: swatch.chosen || swatch.wheel
            anchors.centerIn: parent
            width: 16
            height: 16
            source: swatch.chosen ? "checkmark-symbolic" : "list-add-symbolic"
            isMask: true
            // (light or dark, whichever is read on the colour)
            color: swatch.chosen && 0.3 * swatch.colour.r + 0.59 * swatch.colour.g + 0.11 * swatch.colour.b > 0.62 ? "#26282c" : "white"
        }
    }
}
