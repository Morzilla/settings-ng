/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A device near, not yet yours: a button pairs it; if there is a code to compare or to write, it is asked below its name

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Rectangle {
    id: row
    required property var page
    required property string path
    required property string deviceName
    required property bool named
    required property string bluezIcon
    required property int deviceClass
    required property int appearance
    required property var uuids
    required property bool gone

    readonly property var kind: page.kindOf(page.isAudio(deviceClass, bluezIcon, uuids), deviceClass, bluezIcon, appearance)
    readonly property bool pairing: kcm.pairing.path === path
    readonly property string stage: pairing ? kcm.pairing.stage : ""
    readonly property string code: pairing ? kcm.pairing.code : ""
    readonly property bool writing: stage === "pin" || stage === "digits"
    readonly property bool question: stage === "confirm" || stage === "allow" || stage === "type" || writing
    readonly property bool failed: page.failed === path && !pairing
    // (just paired: it stays here to say so, until one has read it)
    readonly property bool added: kcm.added.path === path
    readonly property string outcome: added ? kcm.added.outcome : ""
    // known to this computer by now, whoever paired it
    readonly property bool known: added || (gone && path in kcm.knownNow)
    readonly property bool keyed: doIt.visualFocus

    function t(en, it) {
        return page.t(en, it);
    }
    function send() {
        if (field.acceptableInput) {
            back();
            kcm.answerCode(field.text);
        }
    }
    // (what the keyboard was on is about to go away)
    function back() {
        doIt.forceActiveFocus(Qt.TabFocusReason);
    }

    onAddedChanged: if (added) page.reveal(row);
    onQuestionChanged: if (question) page.reveal(row);
    onFailedChanged: if (failed) page.reveal(row);
    onStageChanged: {
        field.text = "";
        // (once it is there: an item that is not shown takes no focus)
        Qt.callLater(takeQuestion);
    }
    // Esc is a no, as everywhere (once it is paired there is nothing left to say no to)
    Keys.onEscapePressed: event => {
        if (pairing && stage !== "connect") {
            back();
            kcm.cancelPairing();
        } else {
            event.accepted = false;
        }
    }
    function takeQuestion() {
        if (writing) {
            field.forceActiveFocus();
        } else if (stage === "confirm" || stage === "allow") {
            no.forceActiveFocus(Qt.TabFocusReason);
        }
    }

    Layout.fillWidth: true
    implicitHeight: column.implicitHeight
    radius: 10
    color: question || failed || outcome.length > 0 ? page.openColor : "transparent"
    border.color: question || failed || outcome.length > 0 ? look.cardEdge : "transparent"
    opacity: gone && !failed && !known ? 0.6 : 1

    Look { id: look; around: row }

    ColumnLayout {
        id: column
        width: parent.width
        spacing: 0

        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 8
            Layout.rightMargin: 8
            Layout.preferredHeight: 52
            spacing: 12
            Tile { size: 36; Layout.leftMargin: 3; Layout.rightMargin: 3; icon: row.kind.icon; tint: row.kind.tint; lit: row.pairing || row.known }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 1
                QQC2.Label {
                    Layout.fillWidth: true
                    text: row.deviceName
                    textFormat: Text.PlainText
                    font.weight: row.named ? Font.DemiBold : Font.Normal
                    elide: Text.ElideRight
                }
                Hint {
                    visible: text.length > 0
                    wrapMode: Text.NoWrap
                    elide: Text.ElideRight
                    color: row.pairing || row.known ? look.accent : look.hint
                    text: row.stage === "connect" ? row.t("Paired, now connecting…", "Associato, ora mi collego…")
                        : row.question ? row.t("Waiting for you", "Aspetta te")
                        : row.pairing ? row.t("Pairing: keep it near…", "Lo associo: tienilo vicino…")
                        : row.known ? row.t("Now one of your devices", "Ora è fra i tuoi dispositivi")
                        : row.gone ? row.t("No longer in reach", "Non più a portata")
                        : row.kind.en.length > 0 ? row.t(row.kind.en, row.kind.it) : row.named ? "" : row.t("Without a name", "Senza nome")
                }
            }
            QQC2.BusyIndicator { visible: row.pairing && !row.question; implicitWidth: 22; implicitHeight: 22 }
            QQC2.Button {
                id: doIt
                visible: row.added || !row.known
                enabled: row.pairing || row.added || (!row.gone && Object.keys(kcm.pairing).length === 0)
                Layout.preferredWidth: Math.max(implicitWidth, Kirigami.Units.gridUnit * 5)
                text: row.added ? "OK" : row.stage === "connect" ? row.t("Not now", "Non ora") : row.pairing ? row.t("Cancel", "Annulla") : row.failed ? row.t("Try again", "Riprova") : row.t("Pair", "Associa")
                Accessible.description: row.deviceName
                // (the second click of a double one is not an answer to what the button has just begun to say)
                onTextChanged: fresh.restart()
                Timer { id: fresh; interval: 500 }
                onClicked: {
                    if (fresh.running) {
                        return;
                    }
                    if (row.added) {
                        if (visualFocus) {
                            row.page.takeSearch();
                        }
                        kcm.clearAdded();
                    } else if (row.pairing) {
                        kcm.cancelPairing();
                    } else {
                        row.page.failed = "";
                        kcm.pair(row.path);
                    }
                }
            }
        }

        ColumnLayout {
            visible: row.question
            Layout.fillWidth: true
            Layout.leftMargin: 62
            Layout.rightMargin: 12
            Layout.bottomMargin: 14
            spacing: 10
            QQC2.Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
                Accessible.role: Accessible.AlertMessage
                Accessible.name: text + " " + row.code
                text: row.stage === "confirm" ? row.t("Do you see this same number on “%1”?", "Su «%1» vedi questo stesso numero?").arg(row.deviceName)
                    : row.stage === "type" ? row.t("Write this number on “%1”, then press Enter there:", "Scrivi questo numero su «%1», poi premi Invio lì:").arg(row.deviceName)
                    : row.stage === "allow" ? row.t("“%1” asks to be paired with this computer. Is it the one you want?", "«%1» chiede di associarsi a questo computer. È quello che vuoi?").arg(row.deviceName)
                                            : row.t("“%1” asks for its code. If you do not know it, try 0000 or 1234, or look in its manual.", "«%1» chiede il suo codice. Se non lo conosci prova 0000 o 1234, o guarda nel suo manuale.").arg(row.deviceName)
            }
            RowLayout {
                visible: row.code.length > 0
                spacing: 6
                Accessible.ignored: true
                Repeater {
                    model: row.code.length
                    delegate: Rectangle {
                        id: digit
                        required property int index
                        // (written already, as far as the keyboard tells)
                        readonly property bool written: index < (kcm.pairing.entered ?? 0)
                        implicitWidth: 34
                        implicitHeight: 42
                        radius: 8
                        color: row.page.openColor
                        border.color: written ? look.accent : look.veil
                        QQC2.Label {
                            anchors.centerIn: parent
                            text: row.code[digit.index] ?? ""
                            color: digit.written ? look.accent : look.text
                            font.pointSize: Kirigami.Theme.defaultFont.pointSize * 1.6
                            font.weight: Font.DemiBold
                        }
                    }
                }
            }
            RowLayout {
                visible: row.stage === "confirm" || row.stage === "allow"
                spacing: 8
                QQC2.Button { text: row.stage === "confirm" ? row.t("Yes, the same", "Sì, è lo stesso") : row.t("Yes", "Sì"); onClicked: { row.back(); kcm.answer(true); } }
                QQC2.Button { id: no; text: "No"; onClicked: { row.back(); kcm.answer(false); } }
            }
            RowLayout {
                visible: row.writing
                spacing: 8
                QQC2.TextField {
                    id: field
                    Layout.preferredWidth: Kirigami.Units.gridUnit * 9
                    placeholderText: row.t("Code", "Codice")
                    Accessible.name: row.t("Code of %1", "Codice di %1").arg(row.deviceName)
                    validator: RegularExpressionValidator { regularExpression: row.stage === "digits" ? /^[0-9]{1,6}$/ : /^.{1,16}$/ }
                    onAccepted: row.send()
                }
                QQC2.Button { text: row.t("Continue", "Continua"); enabled: field.acceptableInput; onClicked: row.send() }
            }
        }

        Hint {
            visible: row.outcome.length > 0
            Layout.leftMargin: 62
            Layout.rightMargin: 12
            Layout.bottomMargin: 12
            font: Kirigami.Theme.defaultFont
            Accessible.role: Accessible.AlertMessage
            Accessible.name: text
            text: row.outcome === "half" ? row.t("It has not connected, though: try again from its row, above.", "Però non si è collegato: riprova dalla sua riga, qui sopra.")
                                         : row.t("It is not connected: when you want it, connect it from its row, above.", "Non è collegato: quando ti serve, collegalo dalla sua riga, qui sopra.")
        }

        ColumnLayout {
            visible: row.failed
            Layout.fillWidth: true
            Layout.leftMargin: 62
            Layout.rightMargin: 12
            Layout.bottomMargin: 12
            spacing: 8
            Hint {
                font: Kirigami.Theme.defaultFont
                color: look.bad
                text: row.page.failureWords(row.page.failure)
                Accessible.role: Accessible.AlertMessage
                Accessible.name: text
            }
            LinkRow {
                visible: !row.gone && (row.page.failure === "other" || row.page.failure === "unpaired" || row.page.failure === "code" || row.page.failure === "refused")
                hint: row.t("If it keeps saying no, KDE's own steps know a few more ways.", "Se continua a dire di no, la procedura di KDE conosce qualche altro modo.")
                text: row.t("Use KDE's steps", "Usa la procedura di KDE")
                onClicked: kcm.openWizard()
            }
        }
    }
}
