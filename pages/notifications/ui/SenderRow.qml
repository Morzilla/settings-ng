/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Who can send notifications: its icon and name, one switch for whether they show up on the screen. The row opens to the rest.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Item {
    id: row
    required property var page
    // see NgNotifications::senders
    property var its: ({})
    property bool open
    signal opened(bool open)

    readonly property var now: kcm.behaviours[its.id] ?? ({})
    readonly property var locked: now.locked ?? []
    readonly property string fixed: page.t("Set by who manages this computer", "Fissato da chi gestisce questo computer")
    readonly property string name: its.other ? page.t("All the others", "Tutte le altre") : its.name ?? ""
    readonly property bool shown: now.popups === true
    // what is out of the ordinary
    readonly property string state: !shown ? (now.history ? page.t("Only in the list", "Solo nell'elenco") : page.t("Never seen", "Non si vedono mai"))
        : [now.dnd ? page.t("also in do not disturb", "anche in Non disturbare") : "", now.history ? "" : page.t("not kept in the list", "non restano nell'elenco")].filter(part => part.length > 0).join(", ")
    readonly property string hint: {
        const first = its.other ? page.t("The ones that do not say who they are", "Quelle che non dicono chi sono") : "";
        const all = [first, state].filter(part => part.length > 0).join(" · ");
        return all.charAt(0).toUpperCase() + all.slice(1);
    }

    Layout.fillWidth: true
    // (nothing above: what was clicked stays under the pointer)
    Layout.bottomMargin: open ? 6 : 0
    implicitWidth: all.implicitWidth
    implicitHeight: all.implicitHeight

    readonly property var look: row.page.look

    // (what belongs to the open one)
    Rectangle {
        visible: row.open
        anchors.fill: parent
        anchors.leftMargin: -8
        anchors.rightMargin: -8
        anchors.topMargin: -2
        radius: 10
        color: look.dark ? Qt.rgba(1, 1, 1, 0.05) : Qt.rgba(1, 1, 1, 0.30)
        border.color: look.veil
    }

    ColumnLayout {
        id: all
        anchors.fill: parent
        spacing: 0
        RowLayout {
            Layout.fillWidth: true
            spacing: 12
            QQC2.AbstractButton {
                id: head
                Layout.fillWidth: true
                implicitHeight: Math.max(46, words.implicitHeight + 12)
                leftPadding: 8
                rightPadding: 8
                // (its icon in line with the titles of the cards)
                Layout.leftMargin: -8
                hoverEnabled: true
                text: row.name
                Accessible.role: Accessible.Button
                Accessible.name: row.name
                Accessible.description: [row.hint, row.open ? row.page.t("open", "aperta") : row.page.t("closed", "chiusa")].filter(part => part.length > 0).join(", ")
                Keys.onReturnPressed: click()
                Keys.onEnterPressed: click()
                onClicked: row.opened(!row.open)
                background: Rectangle {
                    radius: 10
                    color: head.hovered || head.down ? Qt.alpha(look.dark ? "white" : look.accent, look.dark ? 0.08 : 0.08) : "transparent"
                    border.width: head.visualFocus ? 2 : 0
                    border.color: Qt.alpha(look.text, 0.7)
                }
                contentItem: RowLayout {
                    spacing: 12
                    Kirigami.Icon {
                        implicitWidth: 30
                        implicitHeight: 30
                        source: row.its.icon || "application-x-executable"
                        fallback: "application-x-executable"
                        opacity: row.shown ? 1 : 0.55
                    }
                    ColumnLayout {
                        id: words
                        Layout.fillWidth: true
                        spacing: 0
                        QQC2.Label {
                            Layout.fillWidth: true
                            text: row.name
                            textFormat: Text.PlainText
                            elide: Text.ElideRight
                            maximumLineCount: 1
                            color: look.text
                            QQC2.ToolTip.text: text
                            QQC2.ToolTip.visible: truncated && head.hovered
                            QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
                        }
                        Hint { visible: text.length > 0; text: row.hint; wrapMode: Text.NoWrap; elide: Text.ElideRight }
                    }
                    Kirigami.Icon {
                        implicitWidth: 16
                        implicitHeight: 16
                        source: row.open ? "arrow-up-symbolic" : "arrow-down-symbolic"
                        isMask: true
                        color: look.hint
                        opacity: head.hovered || head.visualFocus || row.open ? 1 : 0.55
                    }
                }
            }
            QQC2.Switch {
                id: control
                checked: row.shown
                enabled: !row.locked.includes("popups")
                Accessible.name: row.page.t("%1: show up on the screen", "%1: compaiono sullo schermo").arg(row.name)
                Accessible.description: enabled ? "" : row.fixed
                QQC2.ToolTip.text: row.fixed
                QQC2.ToolTip.visible: hovered && !enabled
                // (it goes back if it could not be written)
                onToggled: {
                    kcm.setOf(row.its.id, "popups", checked);
                    checked = Qt.binding(() => row.shown);
                }
                Rectangle {
                    visible: control.visualFocus
                    anchors.fill: parent
                    anchors.margins: -4
                    radius: height / 2
                    color: "transparent"
                    border.width: 2
                    border.color: Qt.alpha(look.text, 0.7)
                }
            }
        }

        Wrong { page: row.page; at: row.its.id ?? "" }

        ColumnLayout {
            visible: row.open
            Layout.fillWidth: true
            Layout.leftMargin: 42
            Layout.topMargin: 6
            Layout.bottomMargin: 10
            spacing: 12
            Hint { visible: row.locked.length > 0; text: row.fixed }
            component Detail: SwitchRow {
                property string what
                ring: true
                on: row.now[what] === true
                switchEnabled: !row.locked.includes(what)
                spoken: row.name + ": " + text
                onToggled: on => { kcm.setOf(row.its.id, what, on); settle(); }
            }
            Detail {
                what: "history"
                text: row.page.t("Keep them in the list", "Conservale nell'elenco")
                hint: row.page.t("To find them again later, in the panel.", "Per ritrovarle dopo, nel pannello.")
            }
            Detail {
                what: "dnd"
                // (what does not show up does not in do not disturb either)
                on: row.shown && row.now.dnd === true
                switchEnabled: row.shown && !row.locked.includes("dnd")
                text: row.page.t("Show them in do not disturb too", "Mostrale anche in Non disturbare")
                hint: row.shown ? row.page.t("For who must always reach you.", "Per chi deve trovarti sempre.") : row.page.t("First let them show up.", "Prima lasciale comparire.")
            }
            Detail {
                what: "badges"
                visible: String(row.its.id).startsWith("app/") && !row.its.other && !row.its.system
                on: kcm.settings.badges === true && row.now.badges === true
                switchEnabled: kcm.settings.badges === true && !row.locked.includes("badges")
                text: row.page.t("A number on its icon", "Un numero sulla sua icona")
                hint: kcm.settings.badges === true ? row.page.t("How many you have not seen, in the bar with the open programs.", "Quante non ne hai viste, nella barra dei programmi aperti.")
                                                   : row.page.t("Off for all the apps, in “Advanced notifications”.", "Spento per tutte le app, in «Notifiche avanzate».")
            }
            LinkRow {
                visible: (row.its.events ?? "").length > 0
                steady: true
                hint: row.page.t("One kind at a time, with its sound:", "Un tipo alla volta, con il suo suono:")
                text: row.page.t("Kinds and sounds", "Tipi e suoni")
                spoken: row.name + ": " + text
                onClicked: kcm.openAdvanced(row.its.id)
            }
        }
    }
}
