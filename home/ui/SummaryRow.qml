/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A thing that has been found or that has changed: its glyph, what it is, a line about it, and one button at most, besides the one that takes it off the list

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

RowLayout {
    id: row
    required property var page
    property string title
    property string text
    // the line says what went wrong
    property bool wrong
    property string glyph
    property color tint
    // how much of it is full, from 0 to 1; below zero: it is not something that fills up
    property real part: -1
    property alias button: button
    property alias other: other
    readonly property var look: page.paint

    Layout.fillWidth: true
    Layout.minimumHeight: 56
    spacing: 12
    HomeTile { size: 32; icon: row.glyph; tint: row.tint }
    ColumnLayout {
        Layout.fillWidth: true
        // (two rows of large letters must not touch)
        Layout.topMargin: 3
        Layout.bottomMargin: 3
        spacing: 0
        QQC2.Label { Layout.fillWidth: true; text: row.title; color: row.look.ink; textFormat: Text.PlainText; font.weight: Font.DemiBold; wrapMode: Text.Wrap; maximumLineCount: 2; elide: Text.ElideRight }
        QQC2.Label {
            Layout.fillWidth: true
            visible: text.length > 0
            text: row.text
            textFormat: Text.PlainText
            font: row.look.small
            color: row.wrong ? row.look.bad : row.look.soft
            wrapMode: Text.Wrap
            maximumLineCount: row.wrong ? 4 : 2
            elide: Text.ElideRight
            Accessible.role: row.wrong ? Accessible.AlertMessage : Accessible.StaticText
            Accessible.name: text
        }
        Rectangle {
            visible: row.part >= 0
            Layout.fillWidth: true
            Layout.maximumWidth: 190
            Layout.topMargin: 5
            implicitHeight: 5
            radius: 2.5
            color: row.look.track
            Rectangle { width: Math.max(5, parent.width * Math.min(1, row.part)); height: 5; radius: 2.5; color: row.look.amber }
        }
    }
    FrostButton {
        id: other
        page: row.page
        visible: text.length > 0
        Accessible.description: row.title
    }
    FrostButton {
        id: button
        page: row.page
        visible: text.length > 0
        Accessible.description: row.title
    }
}
