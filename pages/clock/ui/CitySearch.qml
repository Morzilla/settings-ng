/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The city whose hour the computer has, and a search for another one, with the hour there is there

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

ColumnLayout {
    id: panel
    required property NgPage page
    property bool can
    // (one for each hour of the United States, or of Canada, without asking for more)
    readonly property int few: 8
    property int shown: few
    // the one that was chosen: another place may have the same hour
    property string chosen
    // what was looked for when it was chosen
    property string sought
    // one that was pressed and changes nothing, since its hour is the computer's already
    property string told
    readonly property string text: field.text.trim()
    // (looked for by its hour, "UTC+1", a city may come or go when the clocks change)
    // (not while the keyboard is in the list: the row one is about to choose would become another)
    readonly property var found: text.length > 0 ? (hours, kcm.find(text)) : []
    property int hours: 0

    Connections {
        target: kcm
        function onMinuteChanged() {
            if (!panel.inList()) {
                ++panel.hours;
            }
        }
    }
    function inList() {
        for (let i = 0; i < list.count; ++i) {
            if (list.itemAt(i)?.activeFocus) {
                return true;
            }
        }
        return false;
    }

    function t(en, it) {
        return page.t(en, it);
    }

    // The city is changed: the list has done its work. Whether the keyboard was in it, for the page to say where it goes
    function done() {
        if (text !== sought) {
            return false;
        }
        const inside = field.activeFocus || inList();
        field.clear();
        return inside;
    }
    function takeFocus() {
        field.forceActiveFocus(Qt.TabFocusReason);
    }
    // from the list one goes back to go on writing
    function goBack() {
        takeFocus();
        field.cursorPosition = field.length;
    }

    Layout.fillWidth: true
    spacing: 8

    Tones { id: look; around: panel.page }

    Kirigami.SearchField {
        id: field
        focusSequences: [] // (Ctrl+F belongs to the sidebar's search; an empty focusSequence leaves it)
        placeholderTextColor: look.hint
        Layout.fillWidth: true
        placeholderText: panel.t("Another city or country: London, Japan, California…", "Un'altra città o un paese: Londra, Giappone, California…")
        Accessible.name: panel.t("Look for the city you are in", "Cerca la città in cui sei")
        onTextChanged: {
            panel.shown = panel.few;
            panel.told = "";
        }
        onActiveFocusChanged: if (activeFocus) selectAll()
        // (to the first one, and not chosen at once: one sees which it is)
        Keys.onReturnPressed: list.itemAt(0)?.takeFocus()
        Keys.onEnterPressed: list.itemAt(0)?.takeFocus()
        Keys.onEscapePressed: event => {
            event.accepted = text.length > 0;
            clear();
        }
        Keys.onDownPressed: list.itemAt(0)?.takeFocus()
    }
    Hint {
        visible: panel.text.length > 0 && panel.found.length === 0
        font: Kirigami.Theme.defaultFont
        text: panel.t("Nothing with this name. Try a larger city nearby, or the country.", "Niente con questo nome. Prova una città più grande lì vicino, o il paese.")
        Accessible.role: Accessible.AlertMessage
    }
    Repeater {
        id: list
        model: Math.min(panel.shown, panel.found.length)
        delegate: QQC2.AbstractButton {
            id: one
            required property int index
            readonly property var its: panel.found[index] ?? {}
            readonly property bool here: its.id === kcm.place.id
            readonly property string key: (its.name ?? "") + (its.country ?? "")
            readonly property bool going: kcm.busy === "zone" && kcm.wanted === its.id && panel.chosen === key
            readonly property var hour: (kcm.minute, kcm.place, kcm.hourIn(its.id ?? ""))
            function takeFocus() {
                forceActiveFocus(Qt.TabFocusReason);
            }
            Layout.fillWidth: true
            padding: 8
            leftPadding: 12
            rightPadding: 12
            hoverEnabled: true
            text: its.name ?? ""
            Accessible.name: [text, its.country, hour.time].filter(part => part).join(", ")
            Accessible.description: here ? panel.t("The hour of this computer", "L'ora di questo computer") : away.text
            Keys.onReturnPressed: click()
            Keys.onEnterPressed: click()
            Keys.onEscapePressed: panel.goBack()
            Keys.onDownPressed: list.itemAt(index + 1)?.takeFocus()
            Keys.onUpPressed: index > 0 ? list.itemAt(index - 1).takeFocus() : panel.goBack()
            // (not disabled while it cannot be chosen: the hour there is worth reading all the same)
            onClicked: {
                panel.told = here ? key : "";
                if (panel.can && !here) {
                    panel.chosen = key;
                    panel.sought = panel.text;
                    kcm.setZone(its.id);
                }
            }

            background: Rectangle {
                radius: 10
                color: one.here ? Qt.alpha(look.edge, look.dark ? 0.22 : 0.14) : panel.can && (one.hovered || one.down) ? Qt.alpha(look.dark ? "white" : look.accent, look.dark ? 0.13 : 0.09) : look.controlColor
                border.color: one.here ? look.edge : look.veil
                Rectangle {
                    visible: one.visualFocus
                    anchors.fill: parent
                    anchors.margins: -3
                    radius: parent.radius + 3
                    color: "transparent"
                    border.color: Qt.alpha(look.text, 0.7)
                }
            }
            contentItem: RowLayout {
                spacing: 12
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0
                    QQC2.Label { Layout.fillWidth: true; text: one.text; textFormat: Text.PlainText; elide: Text.ElideRight; font.weight: one.here ? Font.DemiBold : Font.Normal }
                    Hint {
                        visible: text.length > 0
                        text: [one.its.country, one.its.like ? panel.t("the hour of %1", "l'ora di %1").arg(one.its.like) : ""].filter(part => part).join(" · ")
                    }
                    Hint {
                        visible: one.here && panel.told === one.key
                        Layout.topMargin: 4
                        color: look.text
                        text: one.its.like ? panel.t("It has the same time as %1: there is nothing to change.", "Ha la stessa ora di %1: non c'è niente da cambiare.").arg(one.its.like)
                                           : panel.t("It is the city of this computer already: there is nothing to change.", "È già la città di questo computer: non c'è niente da cambiare.")
                        Accessible.role: Accessible.AlertMessage
                    }
                }
                QQC2.BusyIndicator { visible: one.going; implicitWidth: 22; implicitHeight: 22 }
                ColumnLayout {
                    Layout.fillWidth: false
                    spacing: 0
                    QQC2.Label { Layout.alignment: Qt.AlignRight; text: one.hour.time ?? ""; font.weight: Font.DemiBold; font.features: { "tnum": 1 } }
                    Hint { id: away; Layout.fillWidth: false; Layout.alignment: Qt.AlignRight; wrapMode: Text.NoWrap; text: one.here ? (one.its.like ? panel.t("your hour already", "è già la tua ora") : panel.t("you are here", "sei qui")) : panel.page.awayWords(one.hour) }
                }
            }
        }
    }
    Kirigami.LinkButton {
        visible: panel.found.length > panel.shown
        activeFocusOnTab: true
        text: panel.t("Show more (%1)", "Mostra altre (%1)").arg(panel.found.length - panel.shown)
        onClicked: {
            const next = panel.shown;
            panel.shown += 12;
            if (visualFocus) {
                Qt.callLater(() => list.itemAt(next)?.takeFocus());
            }
        }
    }
}
