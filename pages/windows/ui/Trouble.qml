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
        : kcm.error.what === "unsure" ? page.t("KWin, which looks after the windows, is not answering. Whether it did it is seen here as soon as it answers.", "KWin, che si occupa delle finestre, non risponde. Se l'ha fatto lo vedi qui appena risponde.")
        : kcm.error.what === "mixed" ? page.t("The new desktop should be there, but another program made one at the same moment and they cannot be told apart: this cannot be undone from here.", "La scrivania nuova dovrebbe esserci, ma nello stesso momento un altro programma ne ha fatta una e non si distinguono: da qui non si può annullare.")
        : kcm.error.what === "late" ? page.t("KWin is not answering. The setting is as before, and the effect follows as soon as it answers.", "KWin non risponde. L'impostazione è come prima, e l'effetto la segue appena risponde.")
        : kcm.error.what === "half" ? page.t("KWin could not do it, and not everything could be put back: the switch shows how it is now.", "KWin non ci è riuscito, e non tutto si è potuto rimettere com'era: l'interruttore mostra com'è adesso.")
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
