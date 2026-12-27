/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// What is on, at a glance, each with a way to turn it off. It comes and goes a moment later than the click, for a second
// click by mistake not to land on something else.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Card {
    id: strip
    required property var page
    // (what is on trial has its own question)
    readonly property var now: kcm.on.filter(what => what !== kcm.question.what)
    property var shown: now
    visible: shown.length > 0
    title: ""
    Accessible.name: heading.text

    Component.onCompleted: shown = now
    // (only when they change: the list itself is made anew at every look at the desktop)
    readonly property string names: now.join()
    onNamesChanged: later.restart()
    Timer {
        id: later
        interval: 600
        onTriggered: {
            // (the keyboard stays among the ones that are left, or goes to the switch of the last one)
            let at = -1;
            for (let i = 0; i < pills.count; ++i) {
                at = pills.itemAt(i).activeFocus ? i : at;
            }
            const last = at >= 0 ? strip.shown[at] : "";
            const view = strip.page.flickable;
            // (at the end of the page it moves by itself, when this becomes smaller)
            const from = view.contentY;
            const before = strip.visible ? strip.height + strip.parent.spacing : 0;
            strip.shown = strip.now;
            if (at >= 0) {
                const heir = pills.itemAt(Math.min(at, pills.count - 1)) ?? strip.page.rows[last];
                heir?.takeFocus();
            }
            Qt.callLater(() => {
                // (further down the page nothing moves)
                const by = (strip.visible ? strip.implicitHeight + strip.parent.spacing : 0) - before;
                // (nor at the top, for who has just used something here: the strip is found above)
                if (at < 0 && by !== 0 && (strip.page.used || from > Math.max(1, before))) {
                    view.contentY = Math.max(0, from + by);
                }
            });
        }
    }

    readonly property var look: strip.page.look

    RowLayout {
        Layout.fillWidth: true
        spacing: 12
        QQC2.Label {
            id: heading
            Layout.alignment: Qt.AlignTop
            Layout.topMargin: 8
            text: strip.page.t("On now", "Attivo ora")
            font.weight: Font.DemiBold
        }
        Flow {
            Layout.fillWidth: true
            spacing: 8
            Repeater {
                id: pills
                model: strip.shown.length
                delegate: QQC2.AbstractButton {
                    id: pill
                    required property int index
                    readonly property string what: strip.shown[index] ?? ""
                    // (nothing to press: only to be known)
                    readonly property bool fixed: kcm.cannot[what === "still" ? "animations" : what] === "locked"
                    function takeFocus() {
                        forceActiveFocus(Qt.TabFocusReason);
                    }
                    text: strip.page.nameOf(what)
                    leftPadding: 12
                    rightPadding: 10
                    topPadding: 7
                    bottomPadding: 7
                    implicitHeight: Math.max(36, contentItem.implicitHeight + 14)
                    hoverEnabled: true
                    Accessible.role: fixed ? Accessible.StaticText : Accessible.Button
                    Accessible.name: fixed ? text + ". " + strip.page.why("locked") : strip.page.t("Turn off: %1", "Spegni: %1").arg(text)
                    QQC2.ToolTip.text: Accessible.name
                    QQC2.ToolTip.visible: hovered
                    QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
                    Keys.onReturnPressed: click()
                    Keys.onEnterPressed: click()
                    onClicked: {
                        if (!fixed) {
                            strip.page.used = true;
                            kcm.turn(what, false);
                        }
                    }
                    background: Rectangle {
                        radius: height / 2
                        color: Qt.alpha(look.edge, (look.dark ? 0.26 : 0.16) + ((pill.hovered || pill.down) && !pill.fixed ? 0.1 : 0))
                        border.width: pill.visualFocus ? 2 : 1
                        border.color: pill.visualFocus ? Qt.alpha(look.text, 0.8) : Qt.alpha(look.edge, 0.5)
                    }
                    contentItem: RowLayout {
                        spacing: 8
                        // (the glyph of its row, which may have a longer name)
                        Kirigami.Icon { implicitWidth: 18; implicitHeight: 18; source: Qt.resolvedUrl("glyphs/" + (strip.page.glyphs[pill.what] ?? "more") + ".svg"); isMask: true; color: look.text }
                        QQC2.Label { text: pill.text; color: look.text }
                        Kirigami.Icon { implicitWidth: 16; implicitHeight: 16; source: pill.fixed ? "object-locked-symbolic" : "window-close-symbolic"; isMask: true; color: look.text }
                    }
                }
            }
        }
    }
}
