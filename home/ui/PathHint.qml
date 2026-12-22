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
    required property var page
    Layout.fillWidth: true
    wrapMode: Text.Wrap
    color: page?.hint ?? "transparent"
    font: Kirigami.Theme.smallFont
}
