/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// What went wrong with a change, in the card where it was made; to put away once read

import QtQuick
import QtQuick.Controls as QQC2

Notice {
    id: trouble
    required property NgPage page
    property string place
    readonly property string what: kcm.error.place === place ? kcm.error.what ?? "" : ""
    visible: what.length > 0
    tint: page.look.bad
    text: what === "write" ? page.t("It could not be saved: the settings file cannot be written.", "Non si è potuto salvare: il file delle impostazioni non si può scrivere.")
                           : page.t("It is saved, but the desktop has not taken it: it may take a new login to act.", "È salvato, ma il desktop non l'ha preso: potrebbe valere dal prossimo accesso.")
    QQC2.ToolButton {
        icon.name: "window-close-symbolic"
        Accessible.name: trouble.page.t("Close", "Chiudi")
        QQC2.ToolTip.text: Accessible.name
        QQC2.ToolTip.visible: hovered
        onClicked: kcm.dismissError()
    }
}
