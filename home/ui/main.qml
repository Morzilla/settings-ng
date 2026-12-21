/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Settings NG's home (mock-up of 2026-12-21): a greeting and a search over every page; the state of Wi-Fi, Bluetooth,
// battery and sound, each a tile that also opens its page; the pages used most; a few things worth a look.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.kcmutils as KCM
import org.kde.plasma.networkmanagement as PlasmaNM
import org.kde.bluezqt as BluezQt
import org.kde.plasma.plasma5support as P5Support
import org.kde.plasma.private.volume as Vol

KCM.SimpleKCM {
    id: root

    // (the page's own texts: Italian or English)
    readonly property bool italian: Qt.locale().name.startsWith("it")
    function t(en, it) {
        return italian ? it : en;
    }

    readonly property bool dark: Kirigami.ColorUtils.brightnessForColor(Kirigami.Theme.backgroundColor) === Kirigami.ColorUtils.Dark
    // a card of the glass and the frost of a control on it: one step less see-through each (2026-12-21)
    readonly property color cardColor: dark ? Qt.rgba(1, 1, 1, 0.07) : Qt.rgba(1, 1, 1, 0.45)
    readonly property color cardEdge: dark ? Qt.rgba(1, 1, 1, 0.10) : Qt.rgba(1, 1, 1, 0.85)
    readonly property color controlColor: dark ? Qt.rgba(1, 1, 1, 0.10) : Qt.rgba(1, 1, 1, 0.62)
    readonly property color hint: Kirigami.ColorUtils.linearInterpolation(Kirigami.Theme.textColor, Kirigami.Theme.backgroundColor, 0.35)

    readonly property var pageById: {
        const map = {};
        for (const page of kcm.pages) {
            map[page.id] = page;
        }
        return map;
    }
    function page(id) {
        return pageById[id];
    }

    topPadding: Kirigami.Units.gridUnit * 1.5
    leftPadding: Kirigami.Units.gridUnit * 2
    rightPadding: Kirigami.Units.gridUnit * 2
    bottomPadding: Kirigami.Units.gridUnit

    Component.onCompleted: kcm.refresh()

    component Card: Rectangle {
        radius: 14
        color: root.cardColor
        border.color: root.cardEdge
        border.width: 1
    }

    component Tile: QQC2.AbstractButton {
        id: tile
        property string iconName
        property color tint
        property string title
        property string value
        property string detail
        property alias extra: extraHolder.data
        Layout.fillWidth: true
        Layout.preferredWidth: 1
        padding: 14
        hoverEnabled: true
        background: Card {
            color: tile.hovered ? Qt.lighter(root.cardColor, 1.05) : root.cardColor
            opacity: tile.hovered ? 1 : 0.96
        }
        contentItem: ColumnLayout {
            id: tileLayout
            spacing: 6
            RowLayout {
                spacing: 10
                Rectangle {
                    implicitWidth: 30; implicitHeight: 30; radius: 9
                    color: tile.tint
                    Kirigami.Icon { anchors.centerIn: parent; width: 18; height: 18; source: tile.iconName; isMask: true; color: "white" }
                }
                QQC2.Label { text: tile.title; font.weight: Font.DemiBold; Layout.fillWidth: true; elide: Text.ElideRight }
                Item { id: extraHolder; implicitWidth: childrenRect.width; implicitHeight: childrenRect.height }
            }
            QQC2.Label { text: tile.value; elide: Text.ElideRight; Layout.fillWidth: true }
            QQC2.Label { text: tile.detail; color: root.hint; font: Kirigami.Theme.smallFont; elide: Text.ElideRight; Layout.fillWidth: true }
        }
    }

    // the state behind the tiles
    PlasmaNM.WirelessStatus { id: wireless }
    PlasmaNM.EnabledConnections { id: enabledConnections }
    PlasmaNM.Handler { id: nmHandler }
    P5Support.DataSource {
        id: power
        engine: "powermanagement"
        connectedSources: ["Battery", "AC Adapter"]
    }
    readonly property var battery: power.data["Battery"] ?? {}
    readonly property bool hasBattery: battery["Has Battery"] ?? false
    readonly property bool plugged: power.data["AC Adapter"]?.["Plugged in"] ?? false
    readonly property var sink: Vol.PreferredDevice.sink
    readonly property int connectedBluetooth: {
        let count = 0;
        for (const device of BluezQt.Manager.devices) {
            count += device.connected ? 1 : 0;
        }
        return count;
    }

    ColumnLayout {
        spacing: Kirigami.Units.gridUnit

        // the greeting and the search
        ColumnLayout {
            Layout.alignment: Qt.AlignHCenter
            Layout.fillWidth: true
            spacing: Kirigami.Units.largeSpacing
            Kirigami.Heading {
                Layout.alignment: Qt.AlignHCenter
                level: 1
                font.weight: Font.DemiBold
                text: {
                    const hour = new Date().getHours();
                    const greeting = hour < 12 ? root.t("Good morning", "Buongiorno") : hour < 18 ? root.t("Good afternoon", "Buon pomeriggio") : root.t("Good evening", "Buonasera");
                    return greeting + ", " + kcm.userName;
                }
            }
            Kirigami.SearchField {
                id: search
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: Math.min(Kirigami.Units.gridUnit * 34, root.width - Kirigami.Units.gridUnit * 4)
                placeholderText: root.t("Search a setting: “dark theme”, “printer”, “shortcuts”…", "Cerca un'impostazione: «tema scuro», «stampante», «scorciatoie»…")
                onAccepted: if (results.count > 0) kcm.open(results.itemAtIndex(0).pageId)
            }
        }

        // the results of a search, in place of the rest
        Card {
            visible: search.text.length > 0
            Layout.fillWidth: true
            implicitHeight: results.contentHeight + 16
            ListView {
                id: results
                anchors.fill: parent
                anchors.margins: 8
                interactive: false
                model: {
                    const words = search.text.toLowerCase().split(/\s+/).filter(w => w.length > 0);
                    if (words.length === 0) {
                        return [];
                    }
                    return kcm.pages.filter(p => {
                        const text = (p.name + " " + p.description + " " + p.keywords + " " + p.category).toLowerCase();
                        return words.every(w => text.includes(w));
                    }).slice(0, 12);
                }
                delegate: QQC2.ItemDelegate {
                    required property var modelData
                    readonly property string pageId: modelData.id
                    width: ListView.view.width
                    onClicked: kcm.open(modelData.id)
                    contentItem: RowLayout {
                        spacing: 12
                        Rectangle {
                            implicitWidth: 28; implicitHeight: 28; radius: 8; color: modelData.tint
                            Kirigami.Icon { anchors.centerIn: parent; width: 16; height: 16; source: modelData.icon; isMask: true; color: "white" }
                        }
                        ColumnLayout {
                            spacing: 0
                            Layout.fillWidth: true
                            QQC2.Label { text: modelData.name; font.weight: Font.Medium }
                            QQC2.Label { text: modelData.description; color: root.hint; font: Kirigami.Theme.smallFont; elide: Text.ElideRight; Layout.fillWidth: true }
                        }
                        QQC2.Label { text: modelData.category; color: root.hint; font: Kirigami.Theme.smallFont }
                    }
                }
                Kirigami.PlaceholderMessage {
                    anchors.centerIn: parent
                    visible: results.count === 0
                    text: root.t("Nothing found", "Non ho trovato nulla")
                }
            }
        }

        // the state of the computer (four in a row on a wide window, two on a narrow one)
        GridLayout {
            visible: search.text.length === 0
            Layout.fillWidth: true
            columns: root.width > Kirigami.Units.gridUnit * 56 ? 4 : 2
            columnSpacing: Kirigami.Units.largeSpacing
            rowSpacing: Kirigami.Units.largeSpacing
            Tile {
                iconName: "network-wireless-symbolic"
                tint: "#3f8fd9"
                title: "Wi‑Fi"
                value: !enabledConnections.wirelessEnabled ? root.t("Off", "Spento") : (wireless.wifiSSID || root.t("Not connected", "Non connesso"))
                detail: enabledConnections.wirelessEnabled && wireless.wifiSSID ? root.t("Connected", "Connesso") : root.t("Open the networks", "Apri le reti")
                onClicked: kcm.open("kcm_networkmanagement")
                extra: QQC2.Switch {
                    checked: enabledConnections.wirelessEnabled
                    onToggled: nmHandler.enableWireless(checked)
                    Accessible.name: "Wi‑Fi"
                }
            }
            Tile {
                iconName: "network-bluetooth-symbolic"
                tint: "#4a55c9"
                title: "Bluetooth"
                value: !BluezQt.Manager.bluetoothOperational ? root.t("Off", "Spento")
                       : root.connectedBluetooth === 0 ? root.t("No device connected", "Nessun dispositivo connesso")
                       : root.t("%1 connected", "%1 connessi").arg(root.connectedBluetooth)
                detail: BluezQt.Manager.bluetoothOperational ? root.t("Ready to pair one", "Pronto ad associarne uno") : root.t("Turn it on to use headphones and mice", "Accendilo per cuffie e mouse")
                onClicked: kcm.open("kcm_bluetooth")
                extra: QQC2.Switch {
                    checked: BluezQt.Manager.bluetoothOperational
                    enabled: BluezQt.Manager.adapters.length > 0
                    onToggled: BluezQt.Manager.bluetoothBlocked = !checked
                    Accessible.name: "Bluetooth"
                }
            }
            Tile {
                visible: root.hasBattery
                iconName: "battery-symbolic"
                tint: "#2f9e6a"
                title: root.t("Battery", "Batteria")
                value: (root.battery["Percent"] ?? 0) + "%" + (root.plugged ? root.t(", plugged in", ", collegato") : "")
                detail: root.battery["State"] === "FullyCharged" ? root.t("Fully charged", "Carica completa")
                        : root.battery["State"] === "Charging" ? root.t("Charging", "In carica") : root.t("On battery", "A batteria")
                onClicked: kcm.open("kcm_powerdevilprofilesconfig")
            }
            Tile {
                iconName: "audio-volume-high-symbolic"
                tint: "#d9772f"
                title: root.t("Sound", "Suono")
                value: root.sink ? Math.round(root.sink.volume / 65536 * 100) + "%" + (root.sink.muted ? root.t(", muted", ", muto") : "") : root.t("No output", "Nessuna uscita")
                detail: root.sink ? root.sink.description : ""
                onClicked: kcm.open("kcm_ngsound")
            }
        }

        // the pages used most, and a few things worth a look (side by side on a wide window, one over the other on a
        // narrow one)
        GridLayout {
            visible: search.text.length === 0
            Layout.fillWidth: true
            columns: root.width > Kirigami.Units.gridUnit * 62 ? 2 : 1
            columnSpacing: Kirigami.Units.largeSpacing
            rowSpacing: Kirigami.Units.largeSpacing

            Card {
                Layout.fillWidth: true
                Layout.preferredWidth: 1.35
                Layout.alignment: Qt.AlignTop
                implicitHeight: oftenLayout.implicitHeight + 32
                ColumnLayout {
                    id: oftenLayout
                    anchors.fill: parent
                    anchors.margins: 16
                    spacing: 12
                    QQC2.Label { text: root.t("Used often", "Usate spesso"); font.weight: Font.DemiBold }
                    GridLayout {
                        Layout.fillWidth: true
                        columns: Math.max(1, Math.min(3, Math.floor(oftenLayout.width / (Kirigami.Units.gridUnit * 11))))
                        columnSpacing: 10
                        rowSpacing: 10
                        Repeater {
                            model: {
                                const ids = kcm.frequent.length >= 3 ? kcm.frequent
                                          : ["kcm_keyboard", "kcm_ngscreens", "kcm_ngsound", "kcm_mouse", "kcm_networkmanagement", "kcm_printer_manager"];
                                return ids.map(id => root.page(id)).filter(p => p !== undefined).slice(0, 6);
                            }
                            delegate: QQC2.AbstractButton {
                                id: often
                                required property var modelData
                                Layout.fillWidth: true
                                Layout.preferredWidth: 1
                                implicitHeight: 52
                                leftPadding: 12
                                rightPadding: 12
                                hoverEnabled: true
                                onClicked: kcm.open(modelData.id)
                                background: Rectangle {
                                    radius: 12
                                    color: often.hovered ? Qt.lighter(root.controlColor, 1.1) : root.controlColor
                                    border.color: Qt.rgba(0.27, 0.24, 0.59, 0.10)
                                }
                                contentItem: RowLayout {
                                    spacing: 10
                                    Rectangle {
                                        implicitWidth: 30; implicitHeight: 30; radius: 9; color: often.modelData.tint
                                        Kirigami.Icon { anchors.centerIn: parent; width: 17; height: 17; source: often.modelData.icon; isMask: true; color: "white" }
                                    }
                                    ColumnLayout {
                                        spacing: 0
                                        Layout.fillWidth: true
                                        QQC2.Label { text: often.modelData.name; font.weight: Font.Medium; elide: Text.ElideRight; Layout.fillWidth: true }
                                        QQC2.Label { text: often.modelData.category; color: root.hint; font: Kirigami.Theme.smallFont; elide: Text.ElideRight; Layout.fillWidth: true }
                                    }
                                }
                            }
                        }
                    }

                    // the theme, light, dark or switching by itself with the time of day (mock-up of 2026-12-21)
                    QQC2.Label { text: root.t("Appearance", "Aspetto"); font.weight: Font.DemiBold; Layout.topMargin: 6 }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12
                        Repeater {
                            model: [
                                { look: "light", name: root.t("Light", "Chiaro") },
                                { look: "dark", name: root.t("Dark", "Scuro") },
                                { look: "auto", name: root.t("Automatic", "Automatico") }
                            ]
                            delegate: QQC2.AbstractButton {
                                id: lookChoice
                                required property var modelData
                                readonly property bool chosen: kcm.look === modelData.look
                                Layout.fillWidth: true
                                Layout.preferredWidth: 1
                                padding: 8
                                hoverEnabled: true
                                onClicked: kcm.setLook(modelData.look)
                                Accessible.name: modelData.name
                                background: Rectangle {
                                    radius: 12
                                    color: root.controlColor
                                    border.width: lookChoice.chosen ? 2 : 1
                                    border.color: lookChoice.chosen ? Kirigami.Theme.highlightColor : Qt.rgba(0.27, 0.24, 0.59, 0.12)
                                }
                                contentItem: ColumnLayout {
                                    spacing: 6
                                    Item {
                                        Layout.fillWidth: true
                                        implicitHeight: Kirigami.Units.gridUnit * 3.5
                                        clip: true
                                        Image {
                                            anchors.fill: parent
                                            fillMode: Image.PreserveAspectCrop
                                            source: lookChoice.modelData.look === "dark" ? kcm.darkPreview : kcm.lightPreview
                                        }
                                        // (automatic: the dark one over the right half)
                                        Item {
                                            visible: lookChoice.modelData.look === "auto"
                                            anchors.top: parent.top
                                            anchors.bottom: parent.bottom
                                            anchors.right: parent.right
                                            width: parent.width / 2
                                            clip: true
                                            Image {
                                                anchors.top: parent.top
                                                anchors.bottom: parent.bottom
                                                anchors.right: parent.right
                                                width: parent.width * 2
                                                fillMode: Image.PreserveAspectCrop
                                                source: kcm.darkPreview
                                            }
                                        }
                                    }
                                    QQC2.Label {
                                        Layout.fillWidth: true
                                        horizontalAlignment: Text.AlignHCenter
                                        text: lookChoice.modelData.name
                                        font.weight: lookChoice.chosen ? Font.DemiBold : Font.Normal
                                        color: lookChoice.chosen ? Kirigami.Theme.highlightColor : Kirigami.Theme.textColor
                                    }
                                }
                            }
                        }
                    }
                }
            }

            Card {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.alignment: Qt.AlignTop
                implicitHeight: lookLayout.implicitHeight + 32
                ColumnLayout {
                    id: lookLayout
                    anchors.fill: parent
                    anchors.margins: 16
                    spacing: 10
                    QQC2.Label { text: root.t("Worth a look", "Da guardare"); font.weight: Font.DemiBold }
                    Repeater {
                        model: {
                            const items = [];
                            if (!kcm.nightLight) {
                                items.push({ icon: "redshift-status-on", tint: "#6a5ad8", title: root.t("Night light is off", "Luce notturna spenta"),
                                             text: root.t("Warm colours in the evening tire the eyes less.", "Di sera i colori caldi stancano meno gli occhi."),
                                             action: root.t("Set up", "Imposta"), page: "kcm_nightlight" });
                            }
                            if (!BluezQt.Manager.bluetoothOperational && BluezQt.Manager.adapters.length > 0) {
                                items.push({ icon: "network-bluetooth-symbolic", tint: "#4a55c9", title: root.t("Bluetooth is off", "Bluetooth spento"),
                                             text: root.t("Headphones and mice will not connect.", "Cuffie e mouse non si collegheranno."),
                                             action: root.t("Open", "Apri"), page: "kcm_bluetooth" });
                            }
                            if (root.hasBattery && root.battery["Capacity"] !== undefined && root.battery["Capacity"] < 80) {
                                items.push({ icon: "battery-symbolic", tint: "#2f9e6a", title: root.t("The battery is wearing", "La batteria si sta consumando"),
                                             text: root.t("It holds %1% of its first charge.", "Tiene il %1% della carica di quando era nuova.").arg(root.battery["Capacity"]),
                                             action: root.t("Details", "Dettagli"), page: "kcm_powerdevilprofilesconfig" });
                            }
                            return items;
                        }
                        delegate: Rectangle {
                            required property var modelData
                            Layout.fillWidth: true
                            implicitHeight: suggestion.implicitHeight + 20
                            radius: 12
                            color: root.controlColor
                            RowLayout {
                                id: suggestion
                                anchors.fill: parent
                                anchors.margins: 10
                                spacing: 12
                                Rectangle {
                                    implicitWidth: 26; implicitHeight: 26; radius: 8; color: modelData.tint
                                    Layout.alignment: Qt.AlignTop
                                    Kirigami.Icon { anchors.centerIn: parent; width: 15; height: 15; source: modelData.icon; isMask: true; color: "white" }
                                }
                                ColumnLayout {
                                    spacing: 2
                                    Layout.fillWidth: true
                                    QQC2.Label { text: modelData.title; font.weight: Font.Medium; Layout.fillWidth: true; wrapMode: Text.Wrap }
                                    QQC2.Label { text: modelData.text; color: root.hint; font: Kirigami.Theme.smallFont; Layout.fillWidth: true; wrapMode: Text.Wrap }
                                }
                                QQC2.Button { text: modelData.action; onClicked: kcm.open(modelData.page) }
                            }
                        }
                    }
                    QQC2.Label {
                        visible: kcm.nightLight && BluezQt.Manager.bluetoothOperational
                        text: root.t("All in order.", "Tutto a posto.")
                        color: root.hint
                    }
                    Kirigami.Separator { Layout.fillWidth: true; Layout.topMargin: 4 }
                    RowLayout {
                        Layout.fillWidth: true
                        QQC2.Label { text: kcm.systemLine; color: root.hint; font: Kirigami.Theme.smallFont; Layout.fillWidth: true; elide: Text.ElideRight }
                        Kirigami.LinkButton {
                            text: root.t("About this system", "Informazioni sul sistema")
                            onClicked: kcm.open("kcm_about-distro")
                        }
                    }
                }
            }
        }
    }
}
