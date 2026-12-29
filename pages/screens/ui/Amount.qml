/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A setting of the chosen screen from nothing to all, that acts while it is dragged: all of that is one change

import QtQuick

ThickSlider {
    id: amount
    property string setting
    property real now
    percent: Math.round(now * 100)
    onMoved: percent => {
        if (dragging) {
            kcm.hold(true);
        }
        kcm.set(page.its.name, setting, percent / 100);
    }
    onDraggingChanged: if (!dragging) kcm.hold(false)
}
