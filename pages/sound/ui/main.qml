/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Settings NG, Devices & volumes (mock-up of 2026-12-21): where the sound goes, chosen among cards, with one volume;
// what hears you, with a level that moves when you speak; each app's volume. Ports, profiles, channels and the names
// of the devices stay on KDE's own page, "Advanced audio", one click away.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.kcmutils as KCM
import org.kde.plasma.private.volume

KCM.SimpleKCM {
    id: root

    readonly property bool italian: Qt.locale().name.startsWith("it")
    function t(en, it) {
        return italian ? it : en;
    }

    readonly property bool dark: Kirigami.ColorUtils.brightnessForColor(Kirigami.Theme.backgroundColor) === Kirigami.ColorUtils.Dark
    // (the accent for text, edges and marks: a dark scheme's highlight is the ground of a selection, far too dark for them)
    readonly property color accent: dark ? Kirigami.Theme.activeTextColor : Kirigami.Theme.highlightColor
    readonly property color veil: dark ? Qt.rgba(1, 1, 1, 0.12) : Qt.rgba(0.27, 0.24, 0.59, 0.13)
    readonly property color cardColor: dark ? Qt.rgba(1, 1, 1, 0.07) : Qt.rgba(1, 1, 1, 0.34)
    readonly property color cardEdge: dark ? Qt.rgba(1, 1, 1, 0.10) : Qt.rgba(1, 1, 1, 0.55)
    readonly property color controlColor: dark ? Qt.rgba(1, 1, 1, 0.10) : Qt.rgba(1, 1, 1, 0.42)
    readonly property color hint: Kirigami.ColorUtils.linearInterpolation(Kirigami.Theme.textColor, Kirigami.Theme.backgroundColor, dark ? 0.12 : 0.18)
    readonly property int normal: 65536 // (PulseAudio's 100 %)

    topPadding: Kirigami.Units.gridUnit
    leftPadding: Kirigami.Units.gridUnit * 1.5
    rightPadding: Kirigami.Units.gridUnit * 1.5

    component Card: Rectangle {
        id: card
        default property alias content: inner.data
        property string title
        property string subtitle
        Layout.fillWidth: true
        implicitHeight: inner.implicitHeight + 32
        radius: 14
        color: root.cardColor
        border.color: root.cardEdge
        ColumnLayout {
            id: inner
            anchors.fill: parent
            anchors.margins: 16
            spacing: 12
            RowLayout {
                spacing: 10
                QQC2.Label { text: card.title; font.weight: Font.DemiBold }
                QQC2.Label { text: card.subtitle; color: root.hint }
            }
        }
    }

    // a volume: mute button, slider, percentage
    component Volume: RowLayout {
        id: volume
        property var target
        property string icon
        readonly property string mutedIcon: icon.startsWith("microphone") ? "microphone-sensitivity-muted" : "audio-volume-muted"
        spacing: 12
        QQC2.ToolButton {
            icon.name: volume.target && volume.target.muted ? volume.mutedIcon : volume.icon
            checkable: true
            checked: volume.target ? volume.target.muted : false
            onToggled: if (volume.target) volume.target.muted = checked
            QQC2.ToolTip.text: checked ? root.t("Unmute", "Riattiva") : root.t("Mute", "Silenzia")
            QQC2.ToolTip.visible: hovered
            Accessible.name: QQC2.ToolTip.text
        }
        QQC2.Slider {
            Layout.fillWidth: true
            from: 0
            to: root.normal
            value: volume.target ? volume.target.volume : 0
            enabled: volume.target !== null && volume.target !== undefined
            onMoved: volume.target.volume = value
            Accessible.name: root.t("Volume", "Volume")
        }
        QQC2.Label {
            Layout.preferredWidth: Kirigami.Units.gridUnit * 2.5
            horizontalAlignment: Text.AlignRight
            text: volume.target ? Math.round(volume.target.volume / root.normal * 100) + "%" : ""
            font.weight: Font.DemiBold
        }
    }

    // a device to choose: a card, the chosen one marked
    component DeviceCard: QQC2.AbstractButton {
        id: device
        required property var model
        property string fallbackIcon
        Layout.fillWidth: true
        Layout.preferredWidth: 1
        implicitHeight: 64
        leftPadding: 14
        rightPadding: 14
        hoverEnabled: true
        onClicked: device.model.Default = true
        Accessible.name: device.model.Description
        Accessible.role: Accessible.RadioButton
        Accessible.checkable: true
        Accessible.checked: device.model.Default
        background: Rectangle {
            radius: 12
            color: device.model.Default ? Qt.lighter(root.controlColor, root.dark ? 1.3 : 1.08) : root.controlColor
            border.width: device.model.Default ? 2 : 1
            border.color: device.model.Default ? root.accent : root.veil
            Rectangle { // (reached with the keyboard)
                anchors.fill: parent
                anchors.margins: -3
                visible: device.visualFocus
                radius: parent.radius + 3
                color: "transparent"
                border.width: 2
                border.color: Qt.alpha(Kirigami.Theme.textColor, 0.7)
            }
        }
        contentItem: RowLayout {
            spacing: 12
            Rectangle {
                implicitWidth: 38; implicitHeight: 38; radius: 11
                color: device.model.Default ? "#d9772f" : root.veil
                Kirigami.Icon {
                    anchors.centerIn: parent
                    width: 20; height: 20
                    source: device.model.IconName || device.fallbackIcon
                    isMask: true
                    color: device.model.Default ? "white" : root.hint
                }
            }
            ColumnLayout {
                spacing: 0
                Layout.fillWidth: true
                QQC2.Label {
                    Layout.fillWidth: true
                    text: device.model.Description
                    font.weight: device.model.Default ? Font.DemiBold : Font.Normal
                    color: device.model.Default ? root.accent : Kirigami.Theme.textColor
                    elide: Text.ElideRight
                }
                QQC2.Label {
                    Layout.fillWidth: true
                    text: {
                        const p = device.model.PulseObject;
                        const port = p && p.ports && p.activePortIndex >= 0 ? p.ports[p.activePortIndex] : null;
                        return port ? port.description : "";
                    }
                    visible: text.length > 0 && text !== device.model.Description
                    color: root.hint
                    font: Kirigami.Theme.smallFont
                    elide: Text.ElideRight
                }
            }
        }
    }

    ColumnLayout {
        spacing: Kirigami.Units.largeSpacing

        Card {
            title: root.t("Output", "Uscita")
            subtitle: root.t("Where you hear it", "Dove si sente")
            GridLayout {
                Layout.fillWidth: true
                columns: Math.max(1, Math.min(3, Math.floor(width / (Kirigami.Units.gridUnit * 13))))
                columnSpacing: 12
                rowSpacing: 12
                Repeater {
                    model: PulseObjectFilterModel {
                        filterOutInactiveDevices: true
                        sourceModel: SinkModel {}
                    }
                    delegate: DeviceCard { fallbackIcon: "audio-speakers-symbolic" }
                }
            }
            Volume {
                Layout.fillWidth: true
                target: PreferredDevice.sink
                icon: "audio-volume-high"
            }
        }

        Card {
            title: root.t("Input", "Ingresso")
            subtitle: root.t("What hears you", "Cosa ti sente")
            GridLayout {
                id: inputs
                Layout.fillWidth: true
                visible: inputRepeater.count > 1
                columns: Math.max(1, Math.min(3, Math.floor(width / (Kirigami.Units.gridUnit * 13))))
                columnSpacing: 12
                rowSpacing: 12
                Repeater {
                    id: inputRepeater
                    model: PulseObjectFilterModel {
                        filterOutInactiveDevices: true
                        sourceModel: SourceModel {}
                    }
                    delegate: DeviceCard { fallbackIcon: "audio-input-microphone-symbolic" }
                }
            }
            QQC2.Label {
                visible: !inputs.visible
                text: PreferredDevice.source ? PreferredDevice.source.description : root.t("No microphone", "Nessun microfono")
                font.weight: Font.Medium
            }
            Volume {
                Layout.fillWidth: true
                target: PreferredDevice.source
                icon: "microphone-sensitivity-high"
            }
            // the level of what the microphone hears, live
            VolumeMonitor {
                id: meter
                target: PreferredDevice.source
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 3
                Accessible.name: root.t("Microphone level", "Livello del microfono")
                Repeater {
                    model: 24
                    delegate: Rectangle {
                        required property int index
                        Layout.fillWidth: true
                        implicitHeight: 5
                        radius: 2.5
                        color: meter.available && index < Math.round(meter.volume * 24) ? root.accent : root.veil
                    }
                }
            }
            QQC2.Label {
                text: root.t("Speak: the bars move if the microphone hears you.", "Parla: le barre si muovono se il microfono ti sente.")
                color: root.hint
                font: Kirigami.Theme.smallFont
            }
        }

        Card {
            title: root.t("App volumes", "Volume delle app")
            subtitle: root.t("Every app that plays shows up here", "Ogni app che suona compare qui")
            Repeater {
                model: PulseObjectFilterModel {
                    filters: [ { role: "Name", value: "sink-input-by-media-role:event" } ]
                    sourceModel: StreamRestoreModel {}
                }
                delegate: RowLayout {
                    required property var model
                    Layout.fillWidth: true
                    spacing: 12
                    Kirigami.Icon { implicitWidth: 28; implicitHeight: 28; source: "preferences-desktop-notification-bell" }
                    QQC2.Label { text: root.t("Notifications", "Notifiche"); Layout.preferredWidth: Kirigami.Units.gridUnit * 9; elide: Text.ElideRight }
                    Volume { Layout.fillWidth: true; target: model.PulseObject; icon: "audio-volume-high" }
                }
            }
            Repeater {
                model: PulseObjectFilterModel {
                    filters: [
                        { role: "VirtualStream", value: false },
                        { role: "Client", value: (client) => client.name !== "libcanberra" },
                    ]
                    sourceModel: SinkInputModel {}
                }
                delegate: RowLayout {
                    required property var model
                    Layout.fillWidth: true
                    spacing: 12
                    Kirigami.Icon { implicitWidth: 28; implicitHeight: 28; source: model.IconName || "audio-speakers-symbolic" }
                    QQC2.Label {
                        Layout.preferredWidth: Kirigami.Units.gridUnit * 9
                        text: model.Client ? model.Client.name : model.Name
                        elide: Text.ElideRight
                    }
                    Volume { Layout.fillWidth: true; target: model.PulseObject; icon: "audio-volume-high" }
                }
            }
            Kirigami.Separator { Layout.fillWidth: true }
            RowLayout {
                Layout.fillWidth: true
                QQC2.Label {
                    Layout.fillWidth: true
                    text: root.t("Ports, profiles, channels and device names are on the advanced page.", "Porte, profili, canali e nomi dei dispositivi sono nella pagina avanzata.")
                    color: root.hint
                    font: Kirigami.Theme.smallFont
                    wrapMode: Text.Wrap
                }
                Kirigami.LinkButton {
                    text: root.t("Advanced audio", "Audio avanzato")
                    onClicked: kcm.openPage("kcm_pulseaudio")
                }
            }
        }
    }
}
