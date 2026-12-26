/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The number that KWin writes on a screen when one asks for it

import QtQuick
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami

Rectangle {
    id: badge
    property int number
    property bool lit: true
    implicitWidth: Math.max(implicitHeight, digits.implicitWidth + 12)
    implicitHeight: digits.implicitHeight + 6
    radius: height / 2
    // (white is to be read on both)
    color: lit ? "#2f6cb4" : "#5b6478"
    QQC2.Label { id: digits; anchors.centerIn: parent; text: badge.number; color: "white"; font.weight: Font.Bold }
}
