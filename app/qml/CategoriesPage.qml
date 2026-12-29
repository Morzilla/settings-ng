/*
   SPDX-FileCopyrightText: 2017 Marco Martin <mart@kde.org>

   SPDX-License-Identifier: LGPL-2.0-only
*/

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.systemsettings

Kirigami.ScrollablePage {
    id: mainColumn
    readonly property bool searchMode: searchField.text.length > 0

    // Settings NG: the categories are rows with a coloured icon; only the open one shows its pages, indented under it
    // (mock-up of 2026-12-21). The open one is the current page's, or the one last clicked.
    property string openSection: ""
    readonly property var ngCategories: ({
        "Rete e connessioni": ["#3f8fd9", "network-wireless-symbolic"], "Network & Connections": ["#3f8fd9", "network-wireless-symbolic"],
        "Schermo e luce": ["#6a5ad8", "video-display-symbolic"], "Display & Light": ["#6a5ad8", "video-display-symbolic"],
        "Suono": ["#d9772f", "audio-volume-high-symbolic"], "Sound": ["#d9772f", "audio-volume-high-symbolic"],
        "Aspetto": ["#c2509a", "preferences-desktop-theme-global-symbolic"], "Appearance": ["#c2509a", "preferences-desktop-theme-global-symbolic"],
        "Finestre e desktop": ["#4a55c9", "window-symbolic"], "Windows & Desktop": ["#4a55c9", "window-symbolic"],
        "Dispositivi": ["#7085b0", "input-keyboard-symbolic"], "Devices": ["#7085b0", "input-keyboard-symbolic"],
        "App e file": ["#2f9e6a", "view-app-grid-symbolic"], "Apps & Files": ["#2f9e6a", "view-app-grid-symbolic"],
        "Privacy e sicurezza": ["#b04848", "security-high-symbolic"], "Privacy & Security": ["#b04848", "security-high-symbolic"],
        "Sistema": ["#8583a8", "preferences-system-symbolic"], "System": ["#8583a8", "preferences-system-symbolic"]
    })
    function isNgCategory(section) {
        return ngCategories[section] !== undefined;
    }
    // opens a category: its first page comes up
    function openCategory(section) {
        openSection = section;
        for (let i = 0; i < categoryView.count; ++i) {
            const item = categoryView.itemAtIndex(i);
            if (item && item.ListView.section === section) {
                systemsettings.loadModule(categoryView.model.index(i, 0));
                return;
            }
        }
    }

    Kirigami.Theme.colorSet: Kirigami.Theme.View
    Kirigami.Theme.inherit: false

    header: Kirigami.AbstractApplicationHeader {
        id: pageHeader

        // TODO Plasma 6.6 align size to grid
        height: Math.round((sizeHelper.implicitHeight + Kirigami.Units.smallSpacing * 2) * systemsettings.devicePixelRatio) / systemsettings.devicePixelRatio

        // Not visible; just to get its size so we can match this custom header
        // with the height of a standard header
        QQC2.ToolButton {
            id: sizeHelper
            visible: false
            icon.name: "go-previous"
        }

        contentItem: RowLayout {
            id: rowLayout
            // FIXME: left and right anchors shouldn't be needed here, but if
            // they're removed, the layout doesn't span the full width
            anchors.fill: parent
            spacing: Kirigami.Units.smallSpacing

            Keys.onDownPressed: event => {
                categoryView.currentIndex = 0;
                event.accepted = false; // Pass to KeyNavigation.down
            }

            // Settings NG: back to the page shown before (as a browser's back; Alt+Left too)
            QQC2.ToolButton {
                visible: systemsettings.canGoBack
                icon.name: LayoutMirroring.enabled ? "go-next" : "go-previous"
                display: QQC2.AbstractButton.IconOnly
                text: Qt.locale().name.startsWith("it") ? "Indietro" : "Back"
                onClicked: systemsettings.goBack()
                QQC2.ToolTip.text: text
                QQC2.ToolTip.visible: hovered
                QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
                Shortcut {
                    sequences: [StandardKey.Back]
                    onActivated: systemsettings.goBack()
                }
            }

            Kirigami.SearchField {
                id: searchField

                focus: !Kirigami.InputMethod.willShowOnActive
                Layout.fillWidth: true
                onTextChanged: {
                    systemsettings.searchModel.filterRegExp = text;
                }

                KeyNavigation.right: hamburgerMenuButton

                KeyNavigation.down: categoryView

                KeyNavigation.backtab: KeyNavigation.left
                KeyNavigation.tab: KeyNavigation.right

                Keys.onDownPressed: event => rowLayout.Keys.downPressed(event)
                onActiveFocusChanged: {
                    if (activeFocus) {
                        systemsettings.giveFocus();
                    }
                }
            }

            HamburgerMenuButton {
                id: hamburgerMenuButton

                KeyNavigation.left: searchField

                KeyNavigation.down: categoryView

                KeyNavigation.backtab: KeyNavigation.left
                KeyNavigation.tab: KeyNavigation.down

                Keys.onDownPressed: event => rowLayout.Keys.downPressed(event)
            }
        }
    }

    // We don't want it to go into default property and be reparented to a
    // ScrollView, otherwise after clearing search term the scrollbar would
    // appear and shift the fading out placeholder to the left.
    property Item __placeholder: Loader {
        parent: mainColumn
        anchors.centerIn: parent
        width: parent.width - (Kirigami.Units.gridUnit * 4)
        opacity: categoryView.count === 0 ? 1 : 0
        active: opacity > 0
        visible: active
        Behavior on opacity {
            NumberAnimation {
                duration: Kirigami.Units.longDuration
                easing.type: Easing.InOutQuad
            }
        }
        sourceComponent: Kirigami.PlaceholderMessage {
            width: parent.width
            icon.name: "edit-none"
            text: i18nc("A search yielded no results", "No items matching your search")
        }
    }

    Binding {
        target: categoryView
        property: "currentIndex"
        value: mainColumn.searchMode
            ? systemsettings.activeSearchRow
            : systemsettings.activeCategoryRow
    }

    ListView {
        id: categoryView

        model: mainColumn.searchMode ? systemsettings.searchModel : systemsettings.categoryModel

        activeFocusOnTab: true
        keyNavigationWraps: true
        Accessible.role: Accessible.List

        KeyNavigation.up: searchField
        KeyNavigation.backtab: hamburgerMenuButton
        Keys.onUpPressed: event => {
            if (categoryView.currentIndex === 0) {
                categoryView.currentIndex = -1;
            }
            event.accepted = false; // Pass to KeyNavigation.up
        }
        Keys.onTabPressed: {
            systemsettings.focusNext();
        }

        // (every page's delegate is made, also those of closed categories, so that a category can find its first page)
        cacheBuffer: 100000

        section {
            property: "categoryDisplayRole"
            delegate: QQC2.ItemDelegate {
                id: sectionRow

                required property string section
                readonly property var ng: mainColumn.ngCategories[section]
                readonly property bool open: mainColumn.searchMode || mainColumn.openSection === section

                width: ListView.view.width
                // (the home's own section, the root one, has no row)
                // (not through "visible" alone: the list keeps rows of sections aside and shows them again by itself when it
                // needs one, over the binding)
                readonly property bool shown: ng !== undefined
                visible: shown
                onVisibleChanged: if (visible && !shown) visible = Qt.binding(() => shown)
                height: shown ? implicitHeight : 0
                opacity: shown ? 1 : 0
                topPadding: Kirigami.Units.smallSpacing + 1
                bottomPadding: Kirigami.Units.smallSpacing + 1
                hoverEnabled: !mainColumn.searchMode
                enabled: shown && !mainColumn.searchMode
                onClicked: mainColumn.openSection === section ? mainColumn.openSection = "" : mainColumn.openCategory(section)
                Accessible.name: section
                contentItem: RowLayout {
                    spacing: Kirigami.Units.largeSpacing
                    Rectangle {
                        implicitWidth: Kirigami.Units.iconSizes.smallMedium + 6
                        implicitHeight: implicitWidth
                        radius: 7
                        color: sectionRow.ng ? sectionRow.ng[0] : "transparent"
                        Kirigami.Icon {
                            anchors.centerIn: parent
                            width: Kirigami.Units.iconSizes.small
                            height: width
                            source: sectionRow.ng ? sectionRow.ng[1] : ""
                            isMask: true
                            color: "white"
                        }
                    }
                    QQC2.Label {
                        Layout.fillWidth: true
                        text: sectionRow.section
                        font.weight: sectionRow.open ? Font.DemiBold : Font.Normal
                        elide: Text.ElideRight
                    }
                    Kirigami.Icon {
                        visible: !mainColumn.searchMode
                        implicitWidth: Kirigami.Units.iconSizes.small
                        implicitHeight: implicitWidth
                        source: sectionRow.open ? "go-down-symbolic" : (LayoutMirroring.enabled ? "go-previous-symbolic" : "go-next-symbolic")
                        opacity: 0.6
                    }
                }
            }
        }

        // (the row is inside, under the words that some of them have above: where its style wants it, and as high)
        delegate: FocusScope {
            id: place

            required property int index
            required property var model
            required property bool isCategory
            required property int depth
            required property bool isKCM
            required property string iconName
            required property bool showDefaultIndicator
            required property QtObject auxiliaryAction

            // Settings NG: the pages for those who want more come last in their category, under a word that says so
            // (the count: what comes before a row changes with the devices, that come and go)
            readonly property bool advanced: Boolean(model.advanced)
            readonly property bool firstAdvanced: categoryView.count > 0 && !mainColumn.searchMode && advanced && categoryView.model.startsAdvanced(index)

            // Settings NG: a page of a closed category takes no room; the pages of the open one are indented
            readonly property string section: ListView.section
            readonly property bool ngShown: mainColumn.searchMode || !mainColumn.isNgCategory(section) || section === mainColumn.openSection
            readonly property bool highlighted: ListView.isCurrentItem
            width: ListView.view?.width ?? 0
            visible: ngShown
            height: ngShown ? delegate.y + delegate.implicitHeight : 0
            onHighlightedChanged: if (highlighted && !mainColumn.searchMode) mainColumn.openSection = section
            Component.onCompleted: if (highlighted && !mainColumn.searchMode) mainColumn.openSection = section

            onFocusChanged: {
                if (isCategory && mainColumn.searchMode) {
                    return;
                }
                if (focus) {
                    categoryView.positionViewAtIndex(index, ListView.Contain);
                }
            }

            QQC2.Label {
                id: heading
                visible: place.firstAdvanced
                x: Kirigami.Units.largeSpacing + Kirigami.Units.gridUnit * 1.4 + Kirigami.Units.smallSpacing
                width: parent.width - x - Kirigami.Units.largeSpacing
                topPadding: Kirigami.Units.largeSpacing
                bottomPadding: Kirigami.Units.smallSpacing
                text: Qt.locale().name.startsWith("it") ? "Avanzate" : "Advanced"
                font: Kirigami.Theme.smallFont
                opacity: 0.8
                elide: Text.ElideRight
                Accessible.role: Accessible.Heading
                Accessible.name: text
            }

            CategoryItem {
                id: delegate

                y: place.firstAdvanced ? heading.implicitHeight : 0
                width: place.width
                height: implicitHeight
                focus: true
                showDefaultIndicator: place.showDefaultIndicator
                auxiliaryAction: place.auxiliaryAction
                advanced: place.advanced

                text: place.model.display
                icon.name: place.iconName

                showArrow: {
                    if (!place.isCategory) {
                        return false;
                    }
                    const modelIndex = categoryView.model.index(place.index, 0)
                    return categoryView.model.rowCount(modelIndex) > 1
                }
                // Only indent subcategory icons in the search view
                leadingPadding: (place.depth > 1 && searchField.text.length > 0) ? (( place.depth - 1 ) * Kirigami.Units.iconSizes.smallMedium) + Kirigami.Units.largeSpacing
                              : mainColumn.isNgCategory(place.section) && !mainColumn.searchMode ? Kirigami.Units.gridUnit * 1.4 : 0

                hoverEnabled: !place.isCategory || !mainColumn.searchMode
                enabled: !place.isCategory || !mainColumn.searchMode

                highlighted: place.highlighted

                // Settings NG: the page is likely to be the next one (not while passing over the rows)
                Timer {
                    interval: 70
                    running: place.ngShown && delegate.enabled && (delegate.hovered || delegate.activeFocus)
                    onTriggered: systemsettings.prepare(categoryView.model.index(place.index, 0))
                }

                onClicked: {
                    if (!enabled) { return; }
                    if (place.isKCM || mainColumn.searchMode || systemsettings.activeCategoryRow !== place.index) {
                        systemsettings.loadModule(categoryView.model.index(place.index, 0));
                    }
                    if (!mainColumn.searchMode && root.pageStack.depth > 1) {
                        root.pageStack.currentIndex = 1;
                    }
                }
                Keys.onEnterPressed: clicked();
                Keys.onReturnPressed: clicked();

                Keys.onLeftPressed: {
                    if (LayoutMirroring.enabled) {
                        clicked();
                    }
                }
                Keys.onRightPressed: {
                    if (!LayoutMirroring.enabled) {
                        clicked();
                    }
                }
            }
        }
    }
}
