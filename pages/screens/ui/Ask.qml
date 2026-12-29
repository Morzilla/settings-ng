/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// "Is it all right like this?": how long is left, "no" (where the keyboard is) and "yes". Over the page, always in sight:
// what one is asked about may have made everything larger

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Item {
    id: ask
    required property var page
    readonly property var question: kcm.question
    readonly property bool asked: question.until !== undefined
    readonly property double until: question.until ?? 0
    readonly property bool going: question.back ?? false
    property real seconds: 15
    readonly property string how: page.t("If you do nothing it goes back as it was, by itself.", "Se non fai niente torna com'era, da solo.")
    // (a moment that comes and goes is not worth a jump of the page)
    visible: asked
    // what is changed little by little: the keyboard stays there, for there may be more to come
    readonly property bool stepwise: isStepwise(question.what)
    function isStepwise(what) {
        return what === "place" || what === "overscan";
    }
    // where the keyboard was, to go back there
    property Item asker
    implicitHeight: visible ? box.implicitHeight + 2 * Kirigami.Units.largeSpacing : 0

    readonly property var look: ask.page.look

    onUntilChanged: seconds = until > 0 ? Math.max(0, (until - Date.now()) / 1000) : 15
    onVisibleChanged: {
        if (visible) {
            seconds = 15;
            asker = Window.activeFocusItem;
            if (!isStepwise(kcm.question.what)) {
                Qt.callLater(takeFocus);
            }
            Accessible.announce(title.text + " " + how + (isStepwise(kcm.question.what) ? " " + page.t("Tab: to the answers. Esc: it goes back now.", "Tab: alle risposte. Esc: torna subito com'era.") : ""), Accessible.Assertive);
        } else {
            Qt.callLater(giveFocusBack);
        }
    }
    function takeFocus() {
        back.forceActiveFocus(Qt.TabFocusReason);
    }
    function giveFocusBack() {
        const now = Window.activeFocusItem;
        if (asker?.visible && (!now || !now.visible || now === page || now === Window.contentItem)) {
            asker.forceActiveFocus(Qt.OtherFocusReason);
        }
        asker = null;
    }
    Timer {
        running: ask.visible && ask.until > 0
        interval: 200
        repeat: true
        onTriggered: ask.seconds = Math.max(0, (ask.until - Date.now()) / 1000)
    }
    Shortcut { sequence: "Escape"; enabled: ask.asked && !ask.going; onActivated: kcm.takeBack() }
    Shortcut { sequence: "Tab"; enabled: ask.stepwise && !back.activeFocus && !keep.activeFocus; onActivated: ask.takeFocus() }

    // (the style shows neither where the keyboard is nor which is the one that keeps)
    component Answer: QQC2.Button {
        id: answer
        property bool strong
        Layout.minimumHeight: 36
        leftPadding: 16
        rightPadding: 16
        Keys.onReturnPressed: click()
        Keys.onEnterPressed: click()
        contentItem: QQC2.Label { text: answer.text; color: look.text; font.weight: answer.strong ? Font.DemiBold : Font.Normal; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
        background: Rectangle {
            radius: height / 2
            color: answer.hovered || answer.down || answer.visualFocus ? Qt.alpha(look.edge, look.dark ? 0.34 : 0.24) : look.controlColor
            border.color: answer.visualFocus ? look.edge : Qt.alpha(look.edge, 0.55)
            Rectangle {
                visible: answer.visualFocus
                anchors.fill: parent
                anchors.margins: -3
                radius: height / 2
                color: "transparent"
                border.width: 2
                border.color: Qt.alpha(look.text, 0.7)
            }
        }
    }

    Rectangle {
        id: box
        anchors.fill: parent
        anchors.topMargin: Kirigami.Units.largeSpacing
        anchors.bottomMargin: Kirigami.Units.largeSpacing
        anchors.leftMargin: ask.page.leftPadding
        anchors.rightMargin: Kirigami.Units.gridUnit * 1.5
        implicitHeight: inner.implicitHeight + 24
        radius: 12
        color: Qt.alpha(look.accent, look.dark ? 0.18 : 0.10)
        border.color: Qt.alpha(look.edge, 0.55)
        Accessible.role: Accessible.AlertMessage
        Accessible.name: title.text + " " + ask.how

        ColumnLayout {
            id: inner
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 12
            spacing: 10
            GridLayout {
                Layout.fillWidth: true
                columns: ask.width < Kirigami.Units.gridUnit * 26 ? 1 : 2
                columnSpacing: 14
                rowSpacing: 10
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    QQC2.Label {
                        id: title
                        Layout.fillWidth: true
                        text: ask.page.t("Can you see well like this?", "Si vede bene così?")
                        font.weight: Font.DemiBold
                        wrapMode: Text.Wrap
                    }
                    Hint {
                        color: look.text
                        text: ask.going || (ask.until > 0 && ask.seconds <= 0) ? ask.page.t("Going back as it was…", "Torna com'era…")
                            : ask.until > 0 ? ask.page.t("In %1 seconds it goes back as it was, by itself.", "Tra %1 secondi torna com'era, da solo.").arg(Math.ceil(ask.seconds))
                                            : ask.page.t("A moment…", "Un momento…")
                        Accessible.ignored: true
                    }
                }
                RowLayout {
                    spacing: 8
                    opacity: ask.going ? 0.5 : 1
                    Answer {
                        id: back
                        text: ask.page.t("No, go back", "No, torna com'era")
                        Accessible.description: ask.how
                        onClicked: kcm.takeBack()
                    }
                    Answer {
                        id: keep
                        strong: true
                        text: ask.page.t("Yes, keep it", "Sì, tieni")
                        opacity: enabled ? 1 : 0.5
                        // (what is asked about must be on the screens first)
                        enabled: ask.until > 0 && (ask.question.seen ?? false) && !ask.going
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
                Rectangle { width: parent.width * Math.min(1, ask.seconds / 15); height: parent.height; radius: 2; color: look.edge }
            }
        }
    }
}
