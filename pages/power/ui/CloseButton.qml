/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The cross that puts a message away

import QtQuick
import QtQuick.Controls as QQC2

QQC2.ToolButton {
    required property NgPage page
    icon.name: "window-close-symbolic"
    Accessible.name: page.t("Close", "Chiudi")
    QQC2.ToolTip.text: Accessible.name
    QQC2.ToolTip.visible: hovered
}
