/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// What was changed a moment ago, and the button that puts it back: at the foot of the page, in sight wherever one is, so that
// nothing moves under the pointer

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Item {
    id: bar
    required property NgPage page
    readonly property var last: kcm.undoable
    readonly property string name: last.name ?? ""
    readonly property bool wrong: kcm.error.place === "undo"
    readonly property string what: {
        switch (last.what) {
        case "added": return page.t("%1 now starts by itself", "%1 ora parte da solo").arg(name);
        case "on": return page.t("%1 starts by itself again", "%1 parte di nuovo da solo").arg(name);
        case "off": return page.t("%1 does not start by itself any more", "%1 non parte più da solo").arg(name);
        case "removed": return page.t("%1 is off the list", "%1 non è più nell'elenco").arg(name);
        case "restored": return page.t("%1 is as it was at first", "%1 è tornato com'era in origine").arg(name);
        case "allowed": return page.t("%1 may run now", "%1 ora si può avviare").arg(name);
        case "wait": return page.t("%1 waits before starting", "%1 aspetta prima di partire").arg(name);
        case "nowait": return page.t("%1 starts at once", "%1 parte subito").arg(name);
        case "mode": return page.t("When you log in: %1", "Quando accedi: %1").arg(name === "previous" ? page.t("As you left it", "Come l'hai lasciato")
                                                                                  : name === "saved" ? page.t("Always the same", "Sempre gli stessi") : page.t("Nothing", "Niente"));
        case "never": return page.t("%1 will not open again", "%1 non si riaprirà").arg(name);
        case "again": return page.t("%1 can open again", "%1 può riaprirsi").arg(name);
        case "ask": return page.t("You are asked before leaving", "Ti viene chiesto prima di uscire");
        case "noask": return page.t("You are not asked before leaving any more", "Non ti viene più chiesto prima di uscire");
        }
        return "";
    }

    // the keyboard was on the button, and the bar goes away: back to what was changed ("place", as for the errors)
    signal leaving(string place)

    visible: what.length > 0 || wrong
    implicitHeight: visible ? strip.implicitHeight + 2 * Kirigami.Units.largeSpacing : 0

    Notice {
        id: strip
        anchors.fill: parent
        anchors.leftMargin: bar.page.leftPadding
        anchors.rightMargin: Kirigami.Units.gridUnit * 1.5
        anchors.topMargin: Kirigami.Units.largeSpacing
        anchors.bottomMargin: Kirigami.Units.largeSpacing
        icon: bar.wrong ? "dialog-warning-symbolic" : "checkmark-symbolic"
        tint: bar.wrong ? bar.page.look.bad : bar.page.look.accent
        text: bar.wrong ? bar.page.t("It could not be put back: the file cannot be written.", "Non si è potuto rimettere com'era: il file non si può scrivere.") : bar.what
        Hint {
            visible: (bar.last.count ?? 0) > 1 && !bar.wrong
            Layout.fillWidth: false
            wrapMode: Text.NoWrap
            text: bar.page.t("%1 changes", "%1 modifiche").arg(bar.last.count)
        }
        QQC2.Button {
            visible: bar.what.length > 0
            icon.name: "edit-undo-symbolic"
            text: bar.page.t("Undo", "Annulla")
            Accessible.description: bar.what
            Keys.onReturnPressed: click()
            Keys.onEnterPressed: click()
            onClicked: {
                const place = bar.last.place ?? "";
                const keyboard = visualFocus;
                kcm.undo(bar.last.number);
                if (keyboard && !bar.visible) {
                    bar.leaving(place);
                }
            }
        }
    }
}
