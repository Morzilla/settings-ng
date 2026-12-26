/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The choice among pictures of the page "Look", which who listens to the page hears as chosen from the start (see PictureSwitch)

import QtQuick

Choice {
    checkable: true
    checked: chosen
    onClicked: checked = Qt.binding(() => chosen)
}
