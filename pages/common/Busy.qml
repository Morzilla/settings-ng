/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The turning wheel beside what is being done. Almost never seen, and every row has one: made only when it turns

import QtQuick
import QtQuick.Controls as QQC2

Loader {
    property bool turning
    property int size: 22

    active: turning
    visible: turning
    width: size
    height: size
    sourceComponent: QQC2.BusyIndicator {
        implicitWidth: size
        implicitHeight: size
    }
}
