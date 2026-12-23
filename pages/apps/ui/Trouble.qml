/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// What went wrong with a choice, beside where it was made; to put away once read

import QtQuick
import QtQuick.Controls as QQC2

Notice {
    id: trouble
    required property NgPage page
    property string place
    readonly property string what: kcm.error.place === place ? kcm.error.what ?? "" : ""
    visible: what.length > 0
    tint: page.look.bad
    text: what === "overruled" ? page.t("It is saved, but another list (%1, in your settings folder) names a different app for this desktop, and that one counts.",
                                        "È salvato, ma un altro elenco (%1, nella tua cartella delle impostazioni) indica un'app diversa per questo desktop, e vale quello.").arg(kcm.error.file)
        : what === "partly" ? page.t("Done, but not everywhere: %1, in your settings folder, cannot be written, and some programs go by that file.",
                                     "Fatto, ma non dappertutto: %1, nella tua cartella delle impostazioni, non si può scrivere, e alcuni programmi guardano quel file.").arg(kcm.error.file)
                               : page.t("It could not be saved: the file with your choices cannot be written.", "Non si è potuto salvare: il file con le tue scelte non si può scrivere.")
    QQC2.ToolButton {
        icon.name: "window-close-symbolic"
        Accessible.name: trouble.page.t("Close", "Chiudi")
        QQC2.ToolTip.text: Accessible.name
        QQC2.ToolTip.visible: hovered
        onClicked: kcm.dismissError()
    }
}
