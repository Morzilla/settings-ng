/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The guided path "Bluetooth headphones or speakers": which ones, connecting them, hearing them. The last step looks,
// one by one, at what keeps them silent, and puts right what the computer can.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import QtQml
import org.kde.kirigami as Kirigami
import org.kde.bluezqt as BluezQt
import org.kde.plasma.private.volume as Vol
import "headphones.mjs" as Logic

GuidedPath {
    id: path
    title: t("Headphones and speakers", "Cuffie e altoparlanti")
    steps: [t("Which ones", "Quali sono"), t("Connect them", "Collegarle"), t("Hear them", "Sentirle")]

    readonly property var manager: BluezQt.Manager
    readonly property bool on: manager.bluetoothOperational
    readonly property var adapter: manager.usableAdapter

    // the ones chosen; the name is kept apart, for when they go out of sight
    property var device: null
    property string deviceName
    property string address
    readonly property bool connected: device !== null && device.connected

    // "" (not begun), "pair", "connect", or how it ended badly (headphones.mjs, reasonOf), or "half": paired only
    property string stage: ""
    readonly property bool working: stage === "pair" || stage === "connect"
    property int attempt: 0 // (an answer that belongs to an attempt given up is not listened to)

    property bool settled: false   // Bluetooth has had the time to say whether it is there
    property bool turningOn: false
    property bool turnOnFailed: false
    property bool searching: false
    property string searchEnd: "" // how the last search ended: "none" (nothing found), "failed" (it did not begin)

    function isAudio(d) {
        return d !== null && d !== undefined && Logic.isAudio(d.deviceClass, d.icon, d.uuids);
    }
    readonly property int known: {
        let n = 0;
        for (const d of manager.devices) {
            n += d.paired && isAudio(d) ? 1 : 0;
        }
        return n;
    }
    readonly property int nearby: {
        let n = 0;
        for (const d of manager.devices) {
            n += !d.paired && isAudio(d) ? 1 : 0;
        }
        return n;
    }

    function turnOn() {
        // (as Plasma's own switch does: an adapter can be off without being blocked)
        turnOnFailed = false;
        turningOn = true;
        manager.bluetoothBlocked = false;
        manager.adapters.forEach(a => { a.powered = true; });
        turnOnTimer.restart();
    }
    Timer {
        id: turnOnTimer
        interval: 4000
        onTriggered: {
            path.turningOn = false;
            path.turnOnFailed = !path.on;
        }
    }
    onOnChanged: {
        if (on) {
            turningOn = false;
            turnOnFailed = false;
        } else {
            searching = false;
            searchEnd = "";
        }
    }
    Timer { interval: 2500; running: true; onTriggered: path.settled = true }

    function search() {
        if (adapter) {
            searching = true;
            searchEnd = "";
            const call = adapter.startDiscovery();
            call.finished.connect(c => {
                if (c.error && c.error !== 8) { // (8: it was searching already)
                    path.searching = false;
                    path.searchEnd = "failed";
                    searchTimer.stop();
                }
            });
            searchTimer.restart();
        }
    }
    function stopSearch() {
        if (searching) {
            searching = false;
            searchTimer.stop();
            if (adapter) {
                adapter.stopDiscovery();
            }
        }
    }
    Timer {
        id: searchTimer
        interval: 60000
        onTriggered: {
            path.stopSearch();
            path.searchEnd = path.nearby === 0 ? "none" : "";
        }
    }
    function searchAgain() {
        heard = "";
        stage = "";
        step = 0;
        search();
    }

    function choose(d) {
        device = d;
        deviceName = d.name;
        address = d.address;
        stage = "";
    }
    Connections {
        target: path.manager
        function onDeviceRemoved(d) {
            if (d === path.device) {
                // (BlueZ forgets the ones it does not know after half a minute: what went wrong is still to be read)
                const reason = path.working || path.stage === "" ? "silent" : path.stage;
                path.giveUp();
                path.stage = path.step === 1 ? reason : "";
                path.device = null;
            }
        }
        function onDeviceAdded(d) {
            if (path.device === null && path.address.length > 0 && d.address === path.address) {
                path.device = d;
            }
        }
    }

    function connectNow() {
        stopSearch();
        const mine = ++attempt;
        const d = device;
        if (d.paired) {
            join();
            return;
        }
        stage = "pair";
        d.pair().finished.connect(c => {
            if (mine !== path.attempt) {
                return;
            }
            if (c.error === 98 && !d.paired) {
                // (D-Bus waits 25 seconds, who has to answer a question on the screen can take more: it goes on)
                pairTimer.restart();
            } else if (c.error && c.error !== 6 && !d.paired) { // (6: paired already)
                path.stage = Logic.reasonOf(c.error);
            } else {
                join();
            }
        });
    }
    function join() {
        const mine = attempt;
        const d = device;
        stage = "connect";
        d.trusted = true; // (without this they could not come back by themselves when they are turned on)
        d.connectToDevice().finished.connect(c => {
            if (mine !== path.attempt) {
                return;
            }
            if (c.error && c.error !== 10 && !d.connected) { // (10: connected already)
                if (c.error === 98) {
                    d.disconnectFromDevice(); // (nothing goes on behind what is told)
                }
                path.stage = "half";
            } else {
                path.stage = "";
            }
        });
    }
    Timer {
        id: pairTimer
        interval: 40000
        onTriggered: {
            path.giveUp();
            path.stage = "silent";
        }
    }
    Connections {
        target: path.device
        function onPairedChanged() {
            if (pairTimer.running && path.device.paired) {
                pairTimer.stop();
                path.join();
            }
        }
    }
    function giveUp() {
        pairTimer.stop();
        if (stage === "pair" && device) {
            device.cancelPairing();
        } else if (stage === "connect" && device) {
            device.disconnectFromDevice(); // (or they would connect all the same, a moment later)
        }
        ++attempt;
        stage = "";
    }

    Component.onDestruction: {
        giveUp();
        stopSearch();
    }

    // the outputs of the sound: the one of these headphones, and where it went before
    property int outputs: 0
    Instantiator {
        id: sinks
        model: Vol.SinkModel {}
        delegate: QtObject {
            required property var model
            readonly property string name: model.Name ?? ""
            readonly property string title: model.Description ?? ""
            readonly property bool isDefault: model.Default ?? false
            readonly property var object: model.PulseObject
            readonly property bool own: Logic.isOutputOf(path.address, name, model.Properties)
            function use() {
                model.Default = true;
            }
        }
        onObjectAdded: path.outputs = count
        onObjectRemoved: path.outputs = count
    }
    function output(test) {
        for (let i = 0; i < outputs; ++i) {
            const s = sinks.objectAt(i);
            if (s && test(s)) {
                return s;
            }
        }
        return null;
    }
    readonly property var own: output(s => s.own)
    readonly property var current: output(s => s.isDefault)
    property string before      // the output there was before connecting them, by its name
    property bool moved: false  // (the sound was sent to them from here, or went by itself when they connected)
    readonly property var previous: output(s => s.name === before && !s.own)
    onCurrentChanged: {
        // (headphones turned on now take the sound by themselves: the output from before them is the one to keep)
        if (current && !current.own && step === 0 && (before === "" || !Logic.isBluetooth(current.name))) {
            before = current.name;
        }
    }
    readonly property bool heardHere: own !== null && own.isDefault
    onHeardHereChanged: if (heardHere && step > 0) moved = true

    property bool waited: false // (the output comes a moment after the connection)
    Timer { id: outputTimer; interval: 6000; onTriggered: path.waited = true }
    function listen() {
        step = 2;
        moved = moved || (heardHere && previous !== null);
        waited = false;
        outputTimer.restart();
    }

    // the test sound, and what was said of it
    property string heard: "" // "", "asked", "yes", "no"
    property bool testFailed: false
    onHeardChanged: {
        if (heard !== "asked") {
            rightSide.stop();
        }
        if (heard === "yes" || heard === "no") {
            Qt.callLater(arrive);
        }
    }
    // (it must outlive the page: plasma-pa's is told that a sound has ended even when it is no longer there)
    property var tester: null
    Component {
        id: testerMaker
        Vol.SpeakerTest {
            sink: path.own ? path.own.object : null
            onShowErrorMessage: path.testFailed = true
        }
    }
    Timer { id: rightSide; interval: 1500; onTriggered: if (path.own) path.tester.testChannel("front-right") }
    function test() {
        testFailed = false;
        heard = "asked";
        if (!tester) {
            tester = testerMaker.createObject(Qt.application);
        }
        const channels = own.object.rawChannels ?? [];
        if (channels.includes("front-left") && channels.includes("front-right")) {
            tester.testChannel("front-left");
            rightSide.restart();
        } else {
            tester.testChannel(channels.length > 0 ? channels[0] : "mono");
        }
    }
    readonly property int volume: own ? Math.round(own.object.volume / 65536 * 100) : -1
    readonly property bool silent: own !== null && (own.object.muted || volume < 10)

    // a device to choose
    component DeviceChoice: PathChoice {
        id: entry
        property var dev
        page: path
        Layout.fillHeight: false
        chosen: path.device !== null && path.device === dev
        text: dev ? dev.name : ""
        onClicked: path.choose(dev)
        contentItem: RowLayout {
            spacing: 12
            Kirigami.Icon { implicitWidth: 28; implicitHeight: 28; source: entry.dev ? entry.dev.icon : "audio-headphones" }
            QQC2.Label { Layout.fillWidth: true; text: entry.text; font.weight: Font.Medium; elide: Text.ElideRight }
            QQC2.Label {
                visible: text.length > 0
                text: !entry.dev ? "" : entry.dev.connected ? path.t("connected", "collegato") : entry.dev.paired ? path.t("already known", "già conosciuto") : ""
                color: path.hint
                font: Kirigami.Theme.smallFont
            }
        }
    }

    // one thing that was looked at: a mark, what it is, and what puts it right
    component Check: RowLayout {
        id: check
        property bool ok
        property string good
        property string bad
        property string fix
        signal fixed()
        Layout.fillWidth: true
        spacing: 12
        Accessible.role: Accessible.StaticText
        Accessible.name: ok ? good : bad
        Kirigami.Icon {
            implicitWidth: 22
            implicitHeight: 22
            source: check.ok ? "emblem-ok-symbolic" : "emblem-important-symbolic"
            isMask: true
            color: check.ok ? path.good : Kirigami.Theme.neutralTextColor
        }
        QQC2.Label { Layout.fillWidth: true; wrapMode: Text.Wrap; text: check.ok ? check.good : check.bad }
        QQC2.Button { visible: !check.ok && check.fix.length > 0; text: check.fix; onClicked: check.fixed() }
    }

    ColumnLayout {
        spacing: Kirigami.Units.gridUnit

        PathSteps { page: path }

        // Bluetooth is not there, or is off
        PathCard {
            page: path
            visible: !path.on && (path.settled || path.manager.adapters.length > 0)
            QQC2.Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                font.weight: Font.DemiBold
                text: path.manager.adapters.length > 0 || path.manager.bluetoothBlocked ? path.t("Bluetooth is off", "Il Bluetooth è spento") : path.t("I cannot find Bluetooth on this computer", "Non trovo il Bluetooth su questo computer")
            }
            PathHint {
                page: path
                text: path.manager.adapters.length > 0 || path.manager.bluetoothBlocked
                    ? (path.turnOnFailed && kcm.computer.kind === "desktop" ? path.t("It did not turn on. If Bluetooth comes from a small USB adapter, unplug it and plug it in again; or else restart the computer.", "Non si è acceso. Se il Bluetooth viene da un piccolo adattatore USB, staccalo e riattaccalo; se no, riavvia il computer.")
                      : path.turnOnFailed ? path.t("It did not turn on. Many laptops have a key for it, often with a plane or an antenna on it: press it and try again.", "Non si è acceso. Molti portatili hanno un tasto apposta, spesso con un aereo o un'antenna: premilo e riprova.")
                                         : path.t("Headphones and speakers can connect only when it is on.", "Cuffie e altoparlanti si collegano solo quando è acceso."))
                    : path.t("If it has one, it may be turned off by a key, or in the settings that open while the computer starts (BIOS): if you do not know them, ask for help. A small USB Bluetooth adapter works as well.", "Se ce l'ha, può essere spento con un tasto o nelle impostazioni che si aprono all'accensione del computer (BIOS): se non le conosci, fatti aiutare. Va bene anche un piccolo adattatore Bluetooth USB.")
            }
            QQC2.Button {
                visible: path.manager.adapters.length > 0 || path.manager.bluetoothBlocked
                enabled: !path.turningOn
                text: path.turningOn ? path.t("Turning it on…", "Lo accendo…") : path.t("Turn Bluetooth on", "Accendi il Bluetooth")
                onClicked: path.turnOn()
            }
        }

        // 1. which ones
        ColumnLayout {
            visible: path.step === 0 && path.on
            Layout.fillWidth: true
            spacing: Kirigami.Units.largeSpacing
            Kirigami.Heading { level: 2; text: path.t("Which ones do you want to use?", "Quali vuoi usare?"); wrapMode: Text.Wrap; Layout.fillWidth: true }
            PathHint { page: path; visible: path.known > 0; text: path.t("Turn them on, then choose them.", "Accendile, poi sceglile.") }
            Repeater {
                model: BluezQt.DevicesModel {}
                delegate: DeviceChoice {
                    required property var model
                    dev: model.Device
                    visible: dev !== null && dev.paired && path.isAudio(dev)
                }
            }
            PathCard {
                page: path
                QQC2.Label { Layout.fillWidth: true; wrapMode: Text.Wrap; font.weight: Font.DemiBold; text: path.known > 0 ? path.t("Are they new?", "Sono nuove?") : path.t("Find them", "Trovale") }
                PathHint {
                    page: path
                    text: path.t("Make them visible: with most, hold the power or Bluetooth button until a light blinks quickly. With earbuds, open the case and hold its button.",
                                 "Rendile visibili: di solito si tiene premuto il tasto di accensione o Bluetooth finché una luce lampeggia veloce. Con gli auricolari, apri la custodia e tieni premuto il suo tasto.")
                }
                RowLayout {
                    spacing: 12
                    QQC2.Button {
                        text: path.searching ? path.t("Stop searching", "Smetti di cercare") : path.t("Search nearby", "Cerca qui vicino")
                        onClicked: path.searching ? path.stopSearch() : path.search()
                    }
                    QQC2.BusyIndicator { visible: path.searching; running: visible; implicitWidth: 24; implicitHeight: 24 }
                    PathHint { page: path; visible: path.searching; text: path.t("Searching: they can take half a minute to appear.", "Cerco: possono metterci mezzo minuto a comparire.") }
                }
                PathHint {
                    page: path
                    visible: path.searchEnd === "failed" || (path.searchEnd === "none" && path.nearby === 0)
                    text: path.searchEnd === "failed" ? path.t("The search did not start: turn Bluetooth off and on again, then try again.", "La ricerca non è partita: spegni e riaccendi il Bluetooth, poi riprova.")
                                                      : path.t("I found no headphones: check that the light blinks quickly, then search again.", "Non ho trovato cuffie: controlla che la luce lampeggi veloce, poi cerca di nuovo.")
                }
            }
            Repeater {
                model: BluezQt.DevicesModel {}
                delegate: DeviceChoice {
                    required property var model
                    dev: model.Device
                    visible: dev !== null && !dev.paired && path.isAudio(dev)
                }
            }
            RowLayout {
                Layout.fillWidth: true
                visible: path.searching || path.nearby === 0
                PathHint { page: path; text: path.t("Only headphones and speakers are shown here. All the rest is on the page Bluetooth.", "Qui si vedono solo cuffie e altoparlanti. Tutto il resto è nella pagina Bluetooth.") }
                Kirigami.LinkButton { text: path.t("Open Bluetooth", "Apri Bluetooth"); onClicked: kcm.open("kcm_ngbluetooth") }
            }
        }

        // 2. connecting them
        ColumnLayout {
            visible: path.step === 1 && path.on
            Layout.fillWidth: true
            spacing: Kirigami.Units.largeSpacing
            Kirigami.Heading {
                level: 2
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: path.stage === "pair" ? path.t("Getting to know %1…", "Faccio conoscenza con %1…").arg(path.deviceName)
                    : path.stage === "connect" ? path.t("Connecting to %1…", "Mi collego a %1…").arg(path.deviceName)
                    : path.connected ? path.t("Connected: %1", "Collegato: %1").arg(path.deviceName) : path.t("Not connected: %1", "Non collegato: %1").arg(path.deviceName)
            }
            QQC2.ProgressBar { Layout.fillWidth: true; visible: path.working; indeterminate: true; Accessible.name: path.t("Connecting", "Collegamento in corso") }
            PathHint {
                page: path
                visible: path.working || path.connected
                text: path.working ? path.t("Keep them near. If a question appears on the screen, answer yes when the numbers are the same.", "Tienile vicine. Se compare una domanda sullo schermo, rispondi sì quando i numeri sono uguali.")
                                   : path.t("From now on they connect by themselves when you turn them on near the computer.", "D'ora in poi si collegano da sole quando le accendi vicino al computer.")
            }
            PathCard {
                page: path
                visible: !path.working && !path.connected && path.stage.length > 0
                QQC2.Label {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    font.weight: Font.DemiBold
                    text: path.stage === "refused" ? path.t("They did not accept", "Non hanno accettato")
                        : path.stage === "wait" ? path.t("They are busy with another request", "Sono occupate con un'altra richiesta")
                        : path.stage === "off" ? path.t("Bluetooth was not ready", "Il Bluetooth non era pronto")
                        : path.stage === "half" ? path.t("The computer knows them, but they did not connect", "Il computer le conosce, ma non si sono collegate") : path.t("They did not answer", "Non hanno risposto")
                }
                Repeater {
                    model: path.stage === "wait" || path.stage === "off" ? [path.t("Wait a few seconds and try again.", "Aspetta qualche secondo e riprova.")]
                         : [path.t("Are they on, charged and near the computer?", "Sono accese, cariche e vicine al computer?"),
                            path.t("Are they connected to a phone or to another computer? Disconnect them there, or turn off its Bluetooth for a moment.", "Sono collegate a un telefono o a un altro computer? Scollegale da lì, o spegni un attimo il suo Bluetooth.")]
                            .concat(path.stage === "half" ? [path.t("If it keeps happening, forget them on the page Bluetooth and start again from here.", "Se succede ancora, dimenticale nella pagina Bluetooth e ricomincia da qui.")]
                                                          : [path.t("Is the light still blinking? They stay visible only for a few minutes: hold the button again.", "La luce lampeggia ancora? Restano visibili solo per qualche minuto: tieni di nuovo premuto il tasto.")])
                    delegate: PathHint { required property string modelData; page: path; text: "•  " + modelData }
                }
            }
        }

        // 3. hearing them
        ColumnLayout {
            visible: path.step === 2 && path.on
            Layout.fillWidth: true
            spacing: Kirigami.Units.largeSpacing
            Kirigami.Heading {
                level: 2
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: path.heard === "yes" ? path.t("Done: you hear them", "Fatto: si sentono")
                    : path.heard === "no" ? path.t("Let us see why you hear nothing", "Vediamo perché non si sente nulla")
                    : path.heardHere ? path.t("The sound goes to %1", "L'audio esce da %1").arg(path.deviceName) : path.t("The sound does not go to %1 yet", "L'audio non esce ancora da %1").arg(path.deviceName)
            }
            PathHint {
                page: path
                visible: !path.heardHere && path.heard !== "no"
                text: path.own ? (path.current ? path.t("Now it goes to: %1.", "Adesso esce da: %1.").arg(path.current.title) : "")
                    : !path.connected ? path.t("They have disconnected.", "Si sono scollegate.")
                    : path.waited ? path.t("They are connected, but they do not appear among the sound outputs.", "Sono collegate, ma non compaiono fra le uscite audio.")
                                  : path.t("Waiting for them to appear among the sound outputs…", "Aspetto che compaiano fra le uscite audio…")
            }
            RowLayout {
                visible: path.heard === "" || path.heard === "asked"
                spacing: 10
                QQC2.Button {
                    visible: path.own !== null && !path.heardHere
                    highlighted: true
                    text: path.t("Send the sound there", "Fai uscire l'audio da lì")
                    onClicked: path.own.use()
                }
                QQC2.Button {
                    visible: path.heardHere
                    icon.name: "media-playback-start"
                    text: path.heard === "asked" ? path.t("Play it again", "Ripeti il suono") : path.t("Play a test sound", "Fai un suono di prova")
                    onClicked: path.test()
                }
                QQC2.Button {
                    visible: path.own === null && (path.waited || !path.connected)
                    text: path.t("See why", "Vediamo perché")
                    onClicked: path.heard = "no"
                }
            }
            PathCard {
                page: path
                visible: path.heard === "asked"
                QQC2.Label { Layout.fillWidth: true; wrapMode: Text.Wrap; font.weight: Font.DemiBold; text: path.testFailed ? path.t("The test sound could not be played", "Il suono di prova non è partito") : path.t("Did you hear it?", "L'hai sentito?") }
                RowLayout {
                    spacing: 10
                    QQC2.Button { visible: !path.testFailed; text: path.t("Yes", "Sì"); onClicked: { path.heard = "yes"; path.done = true; } }
                    QQC2.Button { text: path.testFailed ? path.t("See why", "Vediamo perché") : "No"; onClicked: path.heard = "no" }
                }
            }
            PathCard {
                page: path
                visible: path.heard === "no"
                Check {
                    ok: path.connected
                    good: path.t("They are connected", "Sono collegate")
                    bad: path.t("They are not connected", "Non sono collegate")
                    fix: path.device ? path.t("Connect them", "Collegale") : path.t("Search again", "Cercale di nuovo")
                    onFixed: {
                        if (path.device) {
                            path.heard = "";
                            path.step = 1;
                            path.connectNow();
                        } else {
                            path.searchAgain();
                        }
                    }
                }
                Check {
                    visible: path.connected
                    ok: path.own !== null
                    good: path.t("The computer sees them as a sound output", "Il computer le vede come uscita audio")
                    bad: path.t("They are not among the sound outputs: turn them off and on again. If that is not enough, on the page Devices & volumes open “For those who need more”, look for their name among the sound cards that are off, and choose the entry with A2DP, high fidelity.", "Non sono fra le uscite audio: spegnile e riaccendile. Se non basta, nella pagina Dispositivi e volumi apri «Per chi ha bisogno di altro», cerca il loro nome fra le schede audio spente e scegli la voce con A2DP, alta fedeltà.")
                    fix: path.t("Devices & volumes", "Dispositivi e volumi")
                    onFixed: kcm.open("kcm_ngsound")
                }
                Check {
                    visible: path.own !== null
                    ok: path.heardHere
                    good: path.t("The sound goes there", "L'audio esce da lì")
                    bad: path.current ? path.t("The sound goes to: %1", "L'audio esce da: %1").arg(path.current.title) : path.t("The sound goes elsewhere", "L'audio esce da un'altra parte")
                    fix: path.t("Send it there", "Fallo uscire da lì")
                    onFixed: path.own.use()
                }
                Check {
                    visible: path.own !== null
                    ok: !path.silent
                    good: path.t("The volume is at %1%", "Il volume è al %1%").arg(path.volume)
                    bad: path.own && path.own.object.muted ? path.t("They are muted", "Sono silenziate") : path.t("The volume is very low: %1%", "Il volume è bassissimo: %1%").arg(path.volume)
                    fix: path.own && path.own.object.muted ? path.t("Unmute", "Riattiva") : path.t("Raise to 40%", "Alza al 40%")
                    onFixed: {
                        if (path.own.object.muted) {
                            path.own.object.muted = false;
                        } else {
                            path.own.object.volume = Math.round(65536 * 0.4);
                        }
                    }
                }
                QQC2.Button { visible: path.heardHere; icon.name: "media-playback-start"; text: path.t("Try the sound again", "Riprova il suono"); onClicked: path.test() }
            }
            PathCard {
                page: path
                visible: path.heard === "no"
                QQC2.Label { Layout.fillWidth: true; wrapMode: Text.Wrap; font.weight: Font.DemiBold; text: path.t("What the computer cannot see", "Quello che il computer non può vedere") }
                Repeater {
                    model: [path.t("The volume on the headphones themselves: raise it with their buttons.", "Il volume delle cuffie stesse: alzalo con i loro tasti."),
                            path.t("A phone that is using them: disconnect it for a moment.", "Un telefono che le sta usando: scollegalo un attimo."),
                            path.t("The volume of the single app: it is on the page Sound.", "Il volume della singola app: è nella pagina Suono."),
                            path.t("If nothing helps, forget them on the page Bluetooth and start again from the first step.", "Se non basta, dimenticale nella pagina Bluetooth e ricomincia dal primo passo.")]
                    delegate: PathHint { required property string modelData; page: path; text: "•  " + modelData }
                }
                Flow {
                    Layout.fillWidth: true
                    spacing: 16
                    Kirigami.LinkButton { text: path.t("Open Sound", "Apri Suono"); onClicked: kcm.open("kcm_ngsound") }
                    Kirigami.LinkButton { text: path.t("Open Bluetooth", "Apri Bluetooth"); onClicked: kcm.open("kcm_ngbluetooth") }
                }
            }
            PathHint {
                page: path
                visible: path.heard === "yes" && path.previous !== null && path.moved
                text: path.t("When you turn them off, the sound usually goes back to the other output by itself.", "Quando le spegni, di solito l'audio torna da solo sull'altra uscita.")
            }
        }

        // back and forward
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: Kirigami.Units.largeSpacing
            spacing: 10
            QQC2.Button {
                visible: path.step > 0 && path.heard !== "yes"
                text: path.step === 1 && path.working ? path.t("Cancel", "Annulla") : path.t("Back", "Indietro")
                onClicked: {
                    path.heard = "";
                    if (path.working) {
                        path.giveUp();
                    }
                    path.step = Math.max(0, path.step - 1);
                }
            }
            // (where the sound went before, as long as it is still there)
            QQC2.Button {
                visible: path.step === 2 && path.moved && path.heardHere && path.previous !== null
                text: path.t("Put the sound back as before", "Rimetti l'audio com'era")
                icon.name: "edit-undo"
                onClicked: {
                    path.previous.use();
                    path.moved = false;
                    path.done = false;
                    path.heard = "";
                }
            }
            Item { Layout.fillWidth: true }
            QQC2.Button {
                highlighted: path.step < 2 || path.heard === "yes"
                enabled: path.step === 0 ? path.on && path.device !== null : path.step === 1 ? path.on && !path.working : true
                text: path.step === 2 ? path.t("Close", "Chiudi")
                    : path.connected ? path.t("Next: hear them", "Avanti: sentirle")
                    : path.step === 0 ? path.t("Connect them", "Collegale")
                    : path.device === null ? path.t("Search again", "Cercale di nuovo") : path.t("Try again", "Riprova")
                onClicked: {
                    if (path.step === 2) {
                        kcm.pop();
                    } else if (path.connected) {
                        path.stopSearch();
                        path.listen();
                    } else if (path.device === null) {
                        path.searchAgain();
                    } else {
                        path.step = 1;
                        path.connectNow();
                    }
                }
            }
        }
    }
}
