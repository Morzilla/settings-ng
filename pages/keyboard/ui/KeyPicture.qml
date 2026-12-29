/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The keys of a layout with what they write, from its true keymap. The keys that write nothing are there, blank, so that
// one finds one's way. What takes the right Alt is in the accent's colour; an accent that waits for a letter is in a box.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

ColumnLayout {
    id: picture
    required property NgPage page
    property string code
    property string variant
    property string name
    // the keys held down now, by their numbers
    property var pressed: []

    // (what the special keys take away is not drawn: they are the signs one can write now)
    readonly property string options: kcm.options
    readonly property var rows: code.length > 0 ? (options, kcm.keys(code, variant)) : []
    // (American keyboards have no key between Shift and Z, and one more at the end of the row above)
    readonly property bool american: rows.length === 4 && rows[1].length === 13
    // where each row begins and how wide its last key is, in keys: a keyboard is 15 wide
    readonly property var starts: [0, 1.5, 1.75, american ? 2.25 : 1.25]
    readonly property var all: {
        const list = [];
        rows.forEach((row, y) => {
            let x = starts[y];
            if (x > 0) {
                list.push({ x: 0, y: y, w: x, key: null });
            }
            row.forEach((key, i) => {
                const w = american && y === 1 && i === 12 ? 1.5 : 1;
                list.push({ x: x, y: y, w: w, key: key });
                x += w;
            });
            if (x < 15) {
                list.push({ x: x, y: y, w: 15 - x, key: null });
            }
        });
        return list;
    }
    readonly property bool third: rows.some(row => row.some(key => key.altGr.text.length > 0))
    readonly property bool waiting: rows.some(row => row.some(key => key.plain.waits || key.shift.waits || key.altGr.waits))

    readonly property real unit: Math.min(46, board.width / 15)
    // (two signs one above the other need this much; where the keys are narrow, the signs are smaller)
    readonly property real high: Math.max(38, Math.min(40, unit * 0.94))
    readonly property real letter: Math.min(high, unit * 1.06)
    readonly property real margin: (board.width - unit * 15) / 2

    // all that a key writes, each sign with what is held down for it
    function signsOf(key) {
        const shift = page.t("Shift", "Maiusc");
        return [[key.plain, ""], [key.shift, shift + ": "], [key.altGr, "AltGr: "], [key.altGrShift, "AltGr + " + shift + ": "]]
            .filter(one => one[0].text.length > 0).map(one => one[1] + one[0].text);
    }

    visible: rows.length > 0
    spacing: 8

    Item {
        id: board
        Layout.fillWidth: true
        implicitHeight: picture.high * 4
        Accessible.role: Accessible.Graphic
        Accessible.name: picture.page.t("The keys of %1", "I tasti di %1").arg(picture.name)
        Accessible.description: picture.rows.map(row => row.map(key => picture.signsOf(key).join(" ")).filter(signs => signs.length > 0).join(", ")).join("; ")
        Repeater {
            model: picture.all.length
            delegate: Rectangle {
                id: cap
                required property int index
                readonly property var place: picture.all[index] ?? { x: 0, y: 0, w: 1, key: null }
                readonly property var key: place.key
                readonly property bool held: !!key && picture.pressed.includes(key.code)
                // a letter and its capital: one sign is enough
                readonly property bool letter: !!key && key.shift.text.length > 0 && key.plain.text.toLocaleUpperCase() === key.shift.text && key.plain.text !== key.shift.text
                                               && !key.plain.waits
                readonly property bool alone: letter || (!!key && (key.shift.text.length === 0 || key.shift.text === key.plain.text))

                x: picture.margin + place.x * picture.unit + 1.5
                y: place.y * picture.high + 1.5
                width: place.w * picture.unit - 3
                height: picture.high - 3
                radius: 6
                color: held ? Qt.alpha(tones.edge, tones.dark ? 0.55 : 0.40) : key ? tones.controlColor : "transparent"
                border.color: held ? tones.edge : key ? tones.veil : Qt.alpha(tones.veil, tones.veil.a * 0.7)

                component Sign: QQC2.Label {
                    id: sign
                    property var its
                    property bool small
                    text: its?.text ?? ""
                    textFormat: Text.PlainText
                    font.pixelSize: Math.round(picture.letter * (small ? 0.33 : 0.38))
                    // (the letters of other scripts are taller: the box keeps its place)
                    height: Math.round(picture.high * 0.42)
                    verticalAlignment: Text.AlignVCenter
                    color: tones.text
                    Accessible.ignored: true
                    Rectangle {
                        visible: sign.its?.waits ?? false
                        anchors.centerIn: parent
                        width: Math.max(12, sign.implicitWidth + 5)
                        height: parent.height
                        radius: 3
                        color: "transparent"
                        border.color: Qt.alpha(sign.color, 0.45)
                    }
                }
                Sign {
                    its: cap.letter ? cap.key.shift : cap.key?.plain
                    x: 6
                    y: cap.alone ? 3 : cap.height - height - 2
                }
                Sign {
                    visible: !cap.alone
                    its: cap.key?.shift
                    x: 6
                    y: 2
                }
                Sign {
                    its: cap.key?.altGr
                    small: true
                    color: tones.edge
                    x: cap.width - width - 5
                    y: cap.height - height - 2
                }
                // (the fourth sign is said, not drawn: four on a key are too many to read)
                HoverHandler { id: over; enabled: !!cap.key }
                QQC2.ToolTip.visible: over.hovered && QQC2.ToolTip.text.length > 0
                QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
                QQC2.ToolTip.text: key ? picture.signsOf(key).join("   ") : ""
            }
        }
    }
    Flow {
        visible: picture.third || picture.waiting
        Layout.fillWidth: true
        Layout.leftMargin: picture.margin
        spacing: 16
        component Key: Row {
            id: legend
            property alias text: words.text
            property bool boxed
            spacing: 7
            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: 11
                height: 11
                radius: legend.boxed ? 3 : 6
                color: legend.boxed ? "transparent" : tones.edge
                border.color: legend.boxed ? Qt.alpha(tones.text, 0.55) : tones.edge
            }
            Hint { id: words; anchors.verticalCenter: parent.verticalCenter; wrapMode: Text.NoWrap }
        }
        Key { visible: picture.third; text: picture.page.t("With the right Alt (AltGr)", "Con Alt destro (AltGr)") }
        Key { visible: picture.waiting; boxed: true; text: picture.page.t("Waits for a letter to put it on", "Aspetta la lettera su cui andare") }
    }
    readonly property var tones: picture.page.look
}
