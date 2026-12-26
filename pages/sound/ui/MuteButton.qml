/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Quiet, or not: the button beside a volume

import QtQuick
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami

QQC2.ToolButton {
    id: button
    required property var page
    // what has "volume" and "muted"
    property var target
    property bool listens
    // whose it is, for who hears it
    property string whose
    implicitWidth: 34
    implicitHeight: 34
    icon.name: checked ? (listens ? "microphone-sensitivity-muted-symbolic" : "audio-volume-muted-symbolic") : listens ? "microphone-sensitivity-high-symbolic" : "audio-volume-high-symbolic"
    icon.color: checked ? page.look.bad : page.look.text
    checkable: true
    enabled: target !== null && target !== undefined
    onToggled: target.muted = checked
    // (a press takes away what a binding on "checked" would follow)
    Binding { target: button; property: "checked"; value: button.target?.muted ?? false; restoreMode: Binding.RestoreNone }
    Keys.onReturnPressed: click()
    Keys.onEnterPressed: click()
    readonly property string does: listens ? (checked ? page.t("Turn the microphone on", "Accendi il microfono") : page.t("Turn the microphone off", "Spegni il microfono"))
                                           : checked ? page.t("Let it be heard again", "Fai sentire di nuovo") : page.t("Mute", "Silenzia")
    Accessible.name: whose.length > 0 ? whose + ": " + does : does
    QQC2.ToolTip.text: does
    QQC2.ToolTip.visible: hovered
    QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
}
