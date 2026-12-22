/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A network's name and password as a code for a phone's camera

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.prison as Prison

RowLayout {
    id: row
    required property var page
    property string code
    property string password
    Layout.fillWidth: true
    spacing: 16

    // (a camera wants dark on light, whatever the theme)
    Rectangle {
        implicitWidth: 156
        implicitHeight: 156
        radius: 10
        color: code.backgroundColor
        Prison.Barcode {
            id: code
            anchors.fill: parent
            anchors.margins: 10
            barcodeType: Prison.Barcode.QRCode
            content: row.code
            foregroundColor: "#15161c"
            // (not transparent: the picture is not cleared before it is drawn)
            backgroundColor: "#f4f5fb"
            Accessible.role: Accessible.Graphic
            Accessible.name: row.page.t("Code to join this network", "Codice per entrare in questa rete")
        }
    }
    ColumnLayout {
        Layout.fillWidth: true
        spacing: 8
        QQC2.Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: row.page.t("Point a phone's camera here to join.", "Inquadralo con la fotocamera del telefono per entrare.")
        }
        Fact {
            id: secret
            property bool shown
            visible: row.password.length > 0
            whole: true
            name: "Password"
            value: shown ? row.password : "••••••••"
            copyText: row.page.t("Copy", "Copia")
            copiedText: row.page.t("Copied", "Copiata")
            onCopied: kcm.copySecret(row.password)
        }
        QQC2.Button {
            visible: secret.visible
            flat: true
            icon.name: secret.shown ? "password-show-off" : "password-show-on"
            text: secret.shown ? row.page.t("Hide the password", "Nascondi la password") : row.page.t("Show the password", "Mostra la password")
            onClicked: secret.shown = !secret.shown
        }
    }
}
