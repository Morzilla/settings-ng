/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// On trial: how long is left, "no" (where the keyboard is) and "yes"

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Rectangle {
    id: ask
    required property var page
    required property string what
    readonly property bool holdsFocus: back.activeFocus || keep.activeFocus
    readonly property double until: visible ? kcm.question.until ?? 0 : 0
    readonly property bool going: kcm.question.back ?? false
    property real seconds: 15
    // (the page scrolls to all of it, not only to the button the keyboard is on)
    readonly property bool shownWhole: true
    readonly property string how: page.t("If you do nothing it goes back as it was, by itself.", "Se non fai niente torna com'era, da solo.")

    Layout.fillWidth: true
    implicitHeight: inner.implicitHeight + 24
    radius: 12
    color: Qt.alpha(look.accent, look.dark ? 0.18 : 0.10)
    border.color: Qt.alpha(look.edge, 0.55)
    Accessible.role: Accessible.AlertMessage
    Accessible.name: title.text + " " + how

    readonly property var look: ask.page.look

    onUntilChanged: seconds = until > 0 ? Math.max(0, (until - Date.now()) / 1000) : 15
    onVisibleChanged: {
        if (visible) {
            seconds = 15;
            Qt.callLater(() => back.forceActiveFocus(Qt.TabFocusReason));
            Accessible.announce(title.text + " " + how, Accessible.Assertive);
        }
    }
    Timer {
        running: ask.visible && ask.until > 0
        interval: 200
        repeat: true
        onTriggered: ask.seconds = Math.max(0, (ask.until - Date.now()) / 1000)
    }
    Keys.onEscapePressed: kcm.takeBack()

    ColumnLayout {
        id: inner
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 12
        spacing: 10
        GridLayout {
            Layout.fillWidth: true
            columns: ask.page.narrow ? 1 : 2
            columnSpacing: 14
            rowSpacing: 10
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                QQC2.Label {
                    id: title
                    Layout.fillWidth: true
                    text: ask.what === "reader" ? ask.page.t("Do you hear the voice?", "Senti la voce?") : ask.page.t("Is it better like this?", "Così va meglio?")
                    font.weight: Font.DemiBold
                    wrapMode: Text.Wrap
                }
                Hint {
                    color: look.text
                    text: ask.going ? ask.page.t("Going back as it was…", "Torna com'era…")
                        : ask.until > 0 ? ask.page.t("In %1 seconds it goes back as it was, by itself.", "Tra %1 secondi torna com'era, da solo.").arg(Math.ceil(ask.seconds))
                                        : ask.page.t("A moment…", "Un momento…")
                    Accessible.ignored: true
                }
            }
            // (pressed, they are not taken away from the keyboard: it goes to the switch when this closes)
            RowLayout {
                spacing: 8
                opacity: ask.going ? 0.5 : 1
                QQC2.Button {
                    id: back
                    Layout.minimumHeight: 36
                    text: ask.page.t("No, go back", "No, torna com'era")
                    Accessible.description: ask.how
                    Keys.onReturnPressed: click()
                    Keys.onEnterPressed: click()
                    onClicked: kcm.takeBack()
                }
                QQC2.Button {
                    id: keep
                    Layout.minimumHeight: 36
                    Layout.fillHeight: true
                    text: ask.page.t("Yes, keep it", "Sì, tieni")
                    leftPadding: 16
                    rightPadding: 16
                    opacity: enabled ? 1 : 0.5
                    contentItem: QQC2.Label { text: keep.text; color: look.text; font.weight: Font.DemiBold; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                    // (the style draws a "highlighted" one as any other)
                    background: Rectangle {
                        radius: height / 2
                        color: Qt.alpha(look.edge, (look.dark ? 0.34 : 0.22) + (keep.hovered || keep.down ? 0.1 : 0))
                        border.width: keep.visualFocus ? 2 : 1
                        border.color: keep.visualFocus ? Qt.alpha(look.text, 0.8) : look.edge
                    }
                    // (what is not there yet cannot be kept: until then it may still have to go back)
                    enabled: ask.until > 0 && !kcm.busy.includes(ask.what)
                    Keys.onReturnPressed: click()
                    Keys.onEnterPressed: click()
                    onClicked: kcm.keep()
                }
            }
        }
        // the time left
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 4
            radius: 2
            color: look.veil
            Rectangle {
                width: parent.width * Math.min(1, ask.seconds / 15)
                height: parent.height
                radius: 2
                color: look.edge
            }
        }
    }
}
