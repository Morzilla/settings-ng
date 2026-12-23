/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// What opens this kind of file? Its extension is typed, or a file is dropped or chosen; the app is changed for that kind
// alone

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Dialogs
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Card {
    id: card
    required property NgPage page
    readonly property var kind: kcm.kind
    readonly property bool known: kind.state === "known"

    function t(en, it) {
        return page.t(en, it);
    }

    // there is an answer for something else: the card is taller or shorter
    signal answered()
    readonly property string shown: (kind.state ?? "") + (kind.type ?? "")
    onShownChanged: answered()

    title: t("What opens this kind of file?", "Cosa apre questo tipo di file?")
    border.color: drop.containsDrag ? tones.edge : look.cardEdge
    border.width: drop.containsDrag ? 2 : 1

    Look { id: look; around: card }
    Tones { id: tones; around: card.page }

    RowLayout {
        Layout.fillWidth: true
        spacing: 8
        QQC2.TextField {
            id: field
            Layout.fillWidth: true
            placeholderText: card.t("Extension or name: webp, docx, photo.heic…", "Estensione o nome: webp, docx, foto.heic…")
            Accessible.name: card.t("Extension or name of a file", "Estensione o nome di un file")
            inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
            onTextEdited: typing.restart()
            onAccepted: { typing.stop(); kcm.ask(text); }
            // (not at each letter: half an extension is another one, or none)
            Timer { id: typing; interval: 500; onTriggered: kcm.ask(field.text) }
        }
        QQC2.Button {
            icon.name: "document-open-symbolic"
            text: card.t("Choose a file…", "Scegli un file…")
            Keys.onReturnPressed: click()
            Keys.onEnterPressed: click()
            onClicked: dialog.open()
        }
    }
    Hint {
        visible: !card.known
        color: drop.containsDrag ? look.text : look.hint
        text: card.kind.state === "missing" ? card.t("“%1” is not there.", "«%1» non c'è.").arg(card.kind.asked)
            : card.kind.state === "unknown" ? card.t("This computer does not know the kind of “%1”. It asks what to open it with, each time.", "Questo computer non conosce il tipo di «%1». Ogni volta chiede con cosa aprirlo.").arg(card.kind.asked)
                                            : card.t("Or drop a file here: it is not opened.", "Oppure trascina qui un file: non viene aperto.")
    }

    RowLayout {
        visible: card.known
        spacing: 12
        Kirigami.Icon { implicitWidth: 48; implicitHeight: 48; source: card.kind.icon ?? ""; fallback: card.kind.genericIcon ?? "" }
        ColumnLayout {
            Layout.fillWidth: true
            Layout.preferredWidth: 3
            spacing: 1
            QQC2.Label { Layout.fillWidth: true; text: card.kind.name ?? ""; textFormat: Text.PlainText; font.weight: Font.DemiBold; elide: Text.ElideRight }
            Hint {
                font: Kirigami.Theme.defaultFont
                text: card.kind.program ? card.t("It is a program: it starts, no app opens it.", "È un programma: si avvia, non lo apre un'app.")
                    : card.kind.app ? card.t("Opens with %1", "Si apre con %1").arg(card.kind.app.name) + (card.kind.gone ? card.t(" (“%1” is not installed any more)", " («%1» non è più installata)").arg(card.kind.gone) : "")
                                    : card.t("No app opens it", "Nessuna app lo apre")
            }
        }
        UndoRow {
            Layout.fillWidth: can
            Layout.preferredWidth: 2
            page: card.page
            can: card.kind.canUndo === true
            app: card.kind.undo ?? ""
            onUndone: kcm.undo("kind")
            onEmptied: choices.takeFocus()
        }
    }
    Hint {
        visible: card.known && card.kind.locked === true
        text: card.t("Set by who manages this computer", "Fissato da chi gestisce questo computer")
    }
    AppList {
        id: choices
        visible: card.known && !card.kind.program && apps.length > 0
        page: card.page
        plain: true
        standsIn: Boolean(card.kind.gone)
        name: card.title
        locked: card.kind.locked === true
        apps: card.kind.apps ?? []
        onPicked: id => kcm.choose("kind", id)
    }
    Trouble { page: card.page; place: "kind" }
    LinkRow {
        visible: card.known && !card.kind.program && kcm.store.length > 0
        steady: true
        hint: card.t("It changes for this kind of file only.", "Cambia solo per questo tipo di file.")
        text: card.t("Look in %1", "Cerca in %1").arg(kcm.store)
        onClicked: kcm.openStore("kind")
    }

    DropArea {
        id: drop
        parent: card
        anchors.fill: parent
        keys: ["text/uri-list"]
        onDropped: drop => {
            if (drop.hasUrls) {
                // (only looked at: whoever gives it must not think that it was moved)
                drop.accept(Qt.CopyAction);
                typing.stop();
                kcm.askFile(drop.urls[0]);
                field.text = kcm.kind.asked;
            }
        }
    }
    FileDialog {
        id: dialog
        title: card.t("Choose a file", "Scegli un file")
        onAccepted: {
            typing.stop();
            kcm.askFile(selectedFile);
            field.text = kcm.kind.asked;
        }
    }
}
