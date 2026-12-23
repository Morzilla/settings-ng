/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// A day from noon to noon, with its night in the middle, the hours when it begins and ends, and where it is now

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Item {
    id: strip
    required property var page
    readonly property var night: kcm.night
    // from midnight to noon: the parts of a day are counted from noon here
    function fromNoon(part) {
        return ((part ?? 0) + 0.5) % 1;
    }
    readonly property real from: fromNoon(night.from)
    readonly property real dark: fromNoon(night.dark)
    readonly property real to: fromNoon(night.to)
    readonly property real light: fromNoon(night.light)
    readonly property real length: ((to - from) + 1) % 1
    readonly property real middle: (from + length / 2) % 1

    readonly property color dayColour: page.look.dark ? "#5b8fc4" : "#a9d0ee"
    readonly property color duskColour: page.look.dark ? "#d98a55" : "#f0a56c"
    readonly property color nightColour: page.look.dark ? "#1d2150" : "#343a78"

    // the sky as a ring of colours: at each point the one between its two neighbours
    readonly property var marks: {
        const half = (a, b) => (a + (((b - a) + 1) % 1) / 2) % 1;
        return [{ at: from, c: dayColour }, { at: half(from, dark), c: duskColour }, { at: dark, c: nightColour },
                { at: to, c: nightColour }, { at: half(to, light), c: duskColour }, { at: light, c: dayColour }].sort((a, b) => a.at - b.at);
    }
    readonly property color edge: {
        const last = marks[5], first = marks[0];
        const gap = first.at + 1 - last.at;
        return gap <= 0 ? first.c : Kirigami.ColorUtils.linearInterpolation(last.c, first.c, (1 - last.at) / gap);
    }

    Layout.fillWidth: true
    implicitHeight: sky.height + 6 + hours.height
    Accessible.role: Accessible.Graphic
    Accessible.name: page.t("Night from %1 to %2", "Notte dalle %1 alle %2").arg(night.evening ?? "").arg(night.morning ?? "")

    Rectangle {
        id: sky
        width: parent.width
        height: 46
        radius: 12
        border.color: strip.page.look.veil
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0; color: strip.edge }
            GradientStop { position: strip.marks[0].at; color: strip.marks[0].c }
            GradientStop { position: strip.marks[1].at; color: strip.marks[1].c }
            GradientStop { position: strip.marks[2].at; color: strip.marks[2].c }
            GradientStop { position: strip.marks[3].at; color: strip.marks[3].c }
            GradientStop { position: strip.marks[4].at; color: strip.marks[4].c }
            GradientStop { position: strip.marks[5].at; color: strip.marks[5].c }
            GradientStop { position: 1; color: strip.edge }
        }
        // (always the same few stars, where it is night)
        Repeater {
            model: [[0.06, 0.3, 2], [0.17, 0.7, 1.5], [0.29, 0.24, 1.5], [0.38, 0.6, 2], [0.62, 0.3, 1.5], [0.7, 0.72, 2], [0.83, 0.34, 2], [0.94, 0.66, 1.5]]
            Rectangle {
                required property var modelData
                readonly property real inside: (((strip.to - strip.dark) + 1) % 1)
                visible: inside > 0.12
                x: ((strip.dark + inside * modelData[0]) % 1) * sky.width
                y: modelData[1] * sky.height
                width: modelData[2]
                height: width
                radius: width / 2
                color: Qt.rgba(1, 1, 1, 0.75)
            }
        }
        Kirigami.Icon {
            visible: strip.length > 0.1
            x: strip.middle * sky.width - width / 2
            anchors.verticalCenter: parent.verticalCenter
            width: 20
            height: 20
            source: "weather-clear-night-symbolic"
            isMask: true
            color: "#ffe2ad"
        }
        Kirigami.Icon {
            readonly property real place: (strip.middle + 0.5) % 1
            visible: strip.length < 0.9
            // (noon is at both ends: it goes where there is more room)
            x: Math.max(14, Math.min(sky.width - width - 14, (place < 0.06 || place > 0.94 ? (strip.from > 1 - strip.to ? strip.from / 2 : (strip.to + 1) / 2) : place) * sky.width - width / 2))
            anchors.verticalCenter: parent.verticalCenter
            width: 20
            height: 20
            source: "weather-clear-symbolic"
            isMask: true
            color: strip.page.look.dark ? "#fff3cf" : "#8a5a00"
        }
        // now
        Rectangle {
            // (on whole pixels: it is thin; white with a dark edge is seen on the day and on the night)
            x: Math.round(Math.max(4, Math.min(sky.width - 7, strip.fromNoon(strip.night.now) * sky.width - width / 2)))
            y: -3
            width: 3
            height: sky.height + 6
            radius: 1.5
            color: "white"
            Rectangle { z: -1; anchors.fill: parent; anchors.margins: -1; radius: 2.5; color: Qt.rgba(0.08, 0.06, 0.2, strip.page.look.dark ? 0.5 : 0.7) }
        }
    }
    // (the two hours of the night have their place; the others are there where there is room)
    Item {
        id: hours
        readonly property real gap: 8
        // (a very short night, or day: the two go one beside the other)
        readonly property real crowd: Math.max(0, (evening.width + morning.width) / 2 + gap - Math.abs(strip.to - strip.from) * width) / 2
        readonly property int way: strip.to > strip.from ? 1 : -1
        function at(part, item, aside) {
            return Math.round(Math.max(0, Math.min(width - item.width, part * width - item.width / 2 + aside)));
        }
        function free(x, item, others) {
            return others.every(other => !other.visible || x + item.width + gap <= other.x || x >= other.x + other.width + gap);
        }
        anchors.top: sky.bottom
        anchors.topMargin: 6
        width: parent.width
        height: now.implicitHeight
        Hint { id: evening; color: strip.page.look.text; Accessible.ignored: true; text: strip.night.evening ?? ""; x: hours.at(strip.from, evening, -hours.way * hours.crowd) }
        Hint { id: morning; color: strip.page.look.text; Accessible.ignored: true; text: strip.night.morning ?? ""; x: hours.at(strip.to, morning, hours.way * hours.crowd) }
        QQC2.Label {
            id: now
            readonly property real place: hours.at(strip.fromNoon(strip.night.now), now, 0)
            // (over one of the two, it moves to the nearest side where it can be read)
            readonly property var spot: [place, evening.x - width - hours.gap, evening.x + evening.width + hours.gap, morning.x - width - hours.gap, morning.x + morning.width + hours.gap]
                .filter(x => x >= 0 && x + width <= hours.width && hours.free(x, now, [evening, morning]))
                .sort((a, b) => Math.abs(a - place) - Math.abs(b - place))[0]
            visible: spot !== undefined
            x: spot ?? 0
            text: strip.page.t("now", "adesso")
            color: strip.page.look.text
            font.pointSize: Kirigami.Theme.smallFont.pointSize
            font.weight: Font.DemiBold
        }
        Repeater {
            model: [12, 0, 12]
            Hint {
                id: usual
                required property int modelData
                required property int index
                width: implicitWidth
                wrapMode: Text.NoWrap
                x: hours.at(index / 2, usual, 0)
                visible: hours.free(x, usual, [evening, morning, now])
                text: new Date(2026, 0, 1, modelData, 0).toLocaleTimeString(Qt.locale(), Locale.ShortFormat)
                Accessible.ignored: true
            }
        }
    }
}
