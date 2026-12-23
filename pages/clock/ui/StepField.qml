/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A date or an hour, typed as one likes; the arrows and the two buttons move it by one. Until it is touched it goes on
// with the clock.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

ColumnLayout {
    id: field
    required property NgPage page
    property string name
    property string less
    property string more
    property bool wrong
    // a change is on its way: it can be read, and the keyboard stays where it is
    property bool held
    // what the clock says
    property string follows
    // from a text and how many to another text
    property var moved
    property bool touched
    // empty: as the clock
    readonly property string typed: touched ? input.text : ""
    readonly property bool holds: input.activeFocus
    signal accepted()

    function reset() {
        touched = false;
        input.text = follows;
    }
    function move(by) {
        if (held) {
            return;
        }
        shift(by);
    }
    // from outside, when it goes with something else
    function shift(by) {
        input.text = moved(input.text, by);
        touched = true;
    }
    function takeFocus() {
        input.forceActiveFocus(Qt.TabFocusReason);
    }
    onFollowsChanged: if (!touched) input.text = follows

    spacing: 4
    QQC2.Label { text: field.name; color: field.page.look.hint }
    RowLayout {
        spacing: 4
        component Step: QQC2.Button {
            property int by
            implicitWidth: 36
            implicitHeight: 36
            // (the arrows in the field do the same: one stop less for who goes by keyboard)
            focusPolicy: Qt.NoFocus
            autoRepeat: true
            enabled: !field.held
            onClicked: field.move(by)
        }
        Step { by: -1; icon.name: "list-remove-symbolic"; Accessible.name: field.less }
        QQC2.TextField {
            id: input
            Layout.preferredWidth: Math.max(112, Math.ceil(widest.advanceWidth) + leftPadding + rightPadding + 12)
            Layout.minimumHeight: 36
            horizontalAlignment: Text.AlignHCenter
            selectByMouse: true
            readOnly: field.held
            selectionColor: Qt.alpha(field.page.look.accent, 0.3)
            selectedTextColor: field.page.look.text
            Accessible.name: field.name
            Accessible.description: field.wrong ? field.page.t("This cannot be", "Così non può essere") : field.page.t("The up and down arrows change it by one", "Le frecce su e giù lo cambiano di uno")
            Component.onCompleted: text = field.follows
            onTextEdited: field.touched = text.length > 0
            onActiveFocusChanged: if (activeFocus) selectAll()
            // (left empty: as the clock)
            onEditingFinished: if (!field.touched) text = field.follows
            Keys.onUpPressed: field.move(1)
            Keys.onDownPressed: field.move(-1)
            Keys.onReturnPressed: field.accepted()
            Keys.onEnterPressed: field.accepted()
            Keys.onEscapePressed: event => {
                event.accepted = field.touched && !field.held;
                if (!event.accepted) {
                    return;
                }
                field.reset();
                selectAll();
            }
            TextMetrics { id: widest; font: input.font; text: field.follows.replace(/\d/g, "8") }
            Rectangle {
                visible: field.wrong
                anchors.fill: parent
                radius: input.background?.radius ?? height / 2
                color: "transparent"
                border.width: 2
                border.color: field.page.look.bad
            }
        }
        Step { by: 1; icon.name: "list-add-symbolic"; Accessible.name: field.more }
    }
}
