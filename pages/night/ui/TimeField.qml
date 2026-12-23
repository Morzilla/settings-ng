/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// An hour of the day, typed as one likes ("7", "7.30", "0730"); the arrows move it by five minutes. It is taken with
// Enter or by going elsewhere, and Escape puts back the one there was. One that is too close to the other waits for it:
// if the other changes too, the two are taken together.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

QQC2.TextField {
    id: field
    required property var page
    required property bool evening
    // the field of the other hour
    property Item other
    // the hour that is set
    required property string value
    // see NgNight::setHour
    property string problem
    property bool typing
    readonly property bool wrong: problem === "unclear" || problem === "close"

    function reset() {
        typing = false;
        problem = "";
        text = value;
    }
    function take() {
        soon.stop();
        if (!typing) {
            return;
        }
        const waiting = other.problem === "close" ? other.text : "";
        problem = kcm.setHour(evening, text, waiting);
        if (!wrong) {
            // (taken, or impossible to write: either way it says the hour that is in use)
            typing = false;
            text = value;
        }
        if (waiting && kcm.hourIs(!evening, waiting)) {
            other.reset();
        }
    }
    function move(minutes) {
        text = kcm.shifted(evening, text, minutes);
        typing = true;
        problem = "";
        soon.restart();
    }

    Layout.preferredWidth: Math.max(96, contentWidth + leftPadding + rightPadding + 16)
    horizontalAlignment: Text.AlignHCenter
    selectByMouse: true
    // (a light scheme's own colours for these are too close to each other)
    selectionColor: Qt.alpha(page.look.accent, 0.3)
    selectedTextColor: page.look.text
    inputMethodHints: Qt.ImhTime
    Accessible.name: evening ? page.t("Evening, from", "Sera, dalle") : page.t("Morning, to", "Mattina, alle")
    Accessible.description: problem.length > 0 ? page.t("This hour was not taken", "Questa ora non è stata presa") : ""

    readonly property string error: kcm.error
    onErrorChanged: if (error !== "write" && problem === "write") problem = ""

    Component.onCompleted: text = value
    onValueChanged: if (!typing) text = value
    onTextEdited: {
        typing = true;
        problem = "";
        soon.stop();
    }
    onEditingFinished: take()
    // (gone with the page: what was typed is taken, if it is an hour. The other one too, before this is forgotten: two
    // hours too close for one alone may be right together)
    onVisibleChanged: if (!visible) {
        take();
        other.take();
        reset();
    }
    onActiveFocusChanged: if (activeFocus) selectAll()
    Keys.onUpPressed: move(5)
    Keys.onDownPressed: move(-5)
    Keys.onEscapePressed: event => {
        event.accepted = typing;
        soon.stop();
        reset();
    }
    Rectangle {
        visible: field.wrong
        anchors.fill: parent
        radius: field.background?.radius ?? height / 2
        color: "transparent"
        border.width: 2
        border.color: field.page.look.bad
    }
    // (a key held down writes once, at the end)
    Timer { id: soon; interval: 500; onTriggered: field.take() }
}
