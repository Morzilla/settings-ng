/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// What went wrong with a change, in the card where it was asked for; to put away once read

import QtQuick
import QtQuick.Controls as QQC2

Notice {
    id: trouble
    required property NgPage page
    // see NgClockPage::busy
    property string what
    // what is still there of what one had done
    property string rest
    readonly property string why: kcm.trouble.what === what ? kcm.trouble.why ?? "" : ""
    visible: why.length > 0
    tint: why === "refused" ? page.look.accent : page.look.warning
    icon: why === "refused" ? "dialog-information-symbolic" : "dialog-warning-symbolic"
    text: {
        const t = page.t;
        const said = why === "refused" ? t("The password was not given, or was not the right one: nothing has changed.", "La password non è arrivata, o non era quella giusta: non è cambiato niente.")
                   : why === "agent" ? t("The window that asks for the password did not open: nothing has changed.", "La finestra che chiede la password non si è aperta: non è cambiato niente.")
                   : why === "auto" ? t("The network is still setting the clock: wait a moment, and try again.", "L'orologio si sta ancora regolando da solo: aspetta un momento e riprova.")
                   : why === "gone" ? t("The computer did not answer: look above at how it is now.", "Il computer non ha risposto: guarda qui sopra com'è adesso.")
                   : t("It did not work: it is as before.", "Non ha funzionato: è tutto come prima.");
        return rest.length > 0 ? said + " " + rest : said;
    }
    QQC2.ToolButton {
        icon.name: "window-close-symbolic"
        Accessible.name: trouble.page.t("Close", "Chiudi")
        QQC2.ToolTip.text: Accessible.name
        QQC2.ToolTip.visible: hovered
        onClicked: kcm.dismiss()
    }
}
