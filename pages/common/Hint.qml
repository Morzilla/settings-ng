/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Secondary text

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

QQC2.Label {
    id: hint
    Layout.fillWidth: true
    wrapMode: Text.Wrap
    textFormat: Text.PlainText
    font: Kirigami.Theme.smallFont
    color: look.hint
    Look { id: look; around: hint }
}
