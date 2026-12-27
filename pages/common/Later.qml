/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// What is closed until one opens it ("For those who need more"): made the first time it is opened, not with the page, and
// kept from then on. `Later { shown: card.open; sourceComponent: … }`

import QtQuick
import QtQuick.Layouts

Loader {
    property bool shown
    property bool wanted

    Layout.fillWidth: true
    visible: shown
    active: wanted
    onShownChanged: if (shown) wanted = true
}
