/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A ground that goes from the blue to the violet, from one side to the other

import QtQuick

Rectangle {
    property color from
    property color to
    gradient: Gradient {
        orientation: Gradient.Horizontal
        GradientStop { position: 0; color: from }
        GradientStop { position: 1; color: to }
    }
}
