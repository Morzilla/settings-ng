/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The guided path "Make the battery last longer": what is using it, the power profile, the screen, what will change.
// Nothing is set before the last step. The times hold only on battery; the profile and the light are set when it is
// unplugged, and nobody puts them back when it is plugged in again, unless they are set for that too: it is said here.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import "battery.mjs" as Logic

GuidedPath {
    id: path
    title: t("Battery", "Batteria")
    steps: [t("What uses it", "Cosa la consuma"), t("Energy", "Energia"), t("Screen", "Schermo"), t("Summary", "Riepilogo")]

    readonly property var saver: kcm.batterySaver
    readonly property var facts: saver.facts
    readonly property bool usable: saver.ready && saver.hasBattery

    // how things were when the path began, and what is chosen
    property var before: ({ profile: "", brightness: -1, dim: 120, off: 300, locked: false, pluggedProfile: "", pluggedBrightness: -1 })
    property string profile: ""
    property int brightness: -1
    property int dim: 120
    property int off: 300
    property bool undone: false

    function begin() {
        before = saver.settings;
        profile = before.profile;
        brightness = before.brightness;
        dim = before.dim;
        off = before.off;
    }
    readonly property var wanted: {
        const map = {};
        if (profile !== before.profile) {
            map.profile = profile;
        }
        if (brightness !== before.brightness) {
            map.brightness = brightness;
        }
        if (dim !== before.dim) {
            map.dim = dim;
        }
        if (off !== before.off) {
            map.off = off;
        }
        return map;
    }
    readonly property bool changes: Object.keys(wanted).length > 0

    Component.onCompleted: {
        begin();
        saver.start();
    }
    Component.onDestruction: kcm.batterySaver.stop()

    function profileName(id) {
        switch (id) {
        case "power-saver": return t("Saving", "Risparmio");
        case "balanced": return t("Balanced", "Bilanciato");
        case "performance": return t("Performance", "Prestazioni");
        case "": return t("No change by itself", "Nessun cambio da solo");
        default: return id;
        }
    }
    function duration(seconds) {
        if (seconds <= 0) {
            return t("never", "mai");
        }
        if (seconds < 60) {
            return t("%1 seconds", "%1 secondi").arg(seconds);
        }
        const minutes = Math.round(seconds / 6) / 10;
        return minutes === 1 ? t("1 minute", "1 minuto") : t("%1 minutes", "%1 minuti").arg(Number(minutes).toLocaleString(Qt.locale(), "f", minutes % 1 ? 1 : 0));
    }
    function timeLeft(seconds) {
        const [hours, minutes] = Logic.hoursAndMinutes(seconds);
        return hours > 0 ? t("about %1 h %2 min", "circa %1 h %2 min").arg(hours).arg(minutes) : t("about %1 min", "circa %1 min").arg(minutes);
    }
    function brightnessName(value) {
        return value < 0 ? t("as it is", "com'è") : value + "%";
    }

    // what happens to a profile, or a light, when it is plugged in again
    function pluggedAgain(back) {
        return back.length > 0 ? t("When you plug it in again it goes to: %1.", "Quando riattacchi la spina passa a: %1.").arg(back)
                               : t("When you plug it in again it stays like this, until you change it.", "Quando riattacchi la spina resta così, finché non lo cambi.");
    }
    // (what is about to be set, or has just been, and will stay)
    readonly property bool energyStays: (wanted.profile ?? "").length > 0 && before.pluggedProfile.length === 0
    readonly property bool lightStays: (wanted.brightness ?? -1) >= 0 && before.pluggedBrightness < 0

    // a time, among a few: the one in use is always there
    component Times: Flow {
        id: times
        property var choices
        property int inUse
        property int value
        property string what
        signal chosen(int seconds)
        Layout.fillWidth: true
        spacing: 8
        Repeater {
            model: times.choices.includes(times.inUse) ? times.choices : times.choices.concat([times.inUse]).sort((a, b) => (a || 1e9) - (b || 1e9))
            delegate: PathChoice {
                id: time
                required property int modelData
                page: path
                padding: 9
                leftPadding: 14
                rightPadding: 14
                chosen: times.value === modelData
                onClicked: times.chosen(modelData)
                text: path.duration(modelData)
                Accessible.name: times.what + ": " + text
                contentItem: QQC2.Label { text: time.text; color: time.chosen && !path.dark ? path.accent : Kirigami.Theme.textColor; font.weight: Font.Medium }
            }
        }
    }

    ColumnLayout {
        spacing: Kirigami.Units.gridUnit

        PathSteps { page: path; visible: !path.saver.ready || path.saver.hasBattery }

        Kirigami.InlineMessage {
            Layout.fillWidth: true
            visible: path.saver.error.length > 0
            type: path.saver.error === "write" ? Kirigami.MessageType.Error : Kirigami.MessageType.Warning
            text: path.saver.error === "write" ? path.t("The settings could not be saved.", "Non sono riuscito a salvare le impostazioni.")
                                               : path.t("Saved, but KDE's power service does not answer: it will read them the next time you log in.", "Salvato, ma il servizio energia di KDE non risponde: le leggerà al prossimo accesso.")
        }
        Kirigami.InlineMessage {
            Layout.fillWidth: true
            visible: path.usable && path.before.locked
            type: Kirigami.MessageType.Information
            text: path.t("Whoever manages this computer has locked these settings: you can look, not change.", "Chi gestisce questo computer ha bloccato queste impostazioni: puoi guardare, non cambiare.")
        }

        Kirigami.PlaceholderMessage {
            Layout.fillWidth: true
            Layout.topMargin: Kirigami.Units.gridUnit * 2
            visible: path.saver.ready && !path.saver.hasBattery
            icon.name: "battery-missing-symbolic"
            text: path.t("I cannot find a battery", "Non trovo una batteria")
            explanation: path.t("This path is for computers that run on one.", "Questo percorso è per i computer che ne hanno una.")
        }

        // 1. what is using it
        ColumnLayout {
            visible: path.step === 0 && path.usable
            Layout.fillWidth: true
            spacing: Kirigami.Units.largeSpacing
            Kirigami.Heading {
                level: 2
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: (path.facts.percent !== undefined ? path.t("Battery at %1%", "Batteria al %1%").arg(path.facts.percent) : path.t("The battery", "La batteria"))
                    + (path.facts.seconds !== undefined ? path.t(", %1 left", ", ne resta per %1").arg(path.timeLeft(path.facts.seconds)) : "")
            }
            PathHint {
                page: path
                text: path.facts.watts !== undefined ? path.t("Right now the whole computer uses %1 watts.", "In questo momento tutto il computer consuma %1 watt.").arg(Number(path.facts.watts).toLocaleString(Qt.locale(), "f", 1))
                    : path.facts.onBattery === false ? path.t("It is plugged in: how much it uses can be read only when it runs on battery.", "È collegato alla corrente: quanto consuma si può leggere solo quando va a batteria.")
                                                     : path.t("This computer does not say how much it uses.", "Questo computer non dice quanto consuma.")
            }
            PathCard {
                page: path
                QQC2.Label { Layout.fillWidth: true; wrapMode: Text.Wrap; text: path.t("The programs working hardest now", "I programmi che lavorano di più adesso"); font.weight: Font.DemiBold }
                Repeater {
                    model: path.saver.programs
                    delegate: RowLayout {
                        id: program
                        required property var modelData
                        readonly property int percent: Math.max(1, Math.round(modelData.share * 100))
                        Layout.fillWidth: true
                        spacing: 12
                        Accessible.role: Accessible.StaticText
                        Accessible.name: modelData.name + ", " + percent + "%"
                        Kirigami.Icon { implicitWidth: 24; implicitHeight: 24; source: program.modelData.icon }
                        QQC2.Label { Layout.preferredWidth: Kirigami.Units.gridUnit * 10; text: program.modelData.name; elide: Text.ElideRight }
                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: 6
                            radius: 3
                            color: path.veil
                            Rectangle { width: Math.max(6, parent.width * program.modelData.share); height: 6; radius: 3; color: path.accent }
                        }
                        QQC2.Label { Layout.preferredWidth: Kirigami.Units.gridUnit * 2.5; horizontalAlignment: Text.AlignRight; text: program.percent + "%"; font.weight: Font.DemiBold }
                    }
                }
                // (the first look takes a few seconds: rows still to fill, so that the card does not jump when they come)
                Repeater {
                    model: path.saver.programsKnown ? 0 : 3
                    delegate: RowLayout {
                        id: waiting
                        required property int index
                        Layout.fillWidth: true
                        spacing: 12
                        Accessible.ignored: true
                        SequentialAnimation on opacity {
                            running: waiting.visible && Kirigami.Units.longDuration > 1
                            loops: Animation.Infinite
                            NumberAnimation { from: 1; to: 0.45; duration: 700; easing.type: Easing.InOutSine }
                            NumberAnimation { from: 0.45; to: 1; duration: 700; easing.type: Easing.InOutSine }
                        }
                        Rectangle { implicitWidth: 24; implicitHeight: 24; radius: 7; color: path.veil }
                        Item {
                            Layout.preferredWidth: Kirigami.Units.gridUnit * 10
                            implicitHeight: 10
                            Rectangle { width: parent.width * [0.8, 0.55, 0.68][waiting.index]; height: 10; radius: 5; color: path.veil }
                        }
                        Rectangle { Layout.fillWidth: true; implicitHeight: 6; radius: 3; color: path.veil }
                        Item { Layout.preferredWidth: Kirigami.Units.gridUnit * 2.5 }
                    }
                }
                RowLayout {
                    visible: !path.saver.programsKnown
                    Layout.fillWidth: true
                    spacing: 8
                    QQC2.BusyIndicator { implicitWidth: 22; implicitHeight: 22; running: visible }
                    PathHint { page: path; text: path.t("Watching for a few seconds…", "Guardo per qualche secondo…") }
                }
                PathHint {
                    page: path
                    visible: path.saver.programsKnown && path.saver.programs.length === 0
                    text: path.t("None in particular: they are all almost at rest.", "Nessuno in particolare: sono tutti quasi fermi.")
                }
                PathHint {
                    page: path
                    text: path.t("Share of the processor's work. The computer does not measure the battery each program uses, but whoever works more usually uses more: if you do not need it, close it.",
                                 "Parte del lavoro del processore. Il computer non misura la batteria usata da ogni programma, ma di solito chi lavora di più consuma di più: se non ti serve, chiudilo.")
                }
            }
            PathCard {
                page: path
                visible: path.saver.awake.length > 0
                QQC2.Label { Layout.fillWidth: true; wrapMode: Text.Wrap; font.weight: Font.DemiBold; text: path.t("Keeping the computer awake: ", "Tiene sveglio il computer: ") + path.saver.awake.join(", ") }
                PathHint { page: path; text: path.t("Until it stops, the screen may not dim and the computer may not go to sleep by itself.", "Finché non smette, lo schermo può non abbassarsi e il computer può non sospendersi da solo.") }
            }
        }

        // 2. the power profile
        ColumnLayout {
            visible: path.step === 1
            Layout.fillWidth: true
            spacing: Kirigami.Units.largeSpacing
            Kirigami.Heading { level: 2; text: path.t("When you unplug it, how should it run?", "Quando stacchi la spina, come deve andare?"); wrapMode: Text.Wrap; Layout.fillWidth: true }
            PathHint {
                page: path
                text: path.saver.profiles.length > 0 ? path.t("It is set every time you unplug it.", "Si imposta ogni volta che stacchi la spina.")
                        + (path.profile.length > 0 ? " " + path.pluggedAgain(path.before.pluggedProfile.length > 0 ? path.profileName(path.before.pluggedProfile) : "") : "")
                    : !path.saver.service ? path.t("KDE's power service does not answer: the profiles cannot be seen now.", "Il servizio energia di KDE non risponde: adesso i profili non si possono vedere.")
                                          : path.t("This computer has no power profiles to choose from. Go on: the screen matters more.", "Questo computer non ha profili di energia da scegliere. Vai avanti: lo schermo conta di più.")
            }
            GridLayout {
                Layout.fillWidth: true
                visible: path.saver.profiles.length > 0
                columns: path.wide ? 3 : 1
                columnSpacing: 12
                rowSpacing: 12
                Repeater {
                    model: {
                        const list = [];
                        if (path.saver.profiles.includes("power-saver")) {
                            list.push({ id: "power-saver", text: path.t("Lasts longest. Heavy programs are slower.", "Dura di più. I programmi pesanti vanno più piano.") });
                        }
                        if (path.saver.profiles.includes("balanced")) {
                            list.push({ id: "balanced", text: path.t("Fast when needed, otherwise it saves.", "Veloce quando serve, altrimenti risparmia.") });
                        }
                        // (what is set now is always there to be kept)
                        if (path.before.profile === "performance") {
                            list.push({ id: "performance", text: path.t("As fast as it can: the battery runs out first.", "Più veloce che può: la batteria finisce prima.") });
                        }
                        list.push({ id: "", text: path.t("It stays on the one you use when it is plugged in.", "Resta quello che usi quando è attaccato alla corrente.") });
                        return list;
                    }
                    delegate: PathChoice {
                        id: way
                        required property var modelData
                        page: path
                        enabled: !path.before.locked
                        chosen: path.profile === modelData.id
                        onClicked: path.profile = modelData.id
                        text: path.profileName(modelData.id)
                        Accessible.description: modelData.text
                        contentItem: ColumnLayout {
                            spacing: 4
                            QQC2.Label { Layout.fillWidth: true; wrapMode: Text.Wrap; text: way.text; font.weight: Font.DemiBold; color: way.chosen && !path.dark ? path.accent : Kirigami.Theme.textColor }
                            PathHint { page: path; text: way.modelData.text }
                            PathHint { page: path; visible: way.modelData.id === path.before.profile; text: path.t("As it is now", "Com'è ora") }
                            Item { Layout.fillHeight: true }
                        }
                    }
                }
            }
        }

        // 3. the screen
        ColumnLayout {
            visible: path.step === 2
            Layout.fillWidth: true
            spacing: Kirigami.Units.largeSpacing
            Kirigami.Heading { level: 2; text: path.t("And the screen, when it runs on battery?", "E lo schermo, quando va a batteria?"); wrapMode: Text.Wrap; Layout.fillWidth: true }
            PathHint { page: path; text: path.t("It is often what uses the most.", "Spesso è quello che consuma di più.") }
            PathCard {
                page: path
                visible: path.saver.brightness >= 0
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12
                    QQC2.Label { Layout.fillWidth: true; wrapMode: Text.Wrap; text: path.t("Turn the light down when I unplug it", "Abbassa la luce quando stacco la spina"); font.weight: Font.DemiBold }
                    QQC2.Switch {
                        enabled: !path.before.locked
                        checked: path.brightness >= 0
                        Accessible.name: path.t("Turn the light down when I unplug it", "Abbassa la luce quando stacco la spina")
                        onToggled: path.brightness = checked ? (path.before.brightness >= 0 ? path.before.brightness : Logic.lowerLight(path.saver.brightness)) : -1
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    visible: path.brightness >= 0
                    spacing: 12
                    QQC2.Slider {
                        Layout.fillWidth: true
                        enabled: !path.before.locked
                        from: 10
                        to: 100
                        stepSize: 5
                        value: path.brightness
                        onMoved: path.brightness = Math.round(value)
                        Accessible.name: path.t("Brightness on battery", "Luminosità a batteria")
                    }
                    QQC2.Label { Layout.preferredWidth: Kirigami.Units.gridUnit * 2.5; horizontalAlignment: Text.AlignRight; text: path.brightness + "%"; font.weight: Font.DemiBold }
                }
                PathHint {
                    page: path
                    visible: path.brightness >= path.saver.brightness
                    text: path.t("The light is already at this level now, or lower: unplugging it now would not turn it down.", "Adesso la luce è già a questo livello, o più bassa: staccando la spina ora non si abbasserebbe.")
                }
                PathHint { page: path; visible: path.brightness >= 0; text: path.pluggedAgain(path.before.pluggedBrightness >= 0 ? path.before.pluggedBrightness + "%" : "") }
                PathHint { page: path; text: path.t("Now it is at %1%. You can always change it with the keys.", "Adesso è al %1%. Puoi sempre cambiarla con i tasti.").arg(path.saver.brightness) }
            }
            PathCard {
                page: path
                enabled: !path.before.locked
                QQC2.Label { Layout.fillWidth: true; wrapMode: Text.Wrap; text: path.t("If you touch nothing, it dims after", "Se non tocchi nulla, si abbassa dopo"); font.weight: Font.DemiBold }
                Times { choices: [30, 60, 120, 300, 0]; inUse: path.before.dim; value: path.dim; what: path.t("Dims after", "Si abbassa dopo"); onChosen: seconds => path.dim = seconds }
                QQC2.Label { Layout.fillWidth: true; Layout.topMargin: 6; wrapMode: Text.Wrap; text: path.t("and turns off after", "e si spegne dopo"); font.weight: Font.DemiBold }
                Times { choices: [60, 120, 300, 600, 0]; inUse: path.before.off; value: path.off; what: path.t("Turns off after", "Si spegne dopo"); onChosen: seconds => path.off = seconds }
                PathHint {
                    page: path
                    visible: path.off > 0 && path.dim >= path.off
                    text: path.t("Like this it turns off before it dims.", "Così si spegne prima di abbassarsi.")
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
                text: path.saver.busy ? path.t("One moment…", "Un momento…") : path.done ? path.t("Saved", "Salvato") : path.undone && !path.changes ? path.t("Back as it was", "Tornato com'era") : path.changes ? path.t("On battery, this will change", "A batteria cambierà questo") : path.t("Nothing to change", "Non c'è nulla da cambiare")
            }
            PathCard {
                page: path
                visible: path.changes
                Repeater {
                    model: {
                        const rows = [];
                        const row = (what, from, to) => rows.push({ what: what, how: from + " → " + to });
                        if (path.wanted.profile !== undefined) {
                            row(path.t("Energy", "Energia"), path.profileName(path.before.profile), path.profileName(path.profile));
                        }
                        if (path.wanted.brightness !== undefined) {
                            row(path.t("Light of the screen", "Luce dello schermo"), path.brightnessName(path.before.brightness), path.brightnessName(path.brightness));
                        }
                        if (path.wanted.dim !== undefined) {
                            row(path.t("Dims after", "Si abbassa dopo"), path.duration(path.before.dim), path.duration(path.dim));
                        }
                        if (path.wanted.off !== undefined) {
                            row(path.t("Turns off after", "Si spegne dopo"), path.duration(path.before.off), path.duration(path.off));
                        }
                        return rows;
                    }
                    delegate: GridLayout {
                        id: change
                        required property var modelData
                        Layout.fillWidth: true
                        columns: path.wide ? 2 : 1
                        rowSpacing: 1
                        QQC2.Label { Layout.fillWidth: true; Layout.preferredWidth: 1; text: change.modelData.what; font.weight: Font.Medium; wrapMode: Text.Wrap }
                        QQC2.Label { Layout.fillWidth: true; Layout.preferredWidth: 1; horizontalAlignment: path.wide ? Text.AlignRight : Text.AlignLeft; text: change.modelData.how; font.weight: Font.DemiBold; wrapMode: Text.Wrap }
                    }
                }
            }
            PathHint {
                page: path
                visible: path.changes && (path.energyStays || path.lightStays)
                text: path.energyStays && path.lightStays ? path.t("When you plug it in again, energy and light stay like this until you change them.", "Quando riattacchi la spina, energia e luce restano così finché non le cambi.")
                    : path.energyStays ? path.t("When you plug it in again, energy stays like this until you change it.", "Quando riattacchi la spina, l'energia resta così finché non la cambi.")
                                       : path.t("When you plug it in again, the light stays like this until you change it.", "Quando riattacchi la spina, la luce resta così finché non la cambi.")
            }
            // what can be seen of it already
            PathHint {
                page: path
                visible: path.done && !path.saver.busy && path.saver.service
                text: path.facts.onBattery === false ? path.t("It is plugged in: you will see it when you unplug it.", "È attaccato alla corrente: lo vedrai quando stacchi la spina.")
                    : path.facts.onBattery === true ? path.t("It runs on battery, so it holds from now.", "Va a batteria, quindi vale da subito.")
                        + (path.saver.currentProfile.length > 0 ? path.t(" Energy now: %1.", " Energia adesso: %1.").arg(path.profileName(path.saver.currentProfile)) : "")
                        + (path.saver.brightness >= 0 ? path.t(" Light now: %1%.", " Luce adesso: %1%.").arg(path.saver.brightness) : "")
                    : ""
            }
            PathHint {
                page: path
                visible: text.length > 0
                text: path.done ? path.t("You can undo it all as long as this page is open. When the battery is almost empty KDE uses its own, stricter settings.", "Puoi annullare tutto finché questa pagina è aperta. Quando la batteria è quasi scarica KDE usa impostazioni sue, più severe.")
                    : path.changes ? path.t("Once applied you can still undo it all, as long as this page is open.", "Dopo averlo applicato puoi ancora annullare tutto, finché questa pagina è aperta.")
                    : path.undone ? "" : path.t("You kept everything as it is.", "Hai lasciato tutto com'è.")
            }
            Kirigami.LinkButton { text: path.t("All the energy settings", "Tutte le impostazioni dell'energia"); onClicked: kcm.open("kcm_powerdevilprofilesconfig") }
        }

        // back and forward
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: Kirigami.Units.largeSpacing
            spacing: 10
            QQC2.Button {
                visible: path.step > 0 && !path.done
                text: path.t("Back", "Indietro")
                onClicked: path.step = Math.max(0, path.step - 1)
            }
            QQC2.Button {
                visible: path.done && path.saver.canUndo
                enabled: !path.saver.busy
                text: path.t("Undo it all", "Annulla tutto")
                icon.name: "edit-undo"
                onClicked: {
                    path.saver.undo();
                    path.done = false;
                    path.undone = true;
                    path.begin();
                    path.arrive();
                }
            }
            Item { Layout.fillWidth: true }
            QQC2.Button {
                highlighted: true
                enabled: path.saver.ready && !path.saver.busy
                readonly property bool last: !path.usable || (path.step === 3 && (path.done || !path.changes))
                text: last ? path.t("Close", "Chiudi") : path.step < 3 ? path.t("Next: ", "Avanti: ") + path.steps[path.step + 1].toLowerCase() : path.t("Apply", "Applica")
                onClicked: {
                    if (last) {
                        kcm.pop();
                    } else if (path.step < 3) {
                        path.step += 1;
                    } else {
                        path.saver.apply(path.wanted);
                        path.done = path.saver.error !== "write";
                    }
                }
            }
        }
    }
}
