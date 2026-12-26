/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// What a device seldom needs, folded: its plug, how the card is used, each side by itself, and a test

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.private.volume

ColumnLayout {
    id: more
    required property var page
    property var target
    property bool listens
    property bool open
    property string trouble

    readonly property var ports: target?.ports ?? []
    readonly property var card: page.cardOf(target?.cardIndex)
    // (those that cannot be chosen now are not offered, but for the one in use)
    readonly property var profiles: (card?.profiles ?? []).map((profile, index) => ({ value: index, text: profile.description, there: profile.availability === Profile.Available }))
        .filter(one => one.there || one.value === card.activeProfileIndex)
    readonly property var sides: target?.rawChannels ?? []
    readonly property var levels: target?.channelVolumes ?? []
    readonly property bool uneven: levels.some(level => level !== levels[0])

    // where each one is around who listens (as KDE's page places them)
    readonly property var places: ({
        "front-left": [page.t("Front left", "Davanti a sinistra"), 0, 0],
        "front-center": [page.t("Front centre", "Davanti al centro"), 0, 1],
        "front-right": [page.t("Front right", "Davanti a destra"), 0, 2],
        "mono": [page.t("The only one", "L'unico"), 0, 1],
        "side-left": [page.t("Side left", "Di lato a sinistra"), 1, 0],
        "side-right": [page.t("Side right", "Di lato a destra"), 1, 2],
        "rear-left": [page.t("Rear left", "Dietro a sinistra"), 2, 0],
        "lfe": [page.t("Low notes", "Toni bassi"), 2, 1],
        "rear-right": [page.t("Rear right", "Dietro a destra"), 2, 2],
    })
    function nameOf(side) {
        // (most have only two)
        return sides.length === 2 && side === "front-left" ? page.t("Left", "Sinistra") : sides.length === 2 && side === "front-right" ? page.t("Right", "Destra")
            : places[side]?.[0] ?? side;
    }

    onTargetChanged: trouble = ""
    spacing: 14

    SpeakerTest {
        id: speakers
        sink: more.listens ? null : more.target ?? null
        onShowErrorMessage: message => more.trouble = message
    }
    MicrophoneTest {
        id: voice
        source: more.listens ? more.target ?? null : null
        onShowErrorMessage: message => more.trouble = message
    }

    Fold {
        Layout.bottomMargin: more.open ? 0 : -8
        page: more.page
        text: more.listens ? more.page.t("More about this microphone", "Altro su questo microfono") : more.page.t("More about this output", "Altro su questa uscita")
        hint: {
            const all = [more.ports.length > 1 ? more.page.t("plug", "presa") : "", more.profiles.length > 1 ? more.page.t("how it is used", "come si usa") : "",
                more.sides.length === 2 ? more.page.t("left and right", "sinistra e destra") : more.sides.length > 2 ? more.page.t("each speaker by itself", "ogni cassa per conto suo") : "",
                more.page.t("a test", "una prova")].filter(one => one).join(", ");
            return all.charAt(0).toUpperCase() + all.slice(1);
        }
        open: more.open
        onToggledOpen: open => more.open = open
    }

    Pick {
        visible: more.open && more.ports.length > 1
        page: more.page
        stacked: more.page.width < Kirigami.Units.gridUnit * 36
        name: more.page.t("Plug", "Presa")
        options: more.ports.map((port, index) => ({ value: index, text: port.availability !== Port.Unavailable ? port.description : more.page.t("%1 (not plugged in)", "%1 (non collegata)").arg(port.description) }))
        value: more.target?.activePortIndex ?? -1
        onPicked: value => more.target.activePortIndex = value
    }
    Pick {
        visible: more.open && more.profiles.length > 1
        page: more.page
        stacked: more.page.width < Kirigami.Units.gridUnit * 36
        name: more.page.t("How it is used (profile)", "Come si usa (profilo)")
        options: more.profiles
        value: more.card?.activeProfileIndex ?? -1
        note: more.page.t("Stereo, surround, with the microphone or without: what the device can do.", "Stereo, surround, con il microfono o senza: quello che il dispositivo sa fare.")
        onPicked: value => more.card.activeProfileIndex = value
    }

    ColumnLayout {
        visible: more.open && more.sides.length > 1
        spacing: 6
        RowLayout {
            spacing: 12
            QQC2.Label { Layout.fillWidth: true; text: more.sides.length === 2 ? more.page.t("Left and right", "Sinistra e destra") : more.page.t("Each speaker by itself", "Ogni cassa per conto suo"); wrapMode: Text.Wrap }
            QQC2.Button {
                visible: more.uneven
                text: more.page.t("All the same", "Tutti uguali")
                Keys.onReturnPressed: click()
                Keys.onEnterPressed: click()
                onClicked: more.target.channelVolumes = more.levels.map(() => more.target.volume)
            }
        }
        Repeater {
            model: more.sides.length
            delegate: RowLayout {
                id: side
                required property int index
                readonly property string name: more.nameOf(more.sides[index] ?? "")
                readonly property int percent: Math.round((more.levels[index] ?? 0) / more.page.normal * 100)
                spacing: 12
                QQC2.Label { Layout.preferredWidth: Kirigami.Units.gridUnit * 8; text: side.name; elide: Text.ElideRight }
                QQC2.Slider {
                    id: level
                    Layout.fillWidth: true
                    from: 0
                    to: more.page.most
                    wheelEnabled: false
                    enabled: more.target?.volumeWritable ?? false
                    onMoved: more.target.setChannelVolume(side.index, Math.round(value / 100 * more.page.normal))
                    Accessible.name: side.name
                    Accessible.description: side.percent + "%"
                    Binding { target: level; property: "value"; value: Math.min(level.to, side.percent); when: !level.pressed; restoreMode: Binding.RestoreNone }
                }
                QQC2.Label { Layout.preferredWidth: Kirigami.Units.gridUnit * 2.4; horizontalAlignment: Text.AlignRight; text: side.percent + "%"; font.weight: Font.DemiBold }
            }
        }
    }

    ColumnLayout {
        visible: more.open && !more.listens && more.sides.length > 0
        spacing: 8
        ColumnLayout {
            spacing: 1
            QQC2.Label { Layout.fillWidth: true; text: more.page.t("Try the speakers", "Prova le casse"); wrapMode: Text.Wrap }
            Hint { text: more.page.t("Press one: the sound comes from that side.", "Premine una: il suono viene da quella parte.") }
        }
        GridLayout {
            columnSpacing: 8
            rowSpacing: 8
            // (left is on the left in every language)
            LayoutMirroring.enabled: false
            Repeater {
                model: more.sides.length
                delegate: QQC2.Button {
                    required property int index
                    readonly property string side: more.sides[index] ?? ""
                    readonly property var place: more.places[side] ?? [side, 3 + Math.floor(index / 3), index % 3]
                    Layout.row: place[1]
                    Layout.column: place[2]
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    icon.name: "audio-speakers-symbolic"
                    text: more.nameOf(side)
                    highlighted: speakers.playingChannels.includes(side)
                    Accessible.name: more.page.t("Try: %1", "Prova: %1").arg(text)
                    Keys.onReturnPressed: click()
                    Keys.onEnterPressed: click()
                    onClicked: { more.trouble = ""; speakers.testChannel(side); }
                }
            }
        }
    }

    ColumnLayout {
        visible: more.open && more.listens
        spacing: 8
        ColumnLayout {
            spacing: 1
            QQC2.Label { Layout.fillWidth: true; text: more.page.t("Hear yourself", "Riascoltati"); wrapMode: Text.Wrap }
            Hint { text: more.page.t("Record a few words, then play them: it is what the others hear.", "Registra due parole e falle sentire: è quello che sentono gli altri.") }
        }
        RowLayout {
            spacing: 8
            QQC2.Button {
                icon.name: voice.recording ? "media-playback-stop-symbolic" : "media-record-symbolic"
                text: voice.recording ? more.page.t("Stop", "Ferma") : more.page.t("Record", "Registra")
                enabled: !voice.playing
                Keys.onReturnPressed: click()
                Keys.onEnterPressed: click()
                onClicked: { more.trouble = ""; voice.recording ? voice.stopRecording() : voice.startRecording(); }
            }
            QQC2.Button {
                icon.name: voice.playing ? "media-playback-stop-symbolic" : "media-playback-start-symbolic"
                text: voice.playing ? more.page.t("Stop", "Ferma") : more.page.t("Play it", "Fai sentire")
                enabled: voice.hasRecording && !voice.recording
                Keys.onReturnPressed: click()
                Keys.onEnterPressed: click()
                onClicked: { more.trouble = ""; voice.playing ? voice.stopPlaying() : voice.playRecording(); }
            }
        }
    }
    Notice {
        visible: more.open && more.trouble.length > 0
        tint: more.page.look.bad
        text: more.page.t("The test did not work: %1", "La prova non è riuscita: %1").arg(more.trouble)
    }
}
