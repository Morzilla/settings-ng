/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A page of Settings NG's own: its margins, its colours, its texts in Italian or English

import QtQuick
import org.kde.kirigami as Kirigami
import org.kde.kcmutils as KCM

KCM.SimpleKCM {
    id: page

    // The one of the whole page, for everything on it: what is made for this page (pages/common) says just "look", and finds
    // this one, the page being around it. One for each card, row and line of text was a quarter of the time a page took
    readonly property Look look: Tones { around: page }
    readonly property bool italian: Qt.locale().name.startsWith("it")
    function t(en, it) {
        return italian ? it : en;
    }

    topPadding: Kirigami.Units.gridUnit
    leftPadding: Kirigami.Units.gridUnit * 1.5
    // (the scroll bar comes and goes inside this margin: the cards keep their width, and what is under the pointer its place)
    rightPadding: Math.max(Kirigami.Units.smallSpacing, Kirigami.Units.gridUnit * 1.5 - (width - (flickable?.width ?? width)))

    // only what the keyboard goes to is brought into view: for a page where that would move what is being clicked
    property bool followsKeyboardOnly: false
    // (what has the focus went elsewhere on the page by itself, or the page has changed around it)
    function showFocused() {
        follow.restart();
    }
    // the keyboard never goes where one cannot see (nor out of sight of what it is in, if that says "shownWhole")
    readonly property Item focused: Window.activeFocusItem
    onFocusedChanged: follow.restart()
    Timer {
        id: follow
        // (what has just been opened takes a moment to be laid out)
        interval: 50
        onTriggered: {
            // (what does not say how it took the focus is a link, which a click does not give it)
            if (page.followsKeyboardOnly && page.focused?.focusReason !== undefined
                && ![Qt.TabFocusReason, Qt.BacktabFocusReason, Qt.ShortcutFocusReason].includes(page.focused.focusReason)) {
                return;
            }
            const ground = page.flickable?.contentItem;
            const margin = Kirigami.Units.gridUnit * 1.5;
            let inside = page.focused;
            let shown = page.focused;
            while (inside && inside !== ground) {
                if (inside.shownWhole === true && inside.height + margin * 2 <= page.flickable.height) {
                    shown = inside;
                }
                inside = inside.parent;
            }
            if (!inside || page.focused === ground || page.focused.height > page.flickable.height) {
                return;
            }
            const top = shown.mapToItem(ground, 0, 0).y - margin;
            const bottom = top + shown.height + margin * 2;
            const view = page.flickable;
            const last = Math.max(0, view.contentHeight + view.bottomMargin - view.height);
            if (top < view.contentY) {
                view.contentY = Math.max(0, top);
            } else if (bottom > view.contentY + view.height) {
                view.contentY = Math.min(last, bottom - view.height);
            }
        }
    }
}
