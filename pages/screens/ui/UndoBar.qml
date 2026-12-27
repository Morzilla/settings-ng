/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// What was changed a moment ago, and the button that puts it back: at the foot of the page, in sight wherever one is

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Item {
    id: bar
    required property var page
    readonly property var last: kcm.undoable
    readonly property string wrong: {
        switch (kcm.trouble) {
        case "refused": return page.t("The computer did not take this change: everything is as before.", "Il computer non ha accettato questa modifica: tutto è rimasto com'era.");
        case "guard": return page.t("What puts the screens back if something goes wrong did not start, so nothing was changed.", "Non è partito quello che rimette tutto a posto se qualcosa va storto: per prudenza non è cambiato niente.");
        case "back": return page.t("It could not go back by itself.", "Non è riuscito a tornare com'era da solo.");
        case "gone": return page.t("Everything is as before but the resolution: the screen no longer has the one it had.", "È tornato tutto com'era tranne la risoluzione: lo schermo non ha più quella di prima.");
        case "undo": return page.t("It could not be put back.", "Non si è potuto rimettere com'era.");
        case "off": return page.t("This is the only screen that is on: turn on another one first.", "È l'unico schermo acceso: prima accendine un altro.");
        }
        return "";
    }
    // it is back as it was, and why
    readonly property string wentBack: kcm.trouble === "wentBack" ? page.t("Nobody answered, so everything is as before.", "Nessuno ha risposto: è tornato tutto com'era.")
        : kcm.trouble === "unplugged" ? page.t("A screen was plugged in or unplugged, so everything is as before. If one is missing, it will be as before when it comes back.", "È stato collegato o scollegato uno schermo: è tornato tutto com'era. Se ne manca uno, sarà com'era quando lo ricolleghi.") : ""
    readonly property string what: {
        const name = last.name ? page.titleOf(page.screenOf(last.name)) : "";
        const about = (en, it) => name ? name + ": " + page.t(en, it) : page.t(en, it);
        switch (last.what) {
        case "on": return about("now on", "ora è acceso");
        case "off": return about("now off", "ora è spento");
        case "main": return about("now the main one", "ora è il principale");
        case "order": return page.t("The order of the screens has changed", "L'ordine degli schermi è cambiato");
        case "place": return page.t("The screens stand in another way", "Gli schermi stanno in un altro modo");
        case "beside": return page.t("The screens are side by side", "Gli schermi sono affiancati");
        case "same": return page.t("The same picture on every screen", "La stessa immagine su tutti gli schermi");
        case "only": return about("the only one on", "è l'unico acceso");
        case "copy": return about("shows another screen's picture", "mostra l'immagine di un altro schermo");
        case "noCopy": return about("has a desktop of its own again", "ha di nuovo un desktop suo");
        case "scale": return about("the size of things has changed", "la dimensione delle cose è cambiata");
        case "size": return about("the resolution has changed", "la risoluzione è cambiata");
        case "rate": case "vrr": return about("the smoothness has changed", "la fluidità è cambiata");
        case "rotation": case "autoRotate": return about("the orientation has changed", "l'orientamento è cambiato");
        case "brightness": case "autoBrightness": return about("the brightness has changed", "la luminosità è cambiata");
        case "hdr": return about("HDR has changed", "l'HDR è cambiato");
        case "edr": return about("the brighter lights have changed", "le luci più vive sono cambiate");
        case "sharpness": return about("the sharpness has changed", "la nitidezza è cambiata");
        case "ddc": return about("who sets the brightness has changed", "è cambiato chi regola la luminosità");
        case "tearingOn": case "tearingOff": return page.t("Games and full screen have changed", "Il comportamento a schermo intero è cambiato");
        case "xwaylandOn": case "xwaylandOff": return page.t("The size of older programs has changed", "La dimensione dei programmi più vecchi è cambiata");
        case undefined: return "";
        }
        return about("the colours have changed", "i colori sono cambiati");
    }

    readonly property int number: last.number ?? 0
    // (what follows at once is the same step, and is worth telling all the same)
    readonly property int news: last.news ?? 0
    // the last one that was put away
    property int closed: -1
    // after a while the words go, and the button stays
    property bool small
    readonly property bool aside: wrong.length > 0 || wentBack.length > 0
    readonly property Item shown: small && !aside ? short : strip
    onNumberChanged: small = false
    onAsideChanged: small = false
    onVisibleChanged: small = false

    // (while one is asked whether to keep it, there is nothing to undo yet)
    visible: kcm.question.until === undefined && (what.length > 0 && news !== closed || aside)
    implicitHeight: visible ? shown.implicitHeight + 2 * Kirigami.Units.largeSpacing : 0
    Timer { running: bar.visible && !bar.small && !bar.aside && !over.hovered && !undoing.visualFocus && !closing.visualFocus; interval: 20000; onTriggered: bar.small = true }
    HoverHandler { id: over }

    component Close: QQC2.ToolButton {
        icon.name: "window-close-symbolic"
        implicitWidth: 34
        implicitHeight: 34
        Accessible.name: bar.page.t("Hide this", "Nascondi")
        QQC2.ToolTip.text: Accessible.name
        QQC2.ToolTip.visible: hovered
        QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
        Keys.onReturnPressed: click()
        Keys.onEnterPressed: click()
        onClicked: bar.closed = bar.news
    }
    component Undo: QQC2.Button {
        icon.name: "edit-undo-symbolic"
        text: bar.page.t("Undo", "Annulla")
        Accessible.description: bar.what
        Keys.onReturnPressed: click()
        Keys.onEnterPressed: click()
        onClicked: kcm.undo(bar.number)
    }

    RowLayout {
        id: short
        visible: bar.shown === short
        anchors.verticalCenter: parent.verticalCenter
        anchors.right: parent.right
        anchors.rightMargin: Kirigami.Units.gridUnit * 1.5
        spacing: 4
        Undo { QQC2.ToolTip.text: bar.what; QQC2.ToolTip.visible: hovered; QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay }
        Close {}
    }

    Notice {
        id: strip
        visible: bar.shown === strip
        anchors.fill: parent
        anchors.leftMargin: bar.page.leftPadding
        anchors.rightMargin: Kirigami.Units.gridUnit * 1.5
        anchors.topMargin: Kirigami.Units.largeSpacing
        anchors.bottomMargin: Kirigami.Units.largeSpacing
        icon: bar.wrong ? "dialog-warning-symbolic" : "checkmark-symbolic"
        tint: bar.wrong ? bar.page.look.bad : bar.page.look.accent
        text: bar.wrong || bar.wentBack || bar.what
        Hint {
            visible: (bar.last.count ?? 0) > 1 && !bar.aside
            Layout.fillWidth: false
            wrapMode: Text.NoWrap
            text: bar.page.t("%1 changes", "%1 modifiche").arg(bar.last.count ?? 0)
        }
        QQC2.Button {
            visible: bar.aside
            text: bar.page.t("All right", "Va bene")
            Keys.onReturnPressed: click()
            Keys.onEnterPressed: click()
            onClicked: kcm.dismiss()
        }
        Undo { id: undoing; visible: bar.what.length > 0 && (!bar.aside || kcm.trouble === "back" || kcm.trouble === "undo") }
        Close { id: closing; visible: !bar.aside }
    }
}
