/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// What was changed a moment ago, and the button that puts it back: in the card where it was changed

import QtQuick
import QtQuick.Controls as QQC2

Notice {
    id: strip
    required property NgPage page
    property string place
    readonly property var last: kcm.undoable
    readonly property string name: last.name ?? ""
    signal undone(bool byKeys)

    // what the page says already elsewhere, with its own way back
    property bool covered

    visible: last.place === place && !covered
    onVisibleChanged: if (visible) page.reveal(strip)
    icon: "edit-undo-symbolic"
    tint: page.look.accent
    text: (last.count ?? 0) < 2 ? what : what.replace(/\.$/, "") + " " + page.t("(%1 changes can be undone, one at a time)", "(puoi annullare %1 modifiche, una alla volta)").arg(last.count)
    readonly property string what: {
        switch (last.what) {
        case "added": return page.t("Added: %1", "Aggiunta: %1").arg(name);
        case "removed": return page.t("Removed: %1", "Tolta: %1").arg(name);
        case "moved": return page.t("Moved: %1", "Spostata: %1").arg(name);
        case "keys": return page.t("The keys to change language are others now.", "I tasti per cambiare lingua ora sono altri.");
        case "mode": return page.t("Changed where the language holds.", "Hai cambiato dove vale la lingua scelta.");
        case "compose": return page.t("The key for special characters is another now.", "Il tasto per i caratteri speciali ora è un altro.");
        case "caps": return page.t("Caps Lock does something else now.", "Bloc Maiusc ora fa un'altra cosa.");
        }
        return "";
    }
    QQC2.Button {
        icon.name: "edit-undo-symbolic"
        text: strip.page.t("Undo", "Annulla")
        Accessible.description: strip.text
        Keys.onReturnPressed: click()
        Keys.onEnterPressed: click()
        onClicked: {
            const byKeys = visualFocus;
            if (kcm.undo()) {
                strip.undone(byKeys);
            }
        }
    }
}
