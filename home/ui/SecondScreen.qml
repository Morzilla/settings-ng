/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The guided path "Use a second screen": which one, how, a try that goes back by itself unless it is kept. Where the
// screens are in use already it is about arranging them, and starts from how they are now.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

GuidedPath {
    id: path
    title: !arranging ? t("A second screen", "Un secondo schermo") : onlyTwo ? t("The two screens", "I due schermi") : t("The screens", "Gli schermi")
    steps: arranging ? [t("The screens", "Gli schermi"), t("How to arrange them", "Come disporli"), t("Done", "Fatto")]
                     : [t("Plug it in", "Collegalo"), t("How to use it", "Come usarlo"), t("Done", "Fatto")]

    readonly property var screens: kcm.secondScreen
    readonly property bool found: screens.ready && screens.second.length > 0
    readonly property string firstName: screens.firstIsPanel ? t("The computer's screen", "Lo schermo del computer") : (screens.firstTitle || t("The main screen", "Lo schermo principale"))
    readonly property string secondName: {
        const other = screens.others.find(s => s.name === screens.second);
        return other ? other.title : "";
    }
    readonly property bool onlyTwo: screens.others.length === 1

    // They are both in use already: nothing to plug in, the question is how they are arranged. Decided once, as the page
    // opens: a second screen that is turned on from here does not change what the page is about
    property bool arranging: false
    property bool known: false
    function begin() {
        if (known || !screens.ready) {
            return;
        }
        known = true;
        arranging = found && screens.now !== "off" && screens.now !== "only";
        if (arranging && onlyTwo) {
            choose();
        }
    }
    // the step where one chooses: how it is now is what is chosen, until another one is
    function choose() {
        asked = false;
        use = screens.now === "off" ? "" : screens.now;
        step = 1;
    }
    Connections {
        target: path.screens
        function onChanged() {
            path.begin();
            // (somebody has arranged them otherwise meanwhile, and nothing else was chosen here)
            if (path.step === 1 && !path.asked && path.screens.trying === 0 && !path.screens.busy || path.use === "other" && path.screens.now !== "other") {
                path.use = path.screens.now === "off" ? "" : path.screens.now;
            }
        }
    }

    property string use: ""      // what is asked; empty until it is chosen
    property bool asked: false   // it was chosen here: until then it is how they are
    property string kept: ""     // what was kept at the end

    function nameOf(use) {
        switch (use) {
        case "right": return t("Beside, on the right", "Accanto, a destra");
        case "left": return t("Beside, on the left", "Accanto, a sinistra");
        case "above": return t("Above", "Sopra");
        case "below": return t("Below", "Sotto");
        case "same": return t("The same picture on both", "La stessa immagine su tutti e due");
        case "only": return t("Only the second screen", "Solo il secondo schermo");
        case "off": return t("The second screen is off", "Il secondo schermo è spento");
        default: return t("An arrangement of your own", "Una disposizione tua");
        }
    }

    Component.onCompleted: {
        screens.load();
        begin();
    }
    // left in the middle of a try: the screens go back at once
    Component.onDestruction: kcm.secondScreen.leave()

    // unplugged after having chosen how to use it: back to the beginning
    onFoundChanged: {
        if (!found && step === 1) {
            arranging = false;
            step = 0;
        }
    }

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
        property bool small
        width: Kirigami.Units.gridUnit * (small ? 2.6 : 4)
        height: Kirigami.Units.gridUnit * (small ? 1.6 : 2.6)
        radius: 5
        color: on ? Qt.alpha(path.accent, second ? 0.30 : 0.14) : "transparent"
        border.color: on ? path.accent : path.hint
        opacity: on ? 1 : 0.55
        QQC2.Label { anchors.centerIn: parent; text: parent.label; font.weight: Font.DemiBold; color: parent.on ? Kirigami.Theme.textColor : path.hint }
    }
    component Sketch: Item {
        id: sketch
        property string use
        readonly property bool stacked: use === "above" || use === "below"
        readonly property real unit: Kirigami.Units.gridUnit
        implicitHeight: unit * 3.4
        implicitWidth: unit * 8.2
        Accessible.ignored: true
        SmallScreen {
            label: "1"
            small: sketch.stacked
            on: sketch.use !== "only"
            x: sketch.stacked ? (parent.width - width) / 2 : sketch.use === "left" ? sketch.unit * 4.2 : sketch.use === "other" ? sketch.unit * 1.2 : 0
            y: sketch.stacked ? (sketch.use === "above" ? sketch.unit * 1.8 : 0) : sketch.use === "other" ? 0 : sketch.unit * 0.4
        }
        SmallScreen {
            label: sketch.use === "same" ? "1" : "2"
            second: true
            small: sketch.stacked
            x: sketch.stacked ? (parent.width - width) / 2 : sketch.use === "left" ? 0 : sketch.use === "other" ? sketch.unit * 3 : sketch.unit * 4.2
            y: sketch.stacked ? (sketch.use === "above" ? 0 : sketch.unit * 1.8) : sketch.use === "other" ? sketch.unit * 0.8 : sketch.unit * 0.4
        }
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
                    : path.screens.others.length > 1 ? path.arranging ? path.t("Which screen do you want to move?", "Quale schermo vuoi spostare?") : path.t("Which screen do you want to use?", "Quale schermo vuoi usare?") : path.t("Here it is", "Eccolo")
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
                    text: modelData.title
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
            Kirigami.Heading { level: 2; text: path.arranging ? path.t("How do you want to arrange them?", "Come vuoi disporli?") : path.t("How do you want to use it?", "Come vuoi usarlo?"); wrapMode: Text.Wrap; Layout.fillWidth: true }
            PathHint { page: path; text: "1: " + path.firstName + "    2: " + path.secondName }
            GridLayout {
                id: ways
                Layout.fillWidth: true
                // (six: in rows of three or two, that leave none alone)
                columns: path.screens.trying > 0 || path.width < Kirigami.Units.gridUnit * 24 ? 1 : path.width > Kirigami.Units.gridUnit * 42 ? 3 : 2
                columnSpacing: 12
                rowSpacing: 12
                Repeater {
                    model: [
                        // (one that is none of the others: it is there to be left as it is)
                        { use: "other", text: "" },
                        { use: "right", text: path.t("More room: the pointer goes over by the right edge", "Più spazio: il puntatore passa dal bordo destro") },
                        { use: "left", text: path.t("More room: the pointer goes over by the left edge", "Più spazio: il puntatore passa dal bordo sinistro") },
                        { use: "above", text: path.t("More room: the pointer goes over by the top edge", "Più spazio: il puntatore passa dal bordo in alto") },
                        { use: "below", text: path.t("More room: the pointer goes over by the bottom edge", "Più spazio: il puntatore passa dal bordo in basso") },
                        { use: "same", text: path.t("To show something to others", "Per far vedere qualcosa agli altri") },
                        { use: "only", text: path.screens.canOnly ? path.t("The other one goes dark", "L'altro si spegne") : path.t("Not here: the other one cannot be turned off", "Qui no: l'altro non si può spegnere") }
                    ]
                    delegate: PathChoice {
                        id: way
                        required property var modelData
                        readonly property bool isNow: path.screens.trying === 0 && path.screens.now === modelData.use
                        page: path
                        chosen: path.use === modelData.use
                        visible: modelData.use === "other" ? path.screens.now === "other" && path.screens.trying === 0 : path.screens.trying === 0 || chosen
                        Layout.columnSpan: modelData.use === "other" ? ways.columns : 1
                        enabled: modelData.use !== "only" || path.screens.canOnly || chosen
                        onClicked: {
                            if (path.screens.trying === 0 && !path.screens.busy) {
                                path.use = modelData.use;
                                path.asked = true;
                            }
                        }
                        text: path.nameOf(modelData.use)
                        Accessible.description: isNow ? path.t("As it is now", "Com'è ora") : modelData.text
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
                    Sketch { visible: path.found && path.screens.now !== "off"; use: path.screens.now }
                    ColumnLayout {
                        spacing: 2
                        QQC2.Label { Layout.fillWidth: true; wrapMode: Text.Wrap; text: path.found ? path.nameOf(path.screens.now) : path.t("In use: %1", "In uso: %1").arg(path.firstName); font.weight: Font.DemiBold }
                        PathHint { page: path; visible: path.found; text: "1: " + path.firstName + "    2: " + path.secondName }
                    }
                }
            }
            PathHint {
                page: path
                text: (path.found ? path.screens.firstIsPanel ? path.t("Unplug it whenever you like: the computer goes on with its own screen. ", "Puoi staccarlo quando vuoi: il computer continua con il suo schermo. ")
                                                                    : path.t("Unplug it whenever you like: the computer goes on with the other screen. ", "Puoi staccarlo quando vuoi: il computer continua con l'altro schermo. ") : "")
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
                // (with two that are in use already there is nothing to go back to)
                visible: path.step === 1 && path.screens.trying === 0 && !(path.arranging && path.onlyTwo)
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
                text: path.step === 0 ? path.arranging ? path.t("Next: how to arrange them", "Avanti: come disporli") : path.t("Next: how to use it", "Avanti: come usarlo")
                    : path.step === 2 || same ? path.t("Close", "Chiudi")
                    : path.t("Try it for 15 seconds", "Prova per 15 secondi")
                onClicked: {
                    if (path.step === 0) {
                        path.choose();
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
