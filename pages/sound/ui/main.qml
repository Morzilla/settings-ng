/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Settings NG, Devices & volumes: where the sound goes, chosen among cards, with one volume; what hears you, with a level
// that moves when you speak; each app's volume; the sounds of the system. Ports, profiles, channels and tests are folded under
// each device, the rest of KDE's options under "For those who need more". Only the names of the devices are changed on KDE's own
// page, "Advanced audio", one click away: that starts the sound of the computer again.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.kitemmodels as KItemModels
import org.kde.plasma.private.volume

NgPage {
    id: root

    // (what the home's sliders are painted with)
    readonly property HomeLook paint: HomeLook { around: root }
    readonly property int normal: 65536 // (PulseAudio's 100 %)
    // how far a volume goes, in per cent
    readonly property int most: settings.raiseMaximumVolume ? 150 : 100

    GlobalConfig { id: settings }
    readonly property CardModel cards: CardModel {}
    // the sound card a device belongs to
    function cardOf(number) {
        for (let row = 0; number !== undefined && row < cards.count; ++row) {
            const card = cards.data(cards.index(row, 0), cards.KItemModels.KRoleNames.role("PulseObject"));
            if (card?.index === number) {
                return card;
            }
        }
        return null;
    }
    SinkModel { id: sinks }
    SourceModel { id: sources }
    PulseObjectFilterModel { id: everySink; sourceModel: sinks }
    PulseObjectFilterModel { id: everySource; sourceModel: sources }
    // (where an app can be moved to: what is there now)
    PulseObjectFilterModel { id: sinksHere; filterOutInactiveDevices: true; sourceModel: sinks }
    PulseObjectFilterModel { id: sourcesHere; filterOutInactiveDevices: true; sourceModel: sources }

    // the devices that are known but not plugged in: seldom of use, one press away
    component Absent: Fold {
        property int many
        Layout.topMargin: -6
        Layout.bottomMargin: -6
        page: root
        visible: many > 0
        text: root.t("Also those that are not plugged in", "Anche quelli non collegati")
        hint: root.t("%1 more", "%1 in più").arg(many)
        onToggledOpen: now => open = now
    }

    component Devices: GridLayout {
        id: devices
        property alias model: all.model
        property alias delegate: all.delegate
        readonly property alias count: all.count
        visible: count > 0
        // (their names are long)
        columns: Math.max(1, Math.min(count, Math.min(3, Math.floor(width / (Kirigami.Units.gridUnit * 13)))))
        columnSpacing: 8
        rowSpacing: 8
        uniformCellWidths: true
        Accessible.role: Accessible.Grouping
        Repeater { id: all }
    }

    ColumnLayout {
        spacing: Kirigami.Units.largeSpacing

        Card {
            title: root.t("Output", "Uscita")
            subtitle: root.t("Where you hear it", "Dove si sente")
            spacing: 14
            Devices {
                id: outputs
                Accessible.name: root.t("Where you hear it", "Dove si sente")
                model: PulseObjectFilterModel {
                    filterOutInactiveDevices: !absentSinks.open
                    sourceModel: sinks
                }
                delegate: DeviceChoice { page: root; fallbackIcon: "audio-speakers-symbolic"; alone: outputs.count === 1 }
            }
            Empty {
                visible: outputs.count === 0
                icon: "audio-volume-muted-symbolic"
                text: root.t("There is nothing to hear it with", "Non c'è niente da cui sentire")
                hint: root.t("Plug in speakers or headphones: they show up here by themselves.", "Collega delle casse o delle cuffie: compaiono qui da sole.")
            }
            Absent { id: absentSinks; many: everySink.count - sinksHere.count }
            DeviceVolume {
                visible: outputs.count > 0
                page: root
                name: root.t("Volume", "Volume")
                target: PreferredDevice.sink
            }
            SwitchRow {
                ring: true
                visible: outputs.count > 0
                text: root.t("Let volumes go above 100%", "Lascia salire i volumi oltre il 100%")
                hint: root.t("For what is recorded too low: also the microphone and the apps, up to 150%.", "Per quello che è registrato troppo piano: anche il microfono e le app, fino al 150%.")
                on: settings.raiseMaximumVolume
                switchEnabled: !settings.isRaiseMaximumVolumeImmutable
                onToggled: on => { settings.raiseMaximumVolume = on; settings.save(); }
            }
            DeviceMore { visible: outputs.count > 0; page: root; target: PreferredDevice.sink }
        }

        Card {
            title: root.t("Input", "Ingresso")
            subtitle: root.t("What hears you", "Cosa ti sente")
            spacing: 14
            Devices {
                id: inputs
                Accessible.name: root.t("What hears you", "Cosa ti sente")
                model: PulseObjectFilterModel {
                    filterOutInactiveDevices: !absentSources.open
                    sourceModel: sources
                }
                delegate: DeviceChoice { page: root; fallbackIcon: "audio-input-microphone-symbolic"; tint: "#2f9e6a"; alone: inputs.count === 1 }
            }
            Empty {
                visible: inputs.count === 0
                icon: "microphone-sensitivity-muted-symbolic"
                text: root.t("No microphone", "Nessun microfono")
                hint: root.t("Plug one in, or a headset: it shows up here by itself.", "Collegane uno, o delle cuffie che ce l'hanno: compare qui da solo.")
            }
            Absent { id: absentSources; many: everySource.count - sourcesHere.count }
            DeviceVolume {
                visible: inputs.count > 0
                page: root
                name: root.t("How much the microphone hears", "Quanto sente il microfono")
                listens: true
                target: PreferredDevice.source
            }
            // the level of what the microphone hears, live
            VolumeMonitor {
                id: meter
                target: PreferredDevice.source
            }
            ColumnLayout {
                visible: inputs.count > 0
                spacing: 8
                RowLayout {
                    spacing: 3
                    Accessible.role: Accessible.Indicator
                    Accessible.name: root.t("Microphone level", "Livello del microfono")
                    Repeater {
                        model: 24
                        delegate: Rectangle {
                            required property int index
                            readonly property bool lit: meter.available && !(PreferredDevice.source?.muted ?? false) && index < Math.round(meter.volume * 24)
                            Layout.fillWidth: true
                            implicitHeight: 6
                            radius: 3
                            // (as the slider above: from the blue to the violet)
                            color: lit ? Kirigami.ColorUtils.linearInterpolation(root.paint.solidFrom, root.paint.solidTo, index / 23) : root.paint.track
                        }
                    }
                }
                Hint {
                    text: PreferredDevice.source?.muted ? root.t("This microphone is off: whoever listens through it does not hear you.", "Questo microfono è spento: chi ascolta da qui non ti sente.")
                                                       : root.t("Speak: the bars move if the microphone hears you.", "Parla: le barre si muovono se il microfono ti sente.")
                }
            }
            DeviceMore { visible: inputs.count > 0; page: root; target: PreferredDevice.source; listens: true }
        }

        Card {
            title: root.t("App volumes", "Volume delle app")
            subtitle: root.t("Every app that plays shows up here", "Ogni app che suona compare qui")
            Repeater {
                id: apps
                model: PulseObjectFilterModel {
                    filters: [
                        { role: "VirtualStream", value: false },
                        { role: "Client", value: (client) => client.name !== "libcanberra" },
                    ]
                    sourceModel: SinkInputModel {}
                }
                delegate: AppVolume {
                    required property var model
                    page: root
                    icon: model.IconName || "audio-speakers-symbolic"
                    name: model.Client ? model.Client.name : model.Name
                    what: model.Client ? model.Name : ""
                    target: model.PulseObject
                    devices: sinksHere
                    device: model.DeviceIndex
                    onMoved: device => model.DeviceIndex = device
                }
            }
            Hint { visible: apps.count === 0; text: root.t("No app is playing now.", "Adesso non suona nessuna app.") }
        }

        Card {
            visible: listeners.count > 0
            title: root.t("Apps that listen", "App che ascoltano")
            subtitle: root.t("Who uses the microphone now", "Chi usa il microfono adesso")
            Repeater {
                id: listeners
                model: PulseObjectFilterModel {
                    filters: [
                        { role: "VirtualStream", value: false },
                        // (the bars above, and their like in the panel, listen too)
                        { role: "Name", value: name => name !== "PlasmaPA-VolumeMeter" && !String(name).startsWith("MicTest-") },
                    ]
                    sourceModel: SourceOutputModel {}
                }
                delegate: AppVolume {
                    required property var model
                    page: root
                    listens: true
                    icon: model.IconName || "audio-input-microphone-symbolic"
                    name: model.Client ? model.Client.name : model.Name
                    what: model.Client ? model.Name : ""
                    target: model.PulseObject
                    devices: sourcesHere
                    device: model.DeviceIndex
                    onMoved: device => model.DeviceIndex = device
                }
            }
        }

        SystemSounds { page: root }
        MoreCard { page: root; config: settings }

        Card {
            GoRow {
                page: root
                hint: root.t("The names of the devices, and all of KDE's page", "I nomi dei dispositivi, e tutta la pagina di KDE")
                text: root.t("Advanced audio", "Audio avanzato")
                onClicked: kcm.openPage("kcm_pulseaudio")
            }
            GoRow {
                page: root
                symbol: "preferences-desktop-notification-bell"
                hint: root.t("Install other sounds for notifications and errors", "Installa altri suoni per notifiche ed errori")
                text: root.t("System sound themes", "Temi dei suoni di sistema")
                onClicked: kcm.openPage("kcm_soundtheme")
            }
        }
    }
}
