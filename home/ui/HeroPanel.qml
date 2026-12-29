/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The computer one is at: how it looks now, what it is connected to, and what one changes most often

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Rectangle {
    id: hero
    required property var page
    required property var words
    required property var bluetooth
    required property var sound
    readonly property var look: page.paint
    readonly property bool wide: width >= 700
    // what this computer has: the rest is not shown (and a thing asked whether it is seen would say no while all are hidden)
    readonly property bool hears: sound.sink !== null
    readonly property bool shines: kcm.brightness.available
    // (each screen has its own light: with two or more, a slider for each)
    readonly property bool several: kcm.brightness.ids.length > 1
    readonly property var switches: [["wifi", kcm.network.running && kcm.network.card], ["bluetooth", bluetooth.there],
                                     ["night", ["asking", "here", "away"].includes(kcm.night.state)], ["quiet", kcm.silence.server === "plasma"]].filter(one => one[1]).map(one => one[0])
    // turning Bluetooth off would stop what one is holding: it is asked first
    property bool cutting

    radius: 26
    implicitHeight: grid.implicitHeight + 40
    border.color: look.edge
    gradient: Gradient {
        orientation: Gradient.Horizontal
        GradientStop { position: 0; color: hero.look.heroFrom }
        GradientStop { position: 1; color: hero.look.heroTo }
    }
    Accessible.role: Accessible.Grouping
    Accessible.name: page.t("This computer", "Questo computer")

    onCuttingChanged: {
        // (the question goes, and the keyboard was on it: back to the switch that made it)
        if (!cutting && (keep.activeFocus || cut.activeFocus)) {
            blue.takeFocus(keep.visualFocus || cut.visualFocus ? Qt.TabFocusReason : Qt.OtherFocusReason);
        }
    }
    // (a silence that could not be saved, and then came from elsewhere, did not go wrong any more)
    readonly property string quietNow: kcm.silence.now.how
    onQuietNowChanged: {
        if (kcm.silence.error === "write") {
            kcm.silence.dismissError();
        }
    }
    Connections {
        target: hero.bluetooth
        function onInputsChanged() {
            if (hero.bluetooth.inputs.length === 0) {
                hero.cutting = false;
            }
        }
    }

    GridLayout {
        id: grid
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: 22
        anchors.rightMargin: 22
        columns: hero.wide ? 2 : 1
        columnSpacing: 24
        rowSpacing: 22

        // --- the drawing and the look
        ColumnLayout {
            Layout.alignment: Qt.AlignHCenter | Qt.AlignVCenter
            Layout.fillWidth: !hero.wide
            Layout.preferredWidth: hero.wide ? 328 : -1
            Layout.maximumWidth: hero.wide ? 328 : -1
            spacing: 8
            ComputerPicture {
                Layout.alignment: Qt.AlignHCenter
                Layout.bottomMargin: 10
                laptop: kcm.computer.kind === "laptop"
                mode: kcm.look
                brightness: kcm.brightness.available ? kcm.brightness.percent : -1
                warm: kcm.night.warm
                Accessible.name: (laptop ? hero.page.t("A laptop", "Un portatile") : hero.page.t("A computer with its screen", "Un computer col suo schermo"))
                    + ", " + ({ light: hero.page.t("with the light look", "con l'aspetto chiaro"), dark: hero.page.t("with the dark look", "con l'aspetto scuro") }[mode] ?? hero.page.t("half light and half dark", "metà chiaro e metà scuro"))
            }
            GridLayout {
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: Math.min(316, parent.width)
                // (with large letters the name goes above)
                columns: lookName.implicitWidth + choice.implicitWidth + 12 <= 317 ? 2 : 1
                columnSpacing: 12
                rowSpacing: 6
                QQC2.Label { id: lookName; text: hero.page.t("Look", "Aspetto"); color: hero.look.ink; font.weight: Font.DemiBold }
                LookChoice {
                    id: choice
                    Layout.fillWidth: true
                    page: hero.page
                    chosen: kcm.look
                    onAsked: mode => kcm.setLook(mode)
                }
            }
            // what has come of it, only if there is something to say
            QQC2.Label {
                visible: kcm.lookFailure.length > 0
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                font: hero.look.small
                color: hero.look.bad
                Accessible.role: Accessible.AlertMessage
                Accessible.name: text
                text: kcm.lookFailure === "journal"
                    ? hero.page.t("Nothing was changed: how it is now could not be saved, and there would be no undo. The disk may be full.", "Non è cambiato niente: non si è potuto salvare com'è adesso, e non si potrebbe annullare. Forse il disco è pieno.")
                    : hero.page.t("It could not be applied.", "Non si è potuto applicare.")
            }
            QQC2.Label {
                readonly property var parts: ({
                    style: hero.page.t("buttons and fields", "pulsanti e campi"), icons: hero.page.t("icons", "icone"), frames: hero.page.t("window frames", "cornici delle finestre"),
                    panel: hero.page.t("panel style", "stile del pannello"), pointer: hero.page.t("pointer", "puntatore"), fonts: hero.page.t("typeface", "carattere"),
                    start: hero.page.t("start picture", "schermata di avvio")
                })
                visible: kcm.lookReplaced.length > 0
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                font: hero.look.small
                color: hero.look.soft
                text: hero.page.t("Also replaced, though you had chosen it: %1.", "Sostituito anche ciò che avevi scelto tu: %1.").arg(kcm.lookReplaced.map(part => parts[part] ?? part).join(", "))
            }
            WordLink {
                visible: kcm.lookChangedHere
                Layout.alignment: Qt.AlignHCenter
                page: hero.page
                text: hero.page.t("See or undo the change of look", "Rivedi o annulla il cambio di aspetto")
                more: true
                onClicked: kcm.open("kcm_nglook")
            }
        }

        // --- its name, how it is, and the controls
        ColumnLayout {
            id: side
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignVCenter
            spacing: 16
            readonly property int columns: width >= Kirigami.Units.gridUnit * 24 ? 2 : 1

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 4
                GridLayout {
                    Layout.fillWidth: true
                    // (a long name, or large letters: the battery goes under it)
                    columns: Math.min(name.implicitWidth, Kirigami.Units.gridUnit * 18) + (battery.visible ? battery.implicitWidth + 12 : 0) <= side.width ? 2 : 1
                    columnSpacing: 12
                    rowSpacing: 6
                    QQC2.Label {
                        id: name
                        Layout.fillWidth: true
                        text: hero.words.computerName
                        color: hero.look.ink
                        textFormat: Text.PlainText
                        font.pointSize: Kirigami.Theme.defaultFont.pointSize * 1.7
                        font.weight: Font.DemiBold
                        font.letterSpacing: -0.2
                        wrapMode: Text.Wrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                        QQC2.ToolTip.visible: truncated && overName.hovered
                        QQC2.ToolTip.text: text
                        QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
                        HoverHandler { id: overName }
                        Accessible.role: Accessible.Heading
                    }
                    RowLayout {
                        id: battery
                        readonly property var now: kcm.computer.battery
                        visible: now.percent !== undefined
                        spacing: 10
                        Accessible.role: Accessible.StaticText
                        Accessible.name: (now.ups ? hero.page.t("UPS ", "Gruppo di continuità ") : hero.page.t("Battery ", "Batteria ")) + hero.words.at(now.percent ?? 0) + (hero.words.batteryWords ? ", " + hero.words.batteryWords : "")
                        QQC2.Label { text: hero.words.batteryWords; visible: text.length > 0; font: hero.look.small; color: hero.look.soft; Accessible.ignored: true }
                        BatteryGlyph { page: hero.page; percent: battery.now.percent ?? 0; charging: battery.now.state === "charging" }
                        QQC2.Label { text: (battery.now.percent ?? 0) + "%"; color: hero.look.ink; font.pointSize: Kirigami.Theme.defaultFont.pointSize * 1.33; font.weight: Font.DemiBold; Accessible.ignored: true }
                    }
                }
                QQC2.Label {
                    // (its place is kept while it is not known, or everything under it would move)
                    Layout.fillWidth: true
                    text: hero.words.connection || " "
                    color: hero.look.ink
                    textFormat: Text.PlainText
                    font.pointSize: Kirigami.Theme.defaultFont.pointSize * 1.1
                    wrapMode: Text.Wrap
                    maximumLineCount: 3
                    elide: Text.ElideRight
                }
            }

            GridLayout {
                Layout.fillWidth: true
                visible: hero.hears || hero.shines && !hero.several
                // (a single one takes the whole row; not by a span, that uniform cells do not count well)
                columns: hero.hears && hero.shines && !hero.several ? side.columns : 1
                uniformCellWidths: true
                columnSpacing: 20
                rowSpacing: 14
                ThickSlider {
                    id: volume
                    objectName: "volume"
                    visible: hero.hears
                    Layout.fillWidth: true
                    page: hero.page
                    name: "Volume"
                    whose: hero.sound.whose
                    percent: hero.sound.percent
                    amount: hero.sound.muted ? hero.page.t("muted", "muto") : hero.sound.percent + "%"
                    still: hero.sound.muted
                    glyph: hero.sound.muted ? "audio-volume-muted-symbolic" : "audio-volume-high-symbolic"
                    onMoved: percent => hero.sound.set(percent)
                }
                ThickSlider {
                    id: light
                    objectName: "light"
                    visible: hero.shines && !hero.several
                    Layout.fillWidth: true
                    page: hero.page
                    name: hero.page.t("Brightness", "Luminosità")
                    whose: kcm.brightness.failed ? hero.page.t("Not accepted", "Non accettata")
                         : kcm.brightness.screens.find(one => one.id === kcm.brightness.current)?.name ?? ""
                    percent: kcm.brightness.percent
                    glyph: "display-brightness-high-symbolic"
                    onMoved: percent => kcm.brightness.set(percent)
                }
            }
            GridLayout {
                Layout.fillWidth: true
                visible: hero.several
                columns: side.columns
                uniformCellWidths: true
                columnSpacing: 20
                rowSpacing: 14
                Repeater {
                    model: hero.several ? kcm.brightness.ids : []
                    delegate: ThickSlider {
                        id: oneLight
                        required property string modelData
                        required property int index
                        readonly property var its: kcm.brightness.screens.find(one => one.id === modelData) ?? {}
                        objectName: "light" + index
                        Layout.fillWidth: true
                        page: hero.page
                        name: hero.page.t("Brightness", "Luminosità")
                        whose: its.failed ? hero.page.t("%1: not accepted", "%1: non accettata").arg(its.name) : its.name ?? ""
                        spoken: its.name ? name + ", " + its.name : name
                        percent: its.percent ?? 0
                        glyph: "display-brightness-high-symbolic"
                        onMoved: percent => kcm.brightness.setOf(modelData, percent)
                    }
                }
            }

            GridLayout {
                id: pills
                Layout.fillWidth: true
                Layout.fillHeight: false
                // (one left alone in its row takes all of it)
                readonly property string last: hero.switches.length % 2 === 1 ? hero.switches[hero.switches.length - 1] : ""
                visible: hero.switches.length > 0
                columns: side.columns
                uniformCellWidths: true
                columnSpacing: 20
                rowSpacing: 10

                SwitchPill {
                    id: wifi
                    objectName: "wifi"
                    visible: hero.switches.includes(objectName)
                    Layout.columnSpan: pills.last === objectName ? side.columns : 1
                    page: hero.page
                    name: "Wi‑Fi"
                    glyph: "network-wireless-symbolic"
                    tint: "#3f8fd9"
                    on: kcm.network.on && !kcm.network.blocked
                    switchable: !kcm.network.blocked
                    hint: hero.words.wifiWords
                    wrong: kcm.network.failed
                    onToggled: on => kcm.network.turn(on)
                    onOpened: kcm.open("kcm_ngnetwork")
                }
                SwitchPill {
                    id: blue
                    objectName: "bluetooth"
                    visible: hero.switches.includes(objectName)
                    Layout.columnSpan: pills.last === objectName ? side.columns : 1
                    page: hero.page
                    name: "Bluetooth"
                    glyph: "network-bluetooth-symbolic"
                    tint: "#4a55c9"
                    on: hero.bluetooth.on
                    hint: hero.words.bluetoothWords
                    wrong: hero.bluetooth.failed
                    onToggled: on => {
                        if (!on && hero.bluetooth.inputs.length > 0) {
                            hero.cutting = true;
                            Qt.callLater(() => keep.forceActiveFocus(Qt.TabFocusReason));
                        } else {
                            hero.cutting = false;
                            hero.bluetooth.turn(on);
                        }
                    }
                    onOpened: kcm.open("kcm_ngbluetooth")
                }
                SwitchPill {
                    id: night
                    objectName: "night"
                    visible: hero.switches.includes(objectName)
                    Layout.columnSpan: pills.last === objectName ? side.columns : 1
                    page: hero.page
                    name: hero.page.t("Night light", "Luce notturna")
                    glyph: "weather-clear-night-symbolic"
                    tint: "#6a5ad8"
                    on: kcm.night.state === "here" && kcm.night.on
                    switchable: kcm.night.state === "here" && !kcm.night.locked
                    hint: hero.words.nightWords
                    wrong: kcm.night.error.length > 0
                    onToggled: on => kcm.night.turn(on)
                    onOpened: kcm.open("kcm_ngnight")
                }
                SwitchPill {
                    id: quiet
                    objectName: "quiet"
                    visible: hero.switches.includes(objectName)
                    Layout.columnSpan: pills.last === objectName ? side.columns : 1
                    page: hero.page
                    name: hero.page.t("Do not disturb", "Non disturbare")
                    glyph: on ? "notifications-disabled-symbolic" : "notifications-symbolic"
                    tint: "#d9772f"
                    on: hero.words.silent
                    switchable: kcm.silence.now.how !== "asking"
                    hint: hero.words.silenceWords
                    wrong: kcm.silence.error.length > 0
                    onToggled: on => {
                        if (on) {
                            kcm.silence.beSilent("ever");
                        } else {
                            kcm.silence.endSilence();
                        }
                    }
                    onOpened: kcm.open("kcm_ngnotifications")
                }
            }
            Notice {
                visible: hero.cutting
                icon: "input-mouse-symbolic"
                text: hero.page.t("%1 will stop working at once. Do you have another mouse or keyboard at hand?", hero.bluetooth.inputs.length > 1 ? "%1 smetteranno subito di funzionare. Hai un altro mouse o un'altra tastiera a portata di mano?"
                                                                                                                                                     : "%1 smetterà subito di funzionare. Hai un altro mouse o un'altra tastiera a portata di mano?")
                    .arg(hero.words.joined(hero.bluetooth.inputs.map(name => hero.page.t("“%1”", "«%1»").arg(name))))
                Keys.onEscapePressed: hero.cutting = false
                ColumnLayout {
                    spacing: 6
                    FrostButton { id: keep; Layout.fillWidth: true; Layout.minimumWidth: implicitWidth; page: hero.page; text: hero.page.t("Leave it on", "Lascialo acceso"); onClicked: hero.cutting = false }
                    FrostButton { id: cut; Layout.fillWidth: true; Layout.minimumWidth: implicitWidth; page: hero.page; text: hero.page.t("Turn off", "Spegni"); onClicked: { hero.cutting = false; hero.bluetooth.turn(false); } }
                }
            }
        }
    }
}
