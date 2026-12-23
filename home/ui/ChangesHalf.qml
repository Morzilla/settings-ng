/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The last two settings that changed, to be put back from here. They come from the history that the page "Check-up" keeps,
// if one has turned it on there.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

ColumnLayout {
    id: half
    required property var page
    required property var words
    readonly property var look: page.paint
    readonly property var state: kcm.changes
    readonly property var outcome: state.outcome

    function t(en, it) {
        return page.t(en, it);
    }
    // (looked at again when the page comes back: "today" does not last)
    property date now: new Date()
    function when(time) {
        const days = Math.round((new Date(now.getFullYear(), now.getMonth(), now.getDate()) - new Date(time.getFullYear(), time.getMonth(), time.getDate())) / 86400000);
        return days <= 0 ? t("at\u00a0%1", "alle\u00a0%1").arg(time.toLocaleTimeString(Qt.locale(), Locale.ShortFormat)) : days === 1 ? t("yesterday", "ieri")
             : days < 7 ? time.toLocaleDateString(Qt.locale(), "dddd") : time.toLocaleDateString(Qt.locale(), page.italian ? "d MMMM" : "MMMM d");
    }
    // (the history calls it so, without the article that a sentence takes)
    readonly property string usual: "valore predefinito"
    function about(item) {
        const from = item.from === usual ? "il " + usual : item.from;
        const sentence = page.italian ? (item.from === usual ? "Dal %1" : "Da %1") + (item.to === usual ? " al %2" : " a %2") : "From %1 to %2";
        const plain = !item.many && !item.tooLong && item.to;
        const what = item.state === "back" ? (plain ? t("Back to %1", "Di nuovo %1").arg(from) : t("Back as it was", "Tornato com'era"))
                   : item.state === "changed" ? t("Changed again since", "Poi cambiato ancora")
                   : plain && item.from ? sentence.arg(item.from).arg(item.to) : plain ? String(item.to) : page.pageById[item.page]?.name ?? "";
        return [what, when(item.time)].filter(s => s).join(" · ") + (item.others === 1 ? t(" · and one more", " · e un'altra") : item.others > 1 ? t(" · and %1 more", " · e altre %1").arg(item.others) : "");
    }
    readonly property var results: ({
        changed: t("It has changed again meanwhile: choose on the page Check-up.", "Nel frattempo è cambiato ancora: scegli nella pagina Controllo."),
        partly: t("Put back, except for what is locked or could not be written.", "Rimesso, tranne quello che è bloccato o che non si è potuto scrivere."),
        immutable: t("Locked by who manages the computer: it is as it was.", "Bloccato da chi gestisce il computer: è rimasto com'è."),
        unanswered: t("The history did not answer: look whether it is as you want it.", "La cronologia non ha risposto: controlla se è come lo vuoi."),
        nothing: t("There was nothing to put back.", "Non c'era niente da rimettere."),
        failed: t("It could not be put back: nothing was changed.", "Non è stato possibile rimetterlo: non è cambiato nulla."),
        unknown: t("It could not be put back: nothing was changed.", "Non è stato possibile rimetterlo: non è cambiato nulla.")
    })

    onVisibleChanged: now = new Date()
    Connections {
        target: half.state
        function onChanged() {
            half.now = new Date();
        }
        // (never forced from here: what would be lost is shown there)
        function onAnswered(id, result) {
            if (result === "changed") {
                kcm.open("kcm_ngcontrol");
            }
        }
    }

    spacing: 0

    QQC2.Label {
        Layout.fillWidth: true
        Layout.minimumHeight: 26
        Layout.bottomMargin: 3
        verticalAlignment: Text.AlignVCenter
        text: half.t("Changed lately", "Cambiato di recente")
        color: half.look.ink
        font.weight: Font.DemiBold
        font.pointSize: Kirigami.Theme.defaultFont.pointSize * 1.08
        elide: Text.ElideRight
        Accessible.role: Accessible.Heading
    }
    Repeater {
        model: 2 // (as in FixHalf)
        delegate: SummaryRow {
            required property int index
            readonly property var item: half.state.state === "ready" ? half.state.items[index] ?? null : null
            readonly property var where: half.page.pageById[item?.page] ?? null
            readonly property string result: item && half.outcome.id === item.id ? half.results[half.outcome.result] ?? "" : ""
            visible: item !== null
            page: half.page
            glyph: half.words.glyphOf(where)
            tint: where?.tint ?? "#8583a8"
            title: item?.title ?? ""
            text: !item ? "" : half.state.working === item.id ? half.t("One moment…", "Un momento…") : result || half.about(item)
            wrong: result.length > 0
            button.text: ({ undo: half.t("Undo", "Annulla"), redo: half.t("Do it again", "Rimetti"), look: half.t("See", "Vedi") })[item?.action] ?? ""
            button.glyph: ({ undo: "edit-undo-symbolic", redo: "edit-redo-symbolic" })[item?.action] ?? ""
            button.enabled: half.state.working === 0
            button.objectName: "change" + index
            button.onClicked: {
                if (item.action === "look") {
                    kcm.open("kcm_ngcontrol");
                } else {
                    half.state.takeBack(item.id);
                }
            }
            button.onVisibleChanged: if (!button.visible && button.activeFocus) more.forceActiveFocus(Qt.TabFocusReason)
        }
    }
    QQC2.Label {
        visible: ["off", "empty", "failed"].includes(half.state.state)
        Layout.fillWidth: true
        Layout.topMargin: 6
        wrapMode: Text.Wrap
        color: half.look.soft
        text: half.state.state === "off" ? half.t("The history of the changes is off. With it on, here you can put back what you change.", "La cronologia delle modifiche è spenta. Se la accendi, da qui puoi rimettere com'era quello che cambi.")
            : half.state.state === "empty" ? half.t("Nothing has changed since the history is on.", "Non è cambiato niente da quando la cronologia è accesa.")
            : half.t("The history does not answer now.", "La cronologia adesso non risponde.")
    }
    Item { Layout.fillHeight: true }
    WordLink {
        id: more
        Layout.topMargin: 6
        page: half.page
        text: half.state.state === "off" ? half.t("Turn it on in Check-up", "Accendila nel Controllo") : half.t("See the whole history", "Vedi tutta la cronologia")
        more: true
        onClicked: kcm.open("kcm_ngcontrol")
    }
}
