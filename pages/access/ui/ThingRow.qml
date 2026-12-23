/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// One thing of the page to turn on or off: its switch, why it cannot be if so, the question while it is on trial, and
// (only while it is on, if "open" is not said otherwise) what there is to set about it.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

ColumnLayout {
    id: thing
    default property alias more: slot.data
    required property var page
    required property string what
    property alias text: row.text
    property alias tint: row.tint
    property string hint
    property string glyph
    property bool open: on
    // why it does not work is said below, not in place of the hint
    property bool explained
    readonly property bool on: kcm.values[what] ?? false
    readonly property string barred: kcm.cannot[what] ?? ""
    readonly property bool asked: kcm.question.what === what
    // only one thing at a time is on trial
    readonly property bool waits: !on && page.tried.includes(what) && !asked && (kcm.question.what ?? "").length > 0

    function takeFocus() {
        row.takeFocus();
    }
    Component.onCompleted: page.rows[what] = thing
    // (the question goes away with the button that answered it)
    onAskedChanged: {
        if (!asked && ask.holdsFocus) {
            takeFocus();
        }
    }

    Layout.fillWidth: true
    spacing: 10

    SwitchRow {
        id: row
        icon: thing.glyph.length > 0 ? Qt.resolvedUrl("glyphs/" + thing.glyph + ".svg") : ""
        hint: thing.barred.length > 0 && !thing.explained ? thing.page.why(thing.barred)
            : thing.waits ? thing.page.t("First answer the one on trial", "Prima rispondi alla prova in corso") : thing.hint
        hintColor: thing.page.look.hint
        on: thing.on
        roomy: true
        ring: true
        // (what is on can always be turned off, unless it is fixed)
        switchEnabled: (thing.on && thing.barred !== "locked") || (thing.barred.length === 0 && !thing.waits)
        busy: kcm.busy.includes(thing.what)
        onToggled: on => {
            thing.page.used = true;
            kcm.turn(thing.what, on);
        }
        Connections {
            target: kcm
            function onSettle() { row.settle(); }
        }
    }
    Ask {
        id: ask
        page: thing.page
        what: thing.what
        visible: thing.asked
    }
    Notice {
        readonly property string why: kcm.trouble.what === thing.what ? kcm.trouble.why : ""
        visible: why.length > 0
        // (nothing went wrong: nobody answered)
        icon: why === "time" ? "chronometer-symbolic" : "dialog-warning-symbolic"
        tint: why === "time" ? thing.page.look.accent : thing.page.look.warning
        text: thing.page.wentWrong(why)
        QQC2.Button {
            text: thing.page.t("All right", "Va bene")
            onClicked: {
                const keyboard = visualFocus;
                kcm.dismiss();
                if (keyboard) {
                    thing.takeFocus();
                }
            }
        }
    }
    ColumnLayout {
        id: slot
        visible: children.length > 0 && thing.open && thing.barred !== "locked" && thing.barred !== "missing"
        Layout.fillWidth: true
        // (under the name, not under the glyph: unless there is little room)
        Layout.leftMargin: thing.page.narrow ? 0 : 50
        spacing: 10
    }
}
