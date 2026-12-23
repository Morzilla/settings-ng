/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Which pages stay on the home: the pinned ones come first, the others follow by how much they are opened

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Kirigami.Dialog {
    id: sheet
    required property var page
    required property var words
    property Item opener
    readonly property var pinned: kcm.topPages.pinned
    property string failure

    // (placed when it opens: a row that jumped to the top at the click would leave another one under the pointer)
    property var order: []
    readonly property var shown: {
        const asked = words.plain(search.text).split(/\s+/).filter(word => word.length > 0);
        return order.filter(one => {
            const all = words.plain(one.name + " " + one.category);
            return asked.every(word => all.includes(word));
        });
    }
    // back to the link that opened it
    onClosed: opener?.forceActiveFocus(Qt.PopupFocusReason)
    onAboutToShow: {
        failure = "";
        search.text = "";
        const first = kcm.topPages.pages.map(one => one.id);
        const rank = one => {
            const at = first.indexOf(one.id);
            return at < 0 ? first.length : at;
        };
        order = [...kcm.pages].sort((a, b) => rank(a) - rank(b) || a.category.localeCompare(b.category) || a.name.localeCompare(b.name));
    }
    onOpened: search.forceActiveFocus()

    title: page.t("Pages kept here: %1 of 6", "Pagine tenute qui: %1 su 6").arg(pinned.length)
    preferredWidth: Kirigami.Units.gridUnit * 26
    preferredHeight: Kirigami.Units.gridUnit * 28
    padding: 0
    standardButtons: Kirigami.Dialog.NoButton
    showCloseButton: true
    // glass as the rest of the home: the page is just seen through it, too faint to come in the way of the words
    background: Kirigami.ShadowedRectangle {
        color: sheet.page.paint.sheet
        radius: 20
        border.width: 1
        border.color: sheet.page.paint.edge
        shadow.size: 30
        shadow.yOffset: 6
        shadow.color: Qt.rgba(0, 0, 0, 0.35)
    }

    ColumnLayout {
        spacing: 0
        ColumnLayout {
            Layout.fillWidth: true
            Layout.margins: Kirigami.Units.largeSpacing * 1.5
            spacing: Kirigami.Units.largeSpacing
            QQC2.Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                font: sheet.page.paint.small
                color: sheet.failure === "write" || sheet.failure === "unknown" ? sheet.page.paint.bad : sheet.page.paint.soft
                text: sheet.failure === "write" || sheet.failure === "unknown" ? sheet.page.t("It could not be saved: nothing was changed.", "Non è stato possibile salvare: non è cambiato niente.")
                    : kcm.topPages.full ? sheet.page.t("There are six: to keep another one, take one away.", "Sono già sei: per tenerne un'altra, togline una.")
                    : sheet.page.t("The ones you choose are always there; the free places go to the pages you open most.", "Quelle che scegli ci sono sempre; i posti liberi vanno alle pagine che apri di più.")
            }
            Kirigami.SearchField { id: search; Layout.fillWidth: true; focusSequences: []; placeholderText: sheet.page.t("Find a page", "Trova una pagina"); Accessible.name: placeholderText; Keys.onDownPressed: list.forceActiveFocus(Qt.TabFocusReason) }
        }
        QQC2.ScrollView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredHeight: Kirigami.Units.gridUnit * 20
            QQC2.ScrollBar.horizontal.policy: QQC2.ScrollBar.AlwaysOff
            ListView {
                id: list
                model: sheet.shown
                clip: true
                keyNavigationEnabled: true
                activeFocusOnTab: true
                currentIndex: 0
                reuseItems: true
                delegate: QQC2.CheckDelegate {
                    id: one
                    required property var modelData
                    required property int index
                    readonly property bool kept: sheet.pinned.includes(modelData.id)
                    width: ListView.view.width
                    checked: kept
                    enabled: kept || !kcm.topPages.full
                    text: modelData.name
                    Accessible.name: modelData.name
                    Accessible.description: modelData.category
                    Keys.onReturnPressed: click()
                    Keys.onEnterPressed: click()
                    onClicked: {
                        sheet.failure = kcm.topPages.pin(modelData.id, !kept);
                        checked = Qt.binding(() => kept);
                    }
                    // (the style's own mark of it is hardly seen here)
                    FocusRing { shown: one.activeFocus; around: 10; gap: -6 }
                    contentItem: RowLayout {
                        spacing: 10
                        HomeTile { size: 26; icon: sheet.words.glyphOf(one.modelData); tint: one.modelData.tint; opacity: one.enabled ? 1 : 0.5 }
                        QQC2.Label { Layout.fillWidth: true; text: one.modelData.name; textFormat: Text.PlainText; elide: Text.ElideRight }
                        QQC2.Label { Layout.maximumWidth: one.width * 0.4; text: one.modelData.category; textFormat: Text.PlainText; font: sheet.page.paint.small; color: sheet.page.paint.soft; elide: Text.ElideRight }
                    }
                }
                Kirigami.PlaceholderMessage {
                    anchors.centerIn: parent
                    width: parent.width - 40
                    visible: list.count === 0
                    text: sheet.page.t("No page with this name", "Nessuna pagina con questo nome")
                }
            }
        }
    }
}
