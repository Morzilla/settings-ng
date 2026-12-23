/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The guided path "Read text and windows better" (mock-up of 2026-12-22): how well do you see from here, the size, the
// typeface, what will change. Nothing is set before the last step, apart from a try that goes back by itself.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import QtQuick.Window
import org.kde.kirigami as Kirigami
import org.kde.kcmutils as KCM

KCM.SimpleKCM {
    id: path

    readonly property bool italian: Qt.locale().name.startsWith("it")
    function t(en, it) {
        return italian ? it : en;
    }
    title: t("Read better", "Leggere meglio")

    readonly property bool dark: Kirigami.ColorUtils.brightnessForColor(Kirigami.Theme.backgroundColor) === Kirigami.ColorUtils.Dark
    // (the accent for text, edges and marks: a dark scheme's highlight is the ground of a selection, far too dark for them)
    readonly property color accent: dark ? Kirigami.Theme.activeTextColor : Kirigami.Theme.highlightColor
    readonly property color cardColor: dark ? Qt.rgba(1, 1, 1, 0.07) : Qt.rgba(1, 1, 1, 0.34)
    readonly property color cardEdge: dark ? Qt.rgba(1, 1, 1, 0.10) : Qt.rgba(1, 1, 1, 0.55)
    readonly property color hint: Kirigami.ColorUtils.linearInterpolation(Kirigami.Theme.textColor, Kirigami.Theme.backgroundColor, dark ? 0.12 : 0.35)
    readonly property real textSize: Kirigami.Theme.defaultFont.pointSize

    readonly property var reading: kcm.reading
    readonly property var steps: [t("How well do you see?", "Quanto vedi bene?"), t("Size", "Dimensione"), t("Typeface", "Carattere"), t("Summary", "Riepilogo")]
    property int step: 0

    // the choices
    property real startScale: 1    // the scale when the path began: what everything is compared with
    property real comfortable: 0   // the line of the first step that reads well, as a factor of today's text (0: not said)
    property real scale: 1
    property int points: 0
    property bool heavier: false
    property bool done: false

    // what the first step suggests: a step of 25 %, never smaller than now
    readonly property real suggested: comfortable > 0 ? Math.max(startScale, Math.min(reading.maximumScale, Math.round(startScale * comfortable * 4) / 4)) : 0
    readonly property var sizes: {
        const found = [startScale];
        for (const more of [0.25, 0.5, suggested > 0 ? suggested - startScale : 0]) {
            const size = Math.round((startScale + more) * 100) / 100;
            if (size <= reading.maximumScale && !found.some(s => Math.abs(s - size) < 0.01)) {
                found.push(size);
            }
        }
        return found.sort((a, b) => a - b);
    }
    function percent(scale) {
        return Math.round(scale * 100) + "%";
    }
    readonly property bool changes: Math.abs(scale - startScale) > 0.005 || points > 0 || heavier

    function next() {
        if (step === 0 && suggested > 0) {
            scale = suggested;
        }
        step = Math.min(3, step + 1);
    }

    Component.onCompleted: reading.load(Screen.name)
    Connections {
        target: path.reading
        property bool started: false
        function onChanged() {
            if (!started && path.reading.ready) {
                started = true;
                path.startScale = path.reading.scale;
                path.scale = path.reading.scale;
            }
        }
    }
    // left in the middle of a try: the screen goes back at once
    Component.onDestruction: kcm.reading.leave()

    topPadding: Kirigami.Units.gridUnit * 1.2
    leftPadding: Kirigami.Units.gridUnit * 1.6
    rightPadding: Kirigami.Units.gridUnit * 1.6
    bottomPadding: Kirigami.Units.gridUnit

    // a choice as a card: accent outline when chosen
    component Choice: QQC2.AbstractButton {
        id: choice
        property bool chosen
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.preferredWidth: 1
        padding: 14
        hoverEnabled: true
        Accessible.role: Accessible.RadioButton
        Accessible.checked: chosen
        background: Rectangle {
            radius: 14
            color: choice.chosen || choice.hovered ? Qt.alpha(path.dark ? Qt.lighter(path.cardColor, 1.2) : "white", path.dark ? 0.12 : 0.5) : path.cardColor
            border.width: choice.chosen || choice.visualFocus ? 2 : 1
            border.color: choice.chosen || choice.visualFocus ? path.accent : path.cardEdge
        }
    }
    component Hint: QQC2.Label {
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        color: path.hint
        font: Kirigami.Theme.smallFont
    }

    ColumnLayout {
        spacing: Kirigami.Units.gridUnit

        // where we are
        RowLayout {
            Layout.fillWidth: true
            spacing: Kirigami.Units.largeSpacing
            Repeater {
                model: path.steps
                delegate: RowLayout {
                    id: stepItem
                    required property int index
                    required property string modelData
                    readonly property bool current: index === path.step
                    readonly property bool past: index < path.step || path.done
                    spacing: 8
                    Rectangle {
                        implicitWidth: 26
                        implicitHeight: 26
                        radius: 13
                        color: stepItem.current || stepItem.past ? path.accent : path.cardColor
                        border.width: stepItem.current || stepItem.past ? 0 : 1
                        border.color: path.hint
                        opacity: stepItem.past && !stepItem.current ? 0.75 : 1
                        QQC2.Label {
                            anchors.centerIn: parent
                            text: stepItem.past ? "✓" : stepItem.index + 1
                            font.weight: Font.DemiBold
                            color: stepItem.current || stepItem.past ? "white" : path.hint
                        }
                    }
                    QQC2.Label {
                        // (on a narrow window only the current step keeps its name)
                        visible: stepItem.current || path.width > Kirigami.Units.gridUnit * 40
                        text: stepItem.modelData
                        font.weight: stepItem.current ? Font.DemiBold : Font.Normal
                        color: stepItem.current ? Kirigami.Theme.textColor : path.hint
                    }
                    Rectangle {
                        visible: stepItem.index < 3
                        implicitWidth: Kirigami.Units.gridUnit
                        implicitHeight: 1
                        color: path.hint
                        opacity: 0.5
                    }
                }
            }
        }

        Kirigami.InlineMessage {
            Layout.fillWidth: true
            visible: path.reading.error.length > 0
            type: Kirigami.MessageType.Error
            text: path.reading.error === "fonts" ? path.t("The fonts could not be changed: their settings cannot be written (is the disk full?).", "Non è stato possibile cambiare i caratteri: le loro impostazioni non si possono scrivere (il disco è pieno?).") : path.reading.error
        }

        // 1. how well do you see from here
        ColumnLayout {
            visible: path.step === 0
            Layout.fillWidth: true
            spacing: Kirigami.Units.largeSpacing
            Kirigami.Heading { level: 2; text: path.t("Which is the smallest line you read without effort?", "Qual è la riga più piccola che leggi senza sforzo?"); wrapMode: Text.Wrap; Layout.fillWidth: true }
            Hint { text: path.t("Sit as you usually do, without leaning in, and click it. The second line is the size of the text now.",
                                "Mettiti come stai di solito, senza avvicinarti, e cliccala. La seconda riga è la dimensione del testo di adesso.") }
            Repeater {
                model: [0.8, 1, 1.25, 1.5, 1.75]
                delegate: Choice {
                    id: line
                    required property real modelData
                    Layout.fillHeight: false
                    chosen: Math.abs(path.comfortable - modelData) < 0.01
                    onClicked: path.comfortable = modelData
                    text: path.t("The train leaves at 8:36 from platform 11", "Il treno parte alle 8:36 dal binario 11")
                    contentItem: QQC2.Label {
                        text: line.text
                        wrapMode: Text.Wrap
                        font.pointSize: path.textSize * line.modelData
                    }
                }
            }
        }

        // 2. the size
        ColumnLayout {
            visible: path.step === 1
            Layout.fillWidth: true
            spacing: Kirigami.Units.largeSpacing
            Kirigami.Heading { level: 2; text: path.t("Which size suits you best?", "Che dimensione ti è più comoda?"); wrapMode: Text.Wrap; Layout.fillWidth: true }
            Hint { text: path.t("Everything changes together: text, icons, buttons and windows keep their proportions.",
                                "Cambia tutto insieme: testo, icone, pulsanti e finestre restano in proporzione.") }
            GridLayout {
                Layout.fillWidth: true
                columns: path.width > Kirigami.Units.gridUnit * 40 ? path.sizes.length : 1
                columnSpacing: 12
                rowSpacing: 12
                Repeater {
                    model: path.sizes
                    delegate: Choice {
                        id: size
                        required property real modelData
                        // (the sample is drawn at today's scale: this is how much bigger it will look)
                        readonly property real factor: modelData / path.reading.scale
                        readonly property bool now: Math.abs(modelData - path.startScale) < 0.01
                        chosen: Math.abs(path.scale - modelData) < 0.01
                        onClicked: path.scale = modelData
                        text: path.percent(modelData)
                        contentItem: ColumnLayout {
                            spacing: 8
                            RowLayout {
                                spacing: 8
                                QQC2.Label { text: size.text; font.weight: Font.DemiBold; color: size.chosen ? path.accent : Kirigami.Theme.textColor }
                                Hint {
                                    text: Math.abs(size.modelData - path.suggested) < 0.01 ? (size.now ? path.t("as now, suggested", "com'è ora, consigliata") : path.t("suggested", "consigliata"))
                                                                                          : size.now ? path.t("as now", "com'è ora") : ""
                                }
                            }
                            Rectangle {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                implicitHeight: sample.implicitHeight + 24
                                radius: 10
                                color: Qt.alpha(Kirigami.Theme.backgroundColor, 0.35)
                                border.color: Qt.alpha(Kirigami.Theme.textColor, 0.12)
                                ColumnLayout {
                                    id: sample
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.top: parent.top
                                    anchors.margins: 12
                                    spacing: 6 * size.factor
                                    QQC2.Label { Layout.fillWidth: true; wrapMode: Text.Wrap; font.weight: Font.DemiBold; font.pointSize: path.textSize * 1.15 * size.factor; text: path.t("Tuesday's meeting", "Riunione di martedì") }
                                    QQC2.Label { Layout.fillWidth: true; wrapMode: Text.Wrap; font.pointSize: path.textSize * size.factor; text: path.t("I'll send you the programme by this evening, so we can go through it tomorrow.", "Ti mando il programma entro stasera, così domani lo rivediamo insieme.") }
                                }
                            }
                        }
                    }
                }
            }
            RowLayout {
                visible: Math.abs(path.scale - path.startScale) > 0.005 || path.reading.trying > 0
                Layout.fillWidth: true
                spacing: 12
                QQC2.Button {
                    text: path.reading.trying > 0 ? path.t("Go back now", "Torna subito com'era") : path.t("Try it for 15 seconds", "Prova per 15 secondi")
                    onClicked: path.reading.trying > 0 ? path.reading.stopTrying() : path.reading.tryScale(path.scale)
                }
                Hint {
                    text: path.reading.trying > 0 ? path.t("Going back by itself in %1 s", "Torna com'era da solo fra %1 s").arg(path.reading.trying)
                                                  : path.t("The whole screen changes, then goes back by itself.", "Cambia tutto lo schermo, poi torna com'era da solo.")
                }
            }
        }

        // 3. the typeface
        ColumnLayout {
            visible: path.step === 2
            Layout.fillWidth: true
            spacing: Kirigami.Units.largeSpacing
            Kirigami.Heading { level: 2; text: path.t("Is the text itself all right?", "E il testo, da solo, va bene?"); wrapMode: Text.Wrap; Layout.fillWidth: true }
            Hint { text: path.t("On top of the size: here only the letters change, not icons and windows.", "In più rispetto alla dimensione: qui cambiano solo le lettere, non icone e finestre.") }
            GridLayout {
                Layout.fillWidth: true
                columns: path.width > Kirigami.Units.gridUnit * 40 ? 2 : 1
                columnSpacing: 12
                rowSpacing: 12
                Repeater {
                    model: [
                        { points: 0, heavier: false, name: path.t("As now", "Com'è ora") },
                        { points: 0, heavier: true, name: path.t("Heavier", "Più marcato") },
                        { points: 1, heavier: false, name: path.t("A little bigger", "Un po' più grande") },
                        { points: 1, heavier: true, name: path.t("Bigger and heavier", "Più grande e marcato") }
                    ]
                    delegate: Choice {
                        id: face
                        required property var modelData
                        chosen: path.points === modelData.points && path.heavier === modelData.heavier
                        onClicked: {
                            path.points = modelData.points;
                            path.heavier = modelData.heavier;
                        }
                        text: modelData.name
                        contentItem: ColumnLayout {
                            spacing: 6
                            QQC2.Label { text: face.text; font.weight: Font.DemiBold; color: face.chosen ? path.accent : Kirigami.Theme.textColor }
                            QQC2.Label {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                verticalAlignment: Text.AlignTop
                                wrapMode: Text.Wrap
                                font.pointSize: (path.textSize + face.modelData.points) * path.scale / path.reading.scale
                                font.weight: face.modelData.heavier ? Font.Medium : Font.Normal
                                text: path.t("I'll send you the programme by this evening, so we can go through it tomorrow.", "Ti mando il programma entro stasera, così domani lo rivediamo insieme.")
                            }
                        }
                    }
                }
            }
        }

        // 4. what will change
        ColumnLayout {
            visible: path.step === 3
            Layout.fillWidth: true
            spacing: Kirigami.Units.largeSpacing
            Kirigami.Heading {
                level: 2
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: path.done ? path.t("Done", "Fatto") : path.changes ? path.t("This is what will change", "Ecco cosa cambierà") : path.t("Nothing to change", "Non c'è nulla da cambiare")
            }
            Rectangle {
                visible: path.changes
                Layout.fillWidth: true
                implicitHeight: summary.implicitHeight + 28
                radius: 14
                color: path.cardColor
                border.color: path.cardEdge
                ColumnLayout {
                    id: summary
                    anchors.fill: parent
                    anchors.margins: 14
                    spacing: 10
                    Repeater {
                        model: {
                            const rows = [];
                            if (Math.abs(path.scale - path.startScale) > 0.005) {
                                rows.push({ what: path.t("Size of everything", "Dimensione di tutto"), how: path.percent(path.startScale) + " → " + path.percent(path.scale), where: path.t("Screen ", "Schermo ") + path.reading.screenName });
                            }
                            if (path.points > 0) {
                                rows.push({ what: path.t("Size of the text", "Dimensione del testo"), how: "+" + path.points + " pt", where: path.t("All of KDE's fonts", "Tutti i caratteri di KDE") });
                            }
                            if (path.heavier) {
                                rows.push({ what: path.t("Weight of the text", "Spessore del testo"), how: path.t("medium", "medio"), where: path.t("Windows, menus and toolbars", "Finestre, menu e barre") });
                            }
                            return rows;
                        }
                        delegate: RowLayout {
                            required property var modelData
                            Layout.fillWidth: true
                            ColumnLayout {
                                spacing: 1
                                QQC2.Label { text: modelData.what; font.weight: Font.Medium }
                                Hint { text: modelData.where }
                            }
                            QQC2.Label { text: modelData.how; font.weight: Font.DemiBold }
                        }
                    }
                }
            }
            Hint {
                text: path.done ? path.t("Some open programs take the new text only when they are started again.", "Alcuni programmi aperti prendono il nuovo testo solo quando li riavvii.")
                    : path.changes ? path.t("Once applied you can still undo it all, as long as this page is open.", "Dopo averlo applicato puoi ancora annullare tutto, finché questa pagina è aperta.")
                                   : path.t("You kept everything as it is.", "Hai lasciato tutto com'è.")
            }
            // (only if it is being kept; the size of the screen is not a part of it)
            Hint {
                visible: path.changes && (path.points > 0 || path.heavier) && kcm.historyOn()
                text: path.t("The text can also be put back later, from the history on the page Check-up; the size of everything cannot.",
                             "Il testo si può rimettere com'era anche più avanti, dalla cronologia nella pagina Controllo; la dimensione di tutto no.")
            }
        }

        // back and forward
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: Kirigami.Units.largeSpacing
            spacing: 10
            QQC2.Button {
                visible: path.step > 0 && !path.done
                text: path.t("Back", "Indietro")
                onClicked: {
                    path.reading.stopTrying();
                    path.step -= 1;
                }
            }
            QQC2.Button {
                visible: path.done && path.reading.canUndo
                text: path.t("Undo it all", "Annulla tutto")
                icon.name: "edit-undo"
                onClicked: {
                    path.reading.undo();
                    path.done = path.reading.canUndo; // (it did not work: it can be tried again)
                }
            }
            Item { Layout.fillWidth: true }
            QQC2.Button {
                visible: path.step < 3
                enabled: path.reading.ready
                highlighted: true
                text: path.step === 0 && path.comfortable === 0 ? path.t("Skip", "Salta") : path.t("Next: ", "Avanti: ") + path.steps[Math.min(3, path.step + 1)].toLowerCase()
                onClicked: {
                    path.reading.stopTrying();
                    path.next();
                }
            }
            QQC2.Button {
                visible: path.step === 3
                highlighted: true
                text: path.done || !path.changes ? path.t("Close", "Chiudi") : path.t("Apply", "Applica")
                onClicked: {
                    if (path.done || !path.changes) {
                        kcm.pop();
                    } else {
                        path.reading.apply(path.scale, path.points, path.heavier);
                        path.done = path.reading.canUndo; // (false: nothing was changed, and the error says why)
                    }
                }
            }
        }
    }
}
