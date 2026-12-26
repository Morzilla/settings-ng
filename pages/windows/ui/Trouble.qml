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
    text: kcm.error.what === "kwin" ? page.t("KWin, which looks after the windows, did not do it. Nothing has changed.", "KWin, che si occupa delle finestre, non l'ha fatto. Non è cambiato niente.")
        : kcm.error.what === "effect" ? page.t("KWin could not do it with this graphics card, or with this version of the effect. All is as before.", "KWin non ci riesce con questa scheda grafica, o con questa versione dell'effetto. Tutto è come prima.")
        : kcm.error.what === "locked" ? page.t("Who manages this computer has fixed it: it cannot be changed here.", "L'ha fissato chi gestisce questo computer: qui non si può cambiare.")
                                      : page.t("It could not be saved: the file cannot be written. Nothing has changed.", "Non si è potuto salvare: il file non si può scrivere. Non è cambiato niente.")
    QQC2.ToolButton {
        icon.name: "window-close-symbolic"
        Accessible.name: trouble.page.t("Close", "Chiudi")
        QQC2.ToolTip.text: Accessible.name
        QQC2.ToolTip.visible: hovered
        onClicked: kcm.dismissError()
    }
}
