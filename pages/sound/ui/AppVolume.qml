/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// One that plays, on one line: there may be many

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

RowLayout {
    id: row
    required property var page
    property string name
    // what it is playing, if it says so
    property string what
    property string icon
    property var target
    readonly property int normal: 65536
    property bool listens
    // where it plays, or what it listens to, if there is a choice
    property var devices
    property int device: -1
    signal moved(int device)
    readonly property int percent: Math.round((target?.volume ?? 0) / normal * 100)
    spacing: 12

    Kirigami.Icon { implicitWidth: 28; implicitHeight: 28; source: row.icon; fallback: row.listens ? "audio-input-microphone-symbolic" : "audio-speakers-symbolic" }
    ColumnLayout {
        Layout.preferredWidth: Math.min(Kirigami.Units.gridUnit * 11, (row.page.width - 90) * 0.32)
        Layout.fillWidth: false
        spacing: 0
        QQC2.Label { id: title; Layout.fillWidth: true; text: row.name; textFormat: Text.PlainText; elide: Text.ElideRight }
        Hint { id: words; visible: text.length > 0 && text !== row.name; text: row.what; wrapMode: Text.NoWrap; elide: Text.ElideRight }
        HoverHandler { id: over }
        QQC2.ToolTip.visible: over.hovered && (title.truncated || words.truncated)
        QQC2.ToolTip.text: [row.name, row.what].filter(one => one).join("\n")
        QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
    }
    QQC2.Slider {
        id: slider
        Layout.fillWidth: true
        from: 0
        to: row.page.most
        // (one scrolls the page with the pointer over it: that changes nothing)
        wheelEnabled: false
        opacity: row.target?.muted ? 0.5 : 1
        enabled: row.target !== null && row.target !== undefined
        onMoved: row.target.volume = Math.round(value / 100 * row.normal)
        Accessible.name: row.page.t("Volume of %1", "Volume di %1").arg(row.name)
        Accessible.description: row.percent + "%"
        Binding { target: slider; property: "value"; value: Math.min(slider.to, row.percent); when: !slider.pressed; restoreMode: Binding.RestoreNone }
    }
    QQC2.Label {
        Layout.preferredWidth: Kirigami.Units.gridUnit * 2.4
        horizontalAlignment: Text.AlignRight
        text: row.percent + "%"
        color: row.percent > 100 ? row.page.look.warning : row.page.look.text
        font.weight: Font.DemiBold
    }
    MuteButton { page: row.page; target: row.target; whose: row.name; listens: row.listens }
    WhereButton {
        visible: (row.devices?.count ?? 0) > 1
        page: row.page
        devices: row.devices
        now: row.device
        listens: row.listens
        whose: row.name
        onPicked: device => row.moved(device)
    }
}
