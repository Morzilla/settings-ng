/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// How loud a device is: the home's thick slider, the button that makes it quiet, and a word if it is louder than it should

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

ColumnLayout {
    id: volume
    required property var page
    property var target
    property string name
    property bool listens
    readonly property int normal: 65536 // (PulseAudio's 100 %)
    readonly property int percent: Math.round((target?.volume ?? 0) / normal * 100)
    readonly property bool quiet: target?.muted ?? false
    spacing: 6

    RowLayout {
        spacing: 10
        ThickSlider {
            objectName: volume.listens ? "microphone" : "output"
            Layout.fillWidth: true
            page: volume.page
            name: volume.name
            whose: !volume.quiet ? "" : volume.listens ? volume.page.t("off", "spento") : volume.page.t("muted", "silenziato")
            percent: volume.percent
            to: volume.page.most
            still: volume.quiet
            glyph: volume.listens ? "audio-input-microphone-symbolic" : volume.quiet ? "audio-volume-muted-symbolic" : "audio-volume-high-symbolic"
            onMoved: percent => volume.target.volume = Math.round(percent / 100 * volume.normal)
        }
        MuteButton { Layout.alignment: Qt.AlignBottom; page: volume.page; target: volume.target; listens: volume.listens; whose: volume.target?.description ?? "" }
    }
    RowLayout {
        visible: volume.percent > 100
        spacing: 12
        Hint { color: volume.page.look.warning; text: volume.page.t("Louder than it is made for: it may crackle.", "Più forte di quanto è fatto per suonare: può gracchiare.") }
        QQC2.Button {
            text: volume.page.t("Back to 100%", "Torna al 100%")
            Keys.onReturnPressed: click()
            Keys.onEnterPressed: click()
            onClicked: volume.target.volume = volume.normal
        }
    }
}
