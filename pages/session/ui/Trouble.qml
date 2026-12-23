/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// What went wrong with a change, where it was made; to put away once read

import QtQuick
import QtQuick.Controls as QQC2

Notice {
    id: trouble
    required property NgPage page
    property string place
    visible: kcm.error.place === place && place.length > 0
    tint: page.look.bad
    text: page.t("It could not be saved: the file cannot be written. Nothing has changed.", "Non si è potuto salvare: il file non si può scrivere. Non è cambiato niente.")
    QQC2.ToolButton {
        icon.name: "window-close-symbolic"
        Accessible.name: trouble.page.t("Close", "Chiudi")
        QQC2.ToolTip.text: Accessible.name
        QQC2.ToolTip.visible: hovered
        onClicked: kcm.dismissError()
    }
}
