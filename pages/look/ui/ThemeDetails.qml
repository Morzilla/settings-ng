/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Before a theme is applied: what would change, what would be lost, and the panels, which stay unless one asks

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Rectangle {
    id: details
    required property var page
    required property var theme
    signal closed()

    function t(en, it) {
        return page.t(en, it);
    }
    function takeFocus() {
        (use.enabled ? use : leave).forceActiveFocus(Qt.TabFocusReason);
    }

    readonly property bool whole: theme.whole ?? false
    readonly property bool inUse: theme.id === kcm.theme
    readonly property var changes: theme.changes ?? []
    readonly property var missing: theme.missing ?? []

    Layout.fillWidth: true
    implicitHeight: inner.implicitHeight + 28
    radius: 12
    color: look.controlColor
    border.color: look.veil
    Accessible.role: Accessible.Grouping
    Accessible.name: theme.name ?? ""

    Look { id: look; around: details }
    Tones { id: tones; around: details.page }

    // (a yes to losing the panels is for this theme and this time)
    readonly property string themeId: theme.id ?? ""
    onThemeIdChanged: layout.checked = false
    onVisibleChanged: layout.checked = false

    ColumnLayout {
        id: inner
        anchors.fill: parent
        anchors.margins: 14
        spacing: 10
        ColumnLayout {
            spacing: 2
            QQC2.Label { Layout.fillWidth: true; text: details.theme.name ?? ""; textFormat: Text.PlainText; font.weight: Font.DemiBold; elide: Text.ElideRight }
            Hint {
                font: Kirigami.Theme.defaultFont
                text: !details.whole ? details.t("This theme is broken or incomplete: it has nothing to apply.", "Questo tema è rotto o incompleto: non ha niente da applicare.")
                    : details.changes.length > 0 ? details.t("What changes: %1.", "Cosa cambia: %1.").arg(details.page.listOf(details.changes))
                    : details.inUse ? details.t("It is the one in use.", "È quello che usi.") : details.t("Everything it sets is already so.", "Tutto quello che imposta è già così.")
            }
            Hint {
                visible: details.whole && !details.inUse && kcm.accentSource !== "theme"
                text: details.t("The accent colour you chose stays.", "Il colore principale che hai scelto resta.")
            }
            Hint {
                visible: details.whole && kcm.mode === "auto"
                text: details.t("It stops following day and night.", "Smette di seguire il giorno e la notte.")
            }
        }
        Notice {
            visible: details.theme.leavesNg ?? false
            icon: "dialog-information-symbolic"
            tint: tones.edge
            text: details.t("You are using Breeze NG: with this theme its glass, its lights and its window frames go away. “Undo” brings them back as they were, with your settings.",
                            "Stai usando Breeze NG: con questo tema il vetro, le luci e le sue cornici spariscono. «Annulla» li riporta com'erano, con le tue impostazioni.")
        }
        Notice {
            visible: details.whole && details.missing.length > 0
            text: details.t("Not installed: %1. That part may stay as it is or look wrong.", "Non installati: %1. Quella parte può restare com'è o vedersi male.").arg(details.page.listOf(details.missing))
        }
        QQC2.CheckBox {
            id: layout
            visible: details.whole && (details.theme.layout ?? false)
            Layout.fillWidth: true
            text: details.t("Replace my panels with the theme's", "Sostituisci i miei pannelli con quelli del tema")
        }
        Notice {
            visible: layout.visible && layout.checked
            tint: look.bad
            text: details.t("Your panels, with their widgets, and what is on the desktop are deleted for good: “Undo” does not bring them back.",
                            "I tuoi pannelli, con i loro widget, e quello che c'è sulla scrivania vengono eliminati per sempre: «Annulla» non li riporta.")
                  + (kcm.manyActivities ? details.t(" Nor the wallpapers of your other activities.", " E nemmeno gli sfondi delle altre attività.") : "")
        }
        RowLayout {
            Layout.alignment: Qt.AlignRight
            spacing: 8
            QQC2.Button { id: leave; flat: true; text: details.t("Close", "Chiudi"); onClicked: details.closed() }
            MainButton {
                id: use
                around: details.page
                visible: details.whole
                enabled: visible && kcm.busy.length === 0
                text: details.inUse ? details.t("Apply it again", "Applicalo di nuovo") : details.t("Use this theme", "Usa questo tema")
                onClicked: kcm.applyTheme(details.theme.id, layout.checked)
            }
        }
    }
    Keys.onEscapePressed: closed()
}
