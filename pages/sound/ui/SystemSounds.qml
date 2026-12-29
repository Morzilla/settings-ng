/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The sounds of the system: whether there are any, which ones, and what they are like

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.private.volume

Card {
    id: card
    required property NgPage page
    readonly property var its: kcm.sounds

    // (themes come and go while one is on another page)
    onVisibleChanged: if (visible) its.refresh()

    SwitchRow {
        id: control
        ring: true
        title: true
        text: card.page.t("System sounds", "Suoni di sistema")
        hint: card.its.onLocked ? card.page.t("Set by who manages this computer", "Fissato da chi gestisce questo computer")
            : card.page.t("For notifications, errors, things plugged in. Music and videos have nothing to do with them.", "Per notifiche, errori, cose che colleghi. Musica e video non c'entrano.")
        on: card.its.on
        switchEnabled: !card.its.onLocked
        onToggled: on => { card.its.turn(on); settle(); }
    }
    Notice {
        visible: card.its.failed
        tint: card.page.look.bad
        text: card.page.t("It could not be saved: the file cannot be written. Nothing has changed.", "Non si è potuto salvare: il file non si può scrivere. Non è cambiato niente.")
    }
    Chips {
        visible: card.its.on && card.its.themes.length > 0
        page: card.page
        name: card.page.t("Which ones", "Quali")
        locked: card.its.themeLocked
        options: card.its.themes.map((theme, index) => ({ value: index, text: theme.id === "freedesktop" ? card.page.t("Plain", "Essenziali") : theme.name }))
        value: card.its.theme
        note: card.its.theme < 0 ? card.page.t("The ones chosen before are not installed any more: the plain ones are heard.", "Quelli scelti prima non sono più installati: si sentono quelli essenziali.") : ""
        onPicked: value => card.its.choose(value)
    }
    Hint {
        visible: card.its.on && card.its.themes.length === 0
        text: card.page.t("No sounds are installed: nothing is heard.", "Non ci sono suoni installati: non si sente niente.")
    }
    Repeater {
        model: PulseObjectFilterModel {
            filters: [ { role: "Name", value: "sink-input-by-media-role:event" } ]
            sourceModel: StreamRestoreModel {}
        }
        delegate: AppVolume {
            // (also with the sounds off: some programs have sounds of their own for this)
            required property var model
            page: card.page
            icon: "preferences-desktop-notification-bell"
            name: card.page.t("Notifications", "Notifiche")
            target: model.PulseObject
        }
    }
    RowLayout {
        visible: card.its.on && card.its.themes.length > 0
        spacing: 12
        QQC2.Button {
            icon.name: "media-playback-start-symbolic"
            text: card.page.t("Try it", "Prova")
            Accessible.name: card.page.t("Hear a system sound", "Fai sentire un suono di sistema")
            Keys.onReturnPressed: click()
            Keys.onEnterPressed: click()
            onClicked: card.its.tryIt()
        }
        Hint {
            visible: text.length > 0
            text: card.its.trial === "silent" ? card.page.t("It could not be played.", "Non si è potuto far sentire.")
                : card.its.trial === "late" ? card.page.t("The sound of the computer does not answer yet.", "L'audio del computer non risponde ancora.") : ""
        }
    }
}
