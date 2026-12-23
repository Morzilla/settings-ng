/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A thing to turn on or off: a glyph (optional), its name, a line about it, a switch. "on" is how things are, "toggled"
// what one asks for: if nothing comes of it, the switch goes back to how things are.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

RowLayout {
    id: row
    property string text
    // the name for who hears it, if the text alone does not say whose it is
    property string spoken: text
    property string hint
    property color hintColor: look.hint
    property string icon
    // the name as a card's title
    property bool title
    property color tint: "#3f8fd9"
    property bool on
    property bool busy
    // while it is busy the switch stays where it was put (a password may take long to type): who uses the row calls
    // "settle" if nothing comes of it
    property bool patient
    property alias switchEnabled: control.enabled
    // a line around the switch while the keyboard is on it (the style draws none)
    property bool ring
    // for large letters, unsteady hands and tired eyes: a long name goes on a second line, there is more to press than the
    // drawn switch, and one that is off has an edge (the style's own is hardly seen on a light card)
    property bool roomy
    // (larger, for the one thing a page is about)
    property int tileSize: 38
    property font hintFont: Kirigami.Theme.smallFont
    signal toggled(bool on)

    function settle() {
        control.checked = Qt.binding(() => row.on);
    }

    function takeFocus() {
        control.forceActiveFocus(Qt.TabFocusReason);
    }

    Layout.fillWidth: true
    spacing: 12

    Look { id: look; around: row }
    Tile { visible: row.icon.length > 0; size: row.tileSize; icon: row.icon; tint: row.tint; lit: row.on }
    ColumnLayout {
        Layout.fillWidth: true
        spacing: 1
        QQC2.Label {
            Layout.fillWidth: true
            text: row.text
            textFormat: Text.PlainText
            font.weight: row.title ? Font.DemiBold : Font.Normal
            elide: row.roomy ? Text.ElideNone : Text.ElideRight
            wrapMode: row.roomy ? Text.Wrap : Text.NoWrap
            // (the name turns it on and off too, as one expects)
            TapHandler { enabled: control.enabled; onTapped: { control.toggle(); control.toggled(); } }
        }
        Hint { visible: text.length > 0; text: row.hint; color: row.hintColor; font: row.hintFont }
    }
    QQC2.BusyIndicator {
        visible: row.busy
        implicitWidth: 22
        implicitHeight: 22
    }
    QQC2.Switch {
        id: control
        Layout.minimumHeight: row.roomy ? 36 : -1
        checked: row.on
        Accessible.name: row.spoken
        Accessible.description: row.hint
        onToggled: {
            row.toggled(checked);
            back.restart();
        }
        Timer { id: back; interval: 6000; onTriggered: row.patient && row.busy ? restart() : row.settle() }
        Rectangle {
            visible: row.roomy && !control.checked && control.indicator !== null
            x: control.indicator?.x ?? 0
            y: (control.indicator?.y ?? 0) + ((control.indicator?.height ?? 0) - height) / 2
            width: control.indicator?.width ?? 0
            height: Math.min(control.indicator?.height ?? 0, Math.round(width * 0.55))
            radius: height / 2
            color: "transparent"
            border.color: Qt.alpha(look.hint, 0.7)
            opacity: control.enabled ? 1 : 0.5
        }
        Rectangle {
            visible: row.ring && control.visualFocus
            anchors.fill: parent
            anchors.margins: -4
            radius: height / 2
            color: "transparent"
            border.width: 2
            border.color: Qt.alpha(look.text, 0.7)
        }
    }
}
