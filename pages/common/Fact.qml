/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A name and a value; if one may want it elsewhere, a button copies it

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

RowLayout {
    id: fact
    property string name
    property string value
    property string copyText
    property string copiedText
    property bool copyable: true
    // the value below its name, and all of it, on as many lines as it takes
    property bool whole
    signal copied()
    Layout.fillWidth: true
    spacing: 8

    Look { id: look; around: fact }
    GridLayout {
        Layout.fillWidth: true
        columns: fact.whole ? 1 : 2
        columnSpacing: 8
        rowSpacing: 2
        QQC2.Label {
            Layout.preferredWidth: 120
            text: fact.name
            color: look.hint
            elide: Text.ElideRight
        }
        QQC2.Label {
            Layout.fillWidth: true
            text: fact.value
            textFormat: Text.PlainText
            elide: fact.whole ? Text.ElideNone : Text.ElideMiddle
            wrapMode: fact.whole ? Text.WrapAnywhere : Text.NoWrap
        }
    }
    QQC2.Label {
        visible: done.running
        text: fact.copiedText
        color: look.accent
    }
    QQC2.ToolButton {
        // (not "visible": the rows keep one height)
        opacity: fact.copyable ? 1 : 0
        enabled: fact.copyable
        icon.name: done.running ? "checkmark" : "edit-copy"
        implicitWidth: 28
        implicitHeight: 28
        Accessible.name: fact.copyText + ": " + fact.name
        QQC2.ToolTip.text: fact.copyText
        QQC2.ToolTip.visible: hovered && !done.running
        onClicked: {
            fact.copied();
            done.restart();
        }
        Timer { id: done; interval: 1800 }
    }
}
