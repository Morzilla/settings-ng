/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// One of your devices: what it is, how it is doing, a button to connect or disconnect it; a click opens the rest

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Rectangle {
    id: row
    required property var page
    required property string path
    required property string deviceName
    required property string address
    required property string bluezIcon
    required property int deviceClass
    required property int appearance
    required property var uuids
    required property int battery
    required property bool connected
    required property bool trusted
    required property bool blocked
    required property string action
    required property string failure
    required property bool gone
    required property bool input
    signal forgotten()

    readonly property bool audio: page.isAudio(deviceClass, bluezIcon, uuids)
    readonly property var kind: page.kindOf(audio, deviceClass, bluezIcon, appearance)
    readonly property bool open: page.opened === path
    readonly property bool keyed: button.visualFocus || doIt.visualFocus || cutting
    // whether to forget it; whether to disconnect it, with one's hand on it
    property bool asking
    property bool cutting
    readonly property string what: t(kind.en, kind.it)
    readonly property string words: gone ? t("No longer among your devices", "Non è più fra i tuoi dispositivi")
        : action === "connecting" ? t("Connecting…", "Mi collego…") : action === "disconnecting" ? t("Disconnecting…", "Mi scollego…")
        : connected ? t("Connected", "Collegato") : blocked ? t("Blocked", "Bloccato") : t("Not connected", "Non collegato")

    function t(en, it) {
        return page.t(en, it);
    }
    function forgetOrNot(yes) {
        asking = false;
        if (yes) {
            page.opened = "";
            forgotten();
        } else {
            forget.forceActiveFocus(Qt.TabFocusReason);
        }
    }

    function askToForget() {
        page.opened = path;
        asking = true;
        // (once it is there: an item that is not shown takes no focus)
        Qt.callLater(() => keep.forceActiveFocus(Qt.TabFocusReason));
    }
    function cutOrNot(yes) {
        cutting = false;
        doIt.forceActiveFocus(Qt.TabFocusReason);
        if (yes) {
            kcm.disconnectDevice(path);
        }
    }

    onOpenChanged: {
        asking = false;
        name.editing = false;
        if (open) {
            page.reveal(row);
        }
    }
    // (or the list would stay held for a row that has nothing more to say)
    onGoneChanged: if (gone && open) page.opened = "";
    onAskingChanged: if (asking) page.reveal(row);
    onCuttingChanged: if (cutting) page.reveal(row);
    onConnectedChanged: cutting = false

    Layout.fillWidth: true
    implicitHeight: column.implicitHeight
    radius: 10
    color: open ? page.openColor : "transparent"
    border.color: open ? look.cardEdge : "transparent"
    opacity: gone ? 0.6 : 1

    Look { id: look; around: row }

    ColumnLayout {
        id: column
        width: parent.width
        spacing: 0

        QQC2.AbstractButton {
            id: button
            Layout.fillWidth: true
            implicitHeight: 58
            leftPadding: 8
            rightPadding: 8
            hoverEnabled: true
            enabled: !row.gone
            text: row.deviceName
            Accessible.name: [row.deviceName, row.what, row.words, row.battery >= 0 ? row.t("battery %1%", "batteria %1%").arg(row.battery) : ""].filter(s => s).join(", ")
            Accessible.description: row.open ? row.t("Closes the details", "Chiude i dettagli") : row.t("Opens the details", "Apre i dettagli")
            onClicked: row.page.opened = row.open ? "" : row.path
            Keys.onReturnPressed: clicked()
            Keys.onEnterPressed: clicked()
            Keys.onEscapePressed: event => { if (row.open) row.page.opened = ""; else event.accepted = false; }
            background: Rectangle {
                radius: 10
                color: button.hovered && !row.open && !row.gone ? look.controlColor : "transparent"
                border.width: button.visualFocus ? 2 : 0
                border.color: look.accent
            }
            contentItem: RowLayout {
                spacing: 12
                Tile { size: 42; icon: row.kind.icon; tint: row.kind.tint; lit: row.connected }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 1
                    QQC2.Label {
                        Layout.fillWidth: true
                        text: row.deviceName
                        textFormat: Text.PlainText
                        font.weight: Font.DemiBold
                        elide: Text.ElideRight
                    }
                    Hint { text: row.what.length > 0 && !row.gone ? row.what + " · " + row.words : row.words; wrapMode: Text.NoWrap; elide: Text.ElideRight; color: row.connected || row.action.length > 0 ? look.accent : look.hint }
                }
                QQC2.BusyIndicator { visible: row.action.length > 0; implicitWidth: 22; implicitHeight: 22 }
                RowLayout {
                    visible: row.battery >= 0
                    spacing: 4
                    readonly property color shade: row.battery <= 15 ? look.warning : look.hint
                    Kirigami.Icon {
                        implicitWidth: 18
                        implicitHeight: 18
                        source: "battery-" + String(Math.round(row.battery / 10) * 10).padStart(3, "0") + "-symbolic"
                        isMask: true
                        color: parent.shade
                    }
                    QQC2.Label { text: row.battery + "%"; font: Kirigami.Theme.smallFont; color: parent.shade }
                }
                Kirigami.Icon { implicitWidth: 16; implicitHeight: 16; source: row.open ? "arrow-up-symbolic" : "arrow-down-symbolic"; isMask: true; color: look.hint }
                QQC2.Button {
                    id: doIt
                    enabled: !row.gone && row.action !== "disconnecting"
                    // (one width, whatever it says: the rest of the row does not move)
                    Layout.preferredWidth: Math.max(implicitWidth, Kirigami.Units.gridUnit * 5)
                    text: row.action === "connecting" ? row.t("Cancel", "Annulla") : row.connected || row.action === "disconnecting" ? row.t("Disconnect", "Scollega") : row.t("Connect", "Collega")
                    Accessible.description: row.deviceName
                    // (the second click of a double one is not an answer to what the button has just begun to say)
                    onTextChanged: fresh.restart()
                    Timer { id: fresh; interval: 500 }
                    onClicked: {
                        if (fresh.running) {
                            return;
                        }
                        if (row.connected && row.input) { // (also while it is still "connecting": it may work already)
                            row.cutting = true;
                            Qt.callLater(() => leave.forceActiveFocus(Qt.TabFocusReason));
                        } else if (row.connected || row.action === "connecting") {
                            kcm.disconnectDevice(row.path);
                        } else {
                            kcm.connectDevice(row.path);
                        }
                    }
                }
            }
        }

        Notice {
            visible: row.cutting && !row.gone
            Layout.leftMargin: 62
            Layout.rightMargin: 8
            Layout.bottomMargin: 10
            Keys.onEscapePressed: row.cutOrNot(false)
            icon: "input-mouse-symbolic"
            text: row.page.cutWords([row.deviceName])
            QQC2.Button { id: leave; text: row.t("Leave it connected", "Lascialo collegato"); onClicked: row.cutOrNot(false) }
            QQC2.Button { text: row.t("Disconnect", "Scollega"); onClicked: row.cutOrNot(true) }
        }
        Notice {
            visible: row.failure.length > 0 && !row.gone
            Layout.leftMargin: 62
            Layout.rightMargin: 8
            Layout.bottomMargin: 10
            Layout.fillWidth: true
            tint: look.bad
            text: row.page.failureWords(row.failure)
            QQC2.Button {
                visible: row.failure === "keys"
                text: row.t("Forget it", "Dimenticalo")
                onClicked: row.askToForget()
            }
            QQC2.Button { text: row.t("Close", "Chiudi"); onClicked: kcm.clearFailure(row.path) }
        }

        ColumnLayout {
            visible: row.open && !row.gone
            Layout.fillWidth: true
            Layout.leftMargin: 62
            Layout.rightMargin: 12
            Layout.bottomMargin: 12
            spacing: 10

            SwitchRow {
                text: row.t("Connect by itself", "Collegati da solo")
                hint: row.t("When it is turned on near the computer", "Quando lo accendi vicino al computer")
                on: row.trusted
                onToggled: on => { row.page.refused = ""; kcm.setTrusted(row.path, on); }
            }
            Fact {
                name: row.t("Address", "Indirizzo")
                value: row.address
                copyText: row.t("Copy", "Copia")
                copiedText: row.t("Copied", "Copiato")
                onCopied: kcm.copy(value)
            }
            Divider {}
            NameRow {
                id: name
                page: row.page
                asker: rename
                hint: row.t("Name", "Nome")
                name: row.deviceName
                onSaved: name => { row.page.refused = ""; kcm.rename(row.path, name); }
            }
            RowLayout {
                visible: !row.asking && !name.editing
                Layout.fillWidth: true
                spacing: 8
                QQC2.Button {
                    id: rename
                    text: row.t("Rename", "Cambia nome")
                    Accessible.description: row.deviceName
                    onClicked: name.edit()
                }
                QQC2.Button {
                    id: forget
                    icon.name: "edit-delete-symbolic"
                    text: row.t("Forget", "Dimentica")
                    Accessible.description: row.deviceName
                    onClicked: row.askToForget()
                }
                Item { Layout.fillWidth: true }
                Kirigami.LinkButton {
                    visible: row.audio
                    activeFocusOnTab: true
                    text: row.t("Volume and microphone", "Volume e microfono")
                    onClicked: kcm.openPage("kcm_ngsound")
                }
            }
            Notice {
                visible: row.asking
                Keys.onEscapePressed: row.forgetOrNot(false)
                icon: "edit-delete-symbolic"
                tint: look.bad
                text: (row.connected && row.input ? row.t("Forget “%1”? It stops working at once, and to use it again you will have to add it anew.", "Dimenticare «%1»? Smette subito di funzionare, e per usarlo ancora dovrai aggiungerlo di nuovo.")
                                                                                 : row.t("Forget “%1”? To use it again you will have to add it anew.", "Dimenticare «%1»? Per usarlo ancora dovrai aggiungerlo di nuovo.")).arg(row.deviceName)
                QQC2.Button { id: keep; text: row.t("Keep it", "Tienilo"); onClicked: row.forgetOrNot(false) }
                QQC2.Button { text: row.t("Forget", "Dimentica"); onClicked: row.forgetOrNot(true) }
            }
        }
    }
}
