/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// What went wrong, beside what one was changing, to put away once read

import QtQuick
import QtQuick.Controls as QQC2

Notice {
    id: wrong
    required property var page
    property string at
    visible: kcm.error.length > 0 && kcm.errorAt === at
    tint: page.look.bad
    text: kcm.error === "write" ? page.t("It could not be saved: the settings file cannot be written.", "Non si è potuto salvare: il file delle impostazioni non si può scrivere.")
        : kcm.error === "end" && kcm.silence.how === "asking" ? page.t("The panel does not answer: it is not known whether the silence is over.", "Il pannello non risponde: non si sa se il silenzio è finito.")
        : kcm.error === "end" ? page.t("The silence is still on: end it from the notifications' icon in the panel, or close the program that asked for it.", "Il silenzio c'è ancora: toglilo dall'icona delle notifiche nel pannello, o chiudi il programma che l'ha chiesto.")
                              : page.t("It did not go: who shows the notifications has not taken it.", "Non è partita: chi mostra le notifiche non l'ha presa.")
    QQC2.ToolButton {
        icon.name: "window-close-symbolic"
        Accessible.name: wrong.page.t("Close", "Chiudi")
        QQC2.ToolTip.text: Accessible.name
        QQC2.ToolTip.visible: hovered
        onClicked: kcm.dismissError()
    }
}
