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
    // the names of the choices, as the page says them
    property var words: ({})
    readonly property var last: kcm.undoable
    readonly property string name: last.name ?? ""
    readonly property bool wrong: kcm.error.place === "undo"
    function yes(on, off) {
        return last.value === "true" ? on : off;
    }
    readonly property string what: {
        const value = last.value ?? "";
        switch (last.what) {
        case "oneClick": return yes(page.t("One click opens", "Si apre con un clic"), page.t("Two clicks open", "Si apre con due clic"));
        case "top": return yes(page.t("A window dragged to the top fills the screen", "Una finestra trascinata in alto riempie lo schermo"), page.t("A window dragged to the top stays as it is", "Una finestra trascinata in alto resta com'è"));
        case "side": return yes(page.t("A window dragged to a side takes half the screen", "Una finestra trascinata di lato prende metà schermo"), page.t("A window dragged to a side stays as it is", "Una finestra trascinata di lato resta com'è"));
        case "titleClick": return page.t("Double click on the title: %1", "Doppio clic sul titolo: %1").arg(words.titleClick(value));
        case "focus": return page.t("You choose the window to type in: %1", "Scegli la finestra in cui scrivere: %1").arg(words.focus(value));
        case "raise": return yes(page.t("The window under the pointer comes in front", "La finestra sotto il puntatore viene davanti"), page.t("The window under the pointer stays where it is", "La finestra sotto il puntatore resta dov'è"));
        case "placement": return page.t("New windows: %1", "Finestre nuove: %1").arg(words.placement(value).toLowerCase());
        case "corner": {
            const at = value.indexOf("/");
            return page.t("%1: %2", "%1: %2").arg(words.place(Number(value.slice(0, at)))).arg(words.action(value.slice(at + 1)));
        }
        case "added": return page.t("“%1” is a new desktop", "«%1» è una scrivania nuova").arg(name);
        case "renamed": return page.t("“%1” is now “%2”", "«%1» ora è «%2»").arg(value).arg(name);
        case "removed": return page.t("“%1” is gone; its windows are on “%2”", "«%1» non c'è più; le sue finestre sono su «%2»").arg(name).arg(value);
        case "rows": return value === "1" ? page.t("Desktops in one row", "Scrivanie su una fila") : page.t("Desktops in %1 rows", "Scrivanie su %1 file").arg(value);
        case "layout": return page.t("With Alt+Tab: %1", "Con Alt+Tab: %1").arg(words.layout(value));
        case "layoutShown": return yes(page.t("The windows are shown while you change", "Le finestre si vedono mentre cambi"), page.t("Nothing is shown while you change", "Mentre cambi non si vede niente"));
        case "minimized": return value === "0" ? page.t("With Alt+Tab, minimised windows too", "Con Alt+Tab, anche le finestre ridotte a icona") : page.t("With Alt+Tab, no minimised windows", "Con Alt+Tab, senza le finestre ridotte a icona");
        case "otherDesktops": return value === "0" ? page.t("With Alt+Tab, windows of every desktop", "Con Alt+Tab, le finestre di ogni scrivania") : page.t("With Alt+Tab, only the windows of this desktop", "Con Alt+Tab, solo le finestre di questa scrivania");
        case "wobbly": return yes(page.t("Windows wobble when moved", "Le finestre ondeggiano quando le sposti"), page.t("Windows do not wobble", "Le finestre non ondeggiano"));
        case "dim": return yes(page.t("The windows behind are darker", "Le finestre dietro sono più scure"), page.t("The windows behind are not darker", "Le finestre dietro non sono più scure"));
        case "blur": return yes(page.t("What is behind the glass is blurred", "Quello che sta dietro al vetro è sfocato"), page.t("What is behind the glass is not blurred", "Quello che sta dietro al vetro non è sfocato"));
        case "animations": return page.t("Animations: %1", "Animazioni: %1").arg(words.speed(Number(value)));
        }
        return "";
    }

    readonly property string trouble: {
        switch (kcm.error.what) {
        case "kwin": return page.t("It could not be put back: KWin, which looks after the windows, did not do it.", "Non si è potuto rimettere com'era: KWin, che si occupa delle finestre, non l'ha fatto.");
        case "unsure": return page.t("KWin, which looks after the windows, is not answering. Whether it was put back is seen here as soon as it answers.", "KWin, che si occupa delle finestre, non risponde. Se è tornato com'era lo vedi qui appena risponde.");
        case "mixed": return page.t("The desktop should be back, but another program made one at the same moment and they cannot be told apart: what was done to it before cannot be undone any more.", "La scrivania dovrebbe essere tornata, ma nello stesso momento un altro programma ne ha fatta una e non si distinguono: quello che le era stato fatto prima non si può più annullare.");
        case "few": return page.t("The rows stay as they are: there are fewer desktops now than there were rows.", "Le file restano così: adesso le scrivanie sono meno delle file di prima.");
        case "rows": return page.t("The desktop is back, but not the rows it was in: KWin did not put them back.", "La scrivania è tornata, ma le file no: KWin non le ha rimesse com'erano.");
        case "late": return page.t("The setting is as before, but KWin is not answering: the effect follows as soon as it does.", "L'impostazione è come prima, ma KWin non risponde: l'effetto la segue appena risponde.");
        case "half": return page.t("The setting is as before, but KWin did not do the same with the effect: the switch shows how it is now.", "L'impostazione è come prima, ma KWin non ha fatto lo stesso con l'effetto: l'interruttore mostra com'è adesso.");
        }
        return page.t("It could not be put back: the file cannot be written.", "Non si è potuto rimettere com'era: il file non si può scrivere.");
    }

    // the keyboard was on a button, and the bar goes away
    signal leaving()
    function after(keyboard, deed) {
        deed();
        if (keyboard) {
            (wrong ? close : what.length > 0 ? back : null)?.forceActiveFocus(Qt.TabFocusReason);
            if (!visible) {
                leaving();
            }
        }
    }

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
        text: !bar.wrong ? bar.what : bar.trouble
        Hint {
            visible: (bar.last.count ?? 0) > 1 && !bar.wrong
            Layout.fillWidth: false
            wrapMode: Text.NoWrap
            text: bar.page.t("%1 changes", "%1 modifiche").arg(bar.last.count)
        }
        QQC2.ToolButton {
            id: close
            visible: bar.wrong
            icon.name: "window-close-symbolic"
            Accessible.name: bar.page.t("Close", "Chiudi")
            QQC2.ToolTip.text: Accessible.name
            QQC2.ToolTip.visible: hovered
            Keys.onReturnPressed: click()
            Keys.onEnterPressed: click()
            onClicked: bar.after(visualFocus, () => kcm.dismissError())
        }
        QQC2.Button {
            id: back
            // (not beside the bad news: it would take back something that is not told)
            visible: bar.what.length > 0 && !bar.wrong
            icon.name: "edit-undo-symbolic"
            text: bar.page.t("Undo", "Annulla")
            Accessible.description: bar.what
            Keys.onReturnPressed: click()
            Keys.onEnterPressed: click()
            onClicked: bar.after(visualFocus, () => kcm.undo(bar.last.number))
        }
    }
}
