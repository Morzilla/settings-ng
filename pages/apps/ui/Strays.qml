/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The types that open with another app than the one of the card, and why

import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

ColumnLayout {
    id: strays
    required property var panel
    property var others: []
    spacing: 6
    Repeater {
        model: strays.others.length
        delegate: RowLayout {
            id: stray
            required property int index
            readonly property var other: strays.others[index] ?? {}
            readonly property string kinds: strays.panel.page.listOf(other.labels ?? [], 5)
            readonly property bool many: (other.labels ?? []).length > 1
            function t(en, it) {
                return strays.panel.t(en, it);
            }
            spacing: 10
            Kirigami.Icon { implicitWidth: 22; implicitHeight: 22; source: stray.other.icon ?? ""; fallback: "application-x-executable" }
            Hint {
                font: Kirigami.Theme.defaultFont
                text: (stray.many ? stray.t("%1 open with %2", "%1 si aprono con %2") : stray.t("%1 opens with %2", "%1 si apre con %2")).arg(stray.kinds).arg(stray.other.name)
                      + (stray.other.able ? "." : stray.other.fixed ? stray.t(": who manages this computer wants it so.", ": lo vuole chi gestisce questo computer.") : stray.t(", because %1 cannot.", ", perché %1 non può.").arg(strays.panel.appName))
            }
        }
    }
}
