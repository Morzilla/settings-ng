/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The guided path "Use a second screen": which one, how, a try that goes back by itself unless it is kept.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

GuidedPath {
    id: path
    title: t("A second screen", "Un secondo schermo")
    steps: [t("Plug it in", "Collegalo"), t("How to use it", "Come usarlo"), t("Done", "Fatto")]

    readonly property var screens: kcm.secondScreen
    readonly property bool found: screens.ready && screens.second.length > 0
    readonly property string firstName: screens.firstIsPanel ? t("The computer's screen", "Lo schermo del computer") : (screens.firstTitle || t("The main screen", "Lo schermo principale"))
    readonly property string secondName: {
        const other = screens.others.find(s => s.name === screens.second);
        return other ? titleOf(other) : "";
    }
    function titleOf(screen) {
        const title = screen.title || t("External screen", "Schermo esterno");
        // (two of the same kind: the plug tells them apart)
        return screens.others.some(s => s.name !== screen.name && s.title === screen.title) ? title + " (" + plugOf(screen.name) + ")" : title;
    }
    function plugOf(name) {
        const parts = /^(HDMI|DP|DVI|VGA)(?:-[A-Z]+)?-(\d+)$/.exec(name);
        return parts ? t("%1 port %2", "presa %1 %2").arg(parts[1] === "DP" ? "DisplayPort/USB‑C" : parts[1]).arg(parts[2]) : name;
    }

    property string use: ""      // what is asked; empty until it is chosen
    property string kept: ""     // what was kept at the end

    function nameOf(use) {
        switch (use) {
        case "right": return t("Beside, on the right", "Accanto, a destra");
        case "left": return t("Beside, on the left", "Accanto, a sinistra");
        case "same": return t("The same picture on both", "La stessa immagine su tutti e due");
        case "only": return t("Only the second screen", "Solo il secondo schermo");
        case "off": return t("The second screen is off", "Il secondo schermo è spento");
        default: return t("An arrangement of your own", "Una disposizione tua");
        }
    }

    Component.onCompleted: screens.load()
    // left in the middle of a try: the screens go back at once
    Component.onDestruction: kcm.secondScreen.leave()

    // unplugged after having chosen how to use it: back to the beginning
    onFoundChanged: if (!found && step === 1) step = 0

    // (a second press, given without seeing, must be the one that goes back)
    readonly property bool inTry: screens.trying > 0
    onInTryChanged: Qt.callLater(() => {
        if (inTry) {
            goBack.forceActiveFocus(Qt.OtherFocusReason);
        } else if (step === 1) {
            arrive();
        }
    })

    // two screens in small: how they will be
    component SmallScreen: Rectangle {
        property string label
        property bool on: true
        property bool second
        width: Kirigami.Units.gridUnit * 4
        height: Kirigami.Units.gridUnit * 2.6
        radius: 5
        color: on ? Qt.alpha(path.accent, second ? 0.30 : 0.14) : "transparent"
        border.color: on ? path.accent : path.hint
        opacity: on ? 1 : 0.55
        QQC2.Label { anchors.centerIn: parent; text: parent.label; font.weight: Font.DemiBold; color: parent.on ? Kirigami.Theme.textColor : path.hint }
    }
    component Sketch: Item {
        id: sketch
        property string use
        readonly property real beside: Kirigami.Units.gridUnit * 4.2
        implicitHeight: Kirigami.Units.gridUnit * 2.8
        implicitWidth: Kirigami.Units.gridUnit * 8.2
        Accessible.ignored: true
        SmallScreen { label: "1"; on: sketch.use !== "only"; x: sketch.use === "left" ? sketch.beside : 0 }
        SmallScreen { label: sketch.use === "same" ? "1" : "2"; second: true; x: sketch.use === "left" ? 0 : sketch.beside }
    }

    ColumnLayout {
        spacing: Kirigami.Units.gridUnit

        PathSteps { page: path }

        Kirigami.InlineMessage {
            Layout.fillWidth: true
            visible: path.screens.error.length > 0
            type: Kirigami.MessageType.Error
            text: path.screens.ready ? path.t("The screens did not accept the change. They were asked to go back as they were.", "Gli schermi non hanno accettato la modifica. È stato chiesto loro di tornare com'erano.")
                                     : path.t("The screens cannot be read on this computer.", "Su questo computer non riesco a leggere gli schermi.")
        }
        Kirigami.InlineMessage {
            Layout.fillWidth: true
            visible: path.screens.unplugged
            type: Kirigami.MessageType.Information
            text: path.t("The second screen was unplugged during the try. When you plug it in again the screens go back as they were, as long as this program is open.", "Il secondo schermo si è staccato durante la prova. Quando lo riattacchi gli schermi tornano com'erano, se questo programma è ancora aperto.")
        }

        // 1. plug it in
        ColumnLayout {
            visible: path.step === 0
            Layout.fillWidth: true
            spacing: Kirigami.Units.largeSpacing
            Kirigami.Heading {
                level: 2
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: !path.found ? path.t("Plug in the second screen", "Collega il secondo schermo")
                    : path.screens.others.length > 1 ? path.t("Which screen do you want to use?", "Quale schermo vuoi usare?") : path.t("Here it is", "Eccolo")
            }
            PathHint {
                page: path
                text: path.found ? path.t("Nothing changes yet: in the next step you choose how to use it.", "Per ora non cambia nulla: nel prossimo passo scegli come usarlo.")
                                 : path.t("Connect the cable and turn the screen on: it appears here by itself.", "Attacca il cavo e accendi lo schermo: compare qui da solo.")
            }
            Repeater {
                model: path.screens.others
                delegate: PathChoice {
                    id: other
                    required property var modelData
                    page: path
                    Layout.fillHeight: false
                    chosen: path.screens.second === modelData.name
                    onClicked: path.screens.choose(modelData.name)
                    text: path.titleOf(modelData)
                    contentItem: RowLayout {
                        spacing: 12
                        Kirigami.Icon { implicitWidth: 28; implicitHeight: 28; source: "video-display-symbolic"; isMask: true; color: path.accent }
                        ColumnLayout {
                            spacing: 1
                            QQC2.Label { Layout.fillWidth: true; text: other.text; font.weight: Font.Medium; elide: Text.ElideRight }
                            PathHint { page: path; visible: other.modelData.size.width > 0; text: path.t("%1 by %2 dots", "%1 per %2 punti").arg(other.modelData.size.width).arg(other.modelData.size.height) }
                        }
                    }
                }
            }
            PathCard {
                page: path
                visible: path.screens.ready && !path.found
                QQC2.Label { text: path.t("It does not appear?", "Non compare?"); font.weight: Font.DemiBold }
                Repeater {
                    model: [path.t("Check that the cable is pushed in on both sides.", "Controlla che il cavo sia ben inserito da tutte e due le parti."),
                            path.t("On the screen, choose the right input with its own buttons (HDMI 1, HDMI 2…).", "Sullo schermo, scegli con i suoi tasti l'ingresso giusto (HDMI 1, HDMI 2…)."),
                            path.t("With a USB‑C cable or adapter: not all of them carry the picture. Try another one, or another port.", "Con un cavo o un adattatore USB‑C: non tutti portano l'immagine. Provane un altro, o un'altra porta.")]
                    delegate: PathHint { required property string modelData; page: path; text: "•  " + modelData }
                }
            }
        }

        // 2. how to use it
        ColumnLayout {
            visible: path.step === 1
            Layout.fillWidth: true
            spacing: Kirigami.Units.largeSpacing
            Kirigami.Heading { level: 2; text: path.t("How do you want to use it?", "Come vuoi usarlo?"); wrapMode: Text.Wrap; Layout.fillWidth: true }
            PathHint { page: path; text: "1: " + path.firstName + "    2: " + path.secondName }
            GridLayout {
                Layout.fillWidth: true
                columns: path.screens.trying > 0 || path.width < Kirigami.Units.gridUnit * 24 ? 1 : path.width > Kirigami.Units.gridUnit * 52 ? 4 : 2
                columnSpacing: 12
                rowSpacing: 12
                Repeater {
                    model: [
                        { use: "right", text: path.t("More room: the pointer goes over by the right edge", "Più spazio: il puntatore passa dal bordo destro") },
                        { use: "left", text: path.t("More room: the pointer goes over by the left edge", "Più spazio: il puntatore passa dal bordo sinistro") },
                        { use: "same", text: path.t("To show something to others", "Per far vedere qualcosa agli altri") },
                        { use: "only", text: path.screens.canOnly ? path.t("The other one goes dark", "L'altro si spegne") : path.t("Not here: the other one cannot be turned off", "Qui no: l'altro non si può spegnere") }
                    ]
                    delegate: PathChoice {
                        id: way
                        required property var modelData
                        readonly property bool isNow: path.screens.trying === 0 && path.screens.now === modelData.use
                        page: path
                        chosen: path.use === modelData.use
                        visible: path.screens.trying === 0 || chosen
                        enabled: modelData.use !== "only" || path.screens.canOnly || chosen
                        onClicked: {
                            if (path.screens.trying === 0 && !path.screens.busy) {
                                path.use = modelData.use;
                            }
                        }
                        text: path.nameOf(modelData.use)
                        Accessible.description: modelData.text
                        contentItem: ColumnLayout {
                            spacing: 6
                            Sketch { Layout.alignment: Qt.AlignHCenter; use: way.modelData.use }
                            QQC2.Label { Layout.fillWidth: true; text: way.text; wrapMode: Text.Wrap; font.weight: Font.DemiBold; color: way.chosen && !path.dark ? path.accent : Kirigami.Theme.textColor }
                            PathHint { page: path; text: way.isNow ? path.t("As it is now", "Com'è ora") : way.modelData.text }
                            Item { Layout.fillHeight: true }
                        }
                    }
                }
            }
            PathCard {
                page: path
                visible: path.screens.trying > 0
                QQC2.Label {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    font.weight: Font.DemiBold
                    text: path.t("Do you see everything well?", "Vedi tutto bene?")
                }
                PathHint {
                    page: path
                    text: path.t("If you do nothing, it all goes back as it was in %1 s.", "Se non fai nulla, torna tutto com'era fra %1 s.").arg(path.screens.trying)
                }
                Flow {
                    Layout.fillWidth: true
                    spacing: 10
                    QQC2.Button {
                        id: goBack
                        text: path.t("Go back now", "Torna subito com'era")
                        onClicked: path.screens.stopTrying()
                    }
                    QQC2.Button {
                        highlighted: true
                        enabled: !path.screens.busy
                        text: path.t("Keep it like this", "Tieni così")
                        onClicked: {
                            path.kept = path.use;
                            path.screens.keep();
                            path.done = true;
                            path.step = 2;
                        }
                    }
                }
            }
            PathHint {
                page: path
                visible: path.screens.trying === 0
                text: path.use.length > 0 && path.use === path.screens.now ? path.t("It is already like this: there is nothing to change.", "È già così: non c'è nulla da cambiare.")
                                                                         : path.t("You try it for 15 seconds: if you cannot see, wait, and it all goes back by itself.", "Lo provi per 15 secondi: se non vedi nulla, aspetta, e torna tutto com'era da solo.")
            }
        }

        // 3. how it went
        ColumnLayout {
            visible: path.step === 2
            Layout.fillWidth: true
            spacing: Kirigami.Units.largeSpacing
            readonly property bool holds: path.screens.now === path.kept
            Kirigami.Heading {
                level: 2
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: !path.found ? path.t("The second screen is unplugged", "Il secondo schermo è staccato")
                    : !path.screens.canUndo && path.done ? path.t("Back as it was", "Tornato com'era")
                    : parent.holds ? path.t("Done", "Fatto") : path.t("The screens have changed since", "Nel frattempo gli schermi sono cambiati")
            }
            PathCard {
                page: path
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 16
                    Sketch { visible: path.found && ["right", "left", "same", "only"].includes(path.screens.now); use: path.screens.now }
                    ColumnLayout {
                        spacing: 2
                        QQC2.Label { Layout.fillWidth: true; wrapMode: Text.Wrap; text: path.found ? path.nameOf(path.screens.now) : path.t("In use: %1", "In uso: %1").arg(path.firstName); font.weight: Font.DemiBold }
                        PathHint { page: path; visible: path.found; text: "1: " + path.firstName + "    2: " + path.secondName }
                    }
                }
            }
            PathHint {
                page: path
                text: (path.found ? path.t("Unplug it whenever you like: the computer goes on with its own screen. ", "Puoi staccarlo quando vuoi: il computer continua con il suo schermo. ") : "")
                    + path.t("Resolution, size and exact position are on the page Screens.", "Risoluzione, dimensione e posizione precisa sono nella pagina Schermi.")
            }
            Kirigami.LinkButton { text: path.t("Open Screens", "Apri Schermi"); onClicked: kcm.open("kcm_ngscreens") }
        }

        // back and forward
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: Kirigami.Units.largeSpacing
            spacing: 10
            QQC2.Button {
                visible: path.step === 1 && path.screens.trying === 0
                text: path.t("Back", "Indietro")
                onClicked: path.step = 0
            }
            QQC2.Button {
                visible: path.step === 2 && path.screens.canUndo && path.found
                enabled: !path.screens.busy
                text: path.t("Undo", "Annulla")
                icon.name: "edit-undo"
                onClicked: {
                    path.screens.undo();
                    path.arrive();
                }
            }
            Item { Layout.fillWidth: true }
            QQC2.Button {
                id: forward
                visible: path.screens.trying === 0
                highlighted: true
                readonly property bool same: path.step === 1 && path.use === path.screens.now
                enabled: path.step === 0 ? path.found : path.step === 1 ? path.use.length > 0 && !path.screens.busy : true
                text: path.step === 0 ? path.t("Next: how to use it", "Avanti: come usarlo")
                    : path.step === 2 || same ? path.t("Close", "Chiudi")
                    : path.t("Try it for 15 seconds", "Prova per 15 secondi")
                onClicked: {
                    if (path.step === 0) {
                        const now = path.screens.now;
                        path.use = ["right", "left", "same", "only"].includes(now) ? now : "";
                        path.step = 1;
                    } else if (path.step === 2 || same) {
                        kcm.pop();
                    } else {
                        path.screens.tryUse(path.use);
                    }
                }
            }
        }
    }
}
