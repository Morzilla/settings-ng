/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// What to do on the device itself: a small glyph and a line

import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

RowLayout {
    id: tip
    property string icon
    property alias text: words.text
    Layout.fillWidth: true
    spacing: 10
    Look { id: look; around: tip }
    Kirigami.Icon { Layout.alignment: Qt.AlignTop; implicitWidth: 18; implicitHeight: 18; source: tip.icon; isMask: true; color: look.hint }
    Hint { id: words }
}
