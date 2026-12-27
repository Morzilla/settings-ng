/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// "For those who need more": the keys of the volume, the messages on the screen, the cards that are switched off

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.kitemmodels as KItemModels
import org.kde.plasma.private.volume

Card {
    id: card
    required property var page
    // (Plasma's own settings of the sound, those of KDE's page)
    required property var config
    property bool open

    component Title: QQC2.Label { Layout.fillWidth: true; Layout.topMargin: 4; font.weight: Font.DemiBold; wrapMode: Text.Wrap }

    ModuleManager { id: modules }
    VolumeFeedback { id: feedback }

    spacing: 14

    Fold {
        page: card.page
        title: true
        text: card.page.t("For those who need more", "Per chi ha bisogno di altro")
        hint: card.page.t("The volume keys, the messages on the screen, sound cards that are off", "I tasti del volume, gli avvisi sullo schermo, le schede audio spente")
        open: card.open
        onToggledOpen: open => card.open = open
    }

    Later {
        shown: card.open
        sourceComponent: ColumnLayout {
            spacing: 14

            Title { visible: off.count > 0; text: card.page.t("Sound cards that are off", "Schede audio spente") }
            Repeater {
                id: off
                model: KItemModels.KSortFilterProxyModel {
                    sourceModel: card.page.cards
                    filterRowCallback: (row, parent) => {
                        const its = sourceModel.data(sourceModel.index(row, 0), sourceModel.KItemModels.KRoleNames.role("PulseObject"));
                        const now = its?.profiles[its.activeProfileIndex];
                        // (some have another name and give nothing all the same)
                        return now !== undefined && (now.name === "off" || now.sinkCount === 0 && now.sourceCount === 0);
                    }
                }
                delegate: Pick {
                    required property var model
                    readonly property var its: model.PulseObject
                    page: card.page
                    stacked: card.page.width < Kirigami.Units.gridUnit * 36
                    name: its?.properties["device.description"] || its?.name || ""
                    options: (its?.profiles ?? []).map((profile, index) => ({ value: index, text: profile.description, there: profile.availability === Profile.Available })).filter(one => one.there || one.value === its.activeProfileIndex)
                    value: its?.activeProfileIndex ?? -1
                    onPicked: value => its.activeProfileIndex = value
                }
            }

            Title { text: card.page.t("The volume keys", "I tasti del volume") }
            RowLayout {
                spacing: 12
                QQC2.Label { Layout.fillWidth: true; text: card.page.t("How much each press changes", "Quanto cambia a ogni pressione"); wrapMode: Text.Wrap }
                QQC2.SpinBox {
                    from: 1
                    to: 100
                    editable: true
                    enabled: !card.config.isVolumeStepImmutable
                    value: card.config.volumeStep
                    textFromValue: value => value + "%"
                    valueFromText: text => parseInt(text) || card.config.volumeStep
                    Accessible.name: card.page.t("How much each press of the volume keys changes, per cent", "Quanto cambia a ogni pressione dei tasti del volume, per cento")
                    onValueModified: { card.config.volumeStep = value; card.config.save(); }
                }
            }
            SwitchRow {
                ring: true
                text: card.page.t("Make a sound when the volume changes", "Fai un suono quando cambia il volume")
                hint: card.page.t("So one hears how loud it is.", "Così si sente quanto è forte.")
                on: card.config.audioFeedback
                switchEnabled: feedback.valid && !card.config.isAudioFeedbackImmutable
                onToggled: on => { card.config.audioFeedback = on; card.config.save(); }
            }

            Title { text: card.page.t("Show a message on the screen", "Mostra un avviso sullo schermo") }
            Repeater {
                model: [
                    ["volumeOsd", "isVolumeOsdImmutable", card.page.t("When the volume changes", "Quando cambia il volume")],
                    ["microphoneSensitivityOsd", "isMicrophoneSensitivityOsdImmutable", card.page.t("When the microphone hears more or less", "Quando il microfono sente di più o di meno")],
                    ["muteOsd", "isMuteOsdImmutable", card.page.t("When something is muted, or heard again", "Quando si silenzia, o si fa sentire di nuovo")],
                    ["pushToTalkOsd", "isPushToTalkOsdImmutable", card.page.t("While a key is held to talk", "Mentre si tiene premuto un tasto per parlare")],
                    ["mutedMicrophoneReminderOsd", "isMutedMicrophoneReminderOsdImmutable", card.page.t("When an app listens and the microphone is off", "Quando un'app ascolta e il microfono è spento")],
                    ["defaultOutputDeviceOsd", "isDefaultOutputDeviceOsdImmutable", card.page.t("When the sound goes somewhere else", "Quando l'audio passa a un'altra uscita")],
                ]
                delegate: SwitchRow {
                    required property var modelData
                    ring: true
                    text: modelData[2]
                    on: card.config[modelData[0]]
                    switchEnabled: !card.config[modelData[1]]
                    onToggled: on => { card.config[modelData[0]] = on; card.config.save(); }
                }
            }

            // (only where the sound is in the hands of PulseAudio: PipeWire has neither)
            Title { visible: modules.settingsSupported; text: card.page.t("Several outputs", "Più uscite") }
            SwitchRow {
                ring: true
                visible: modules.settingsSupported
                text: card.page.t("An output that plays on all of them together", "Un'uscita che suona su tutte insieme")
                hint: modules.configModuleLoaded ? "" : card.page.t("It needs the PulseAudio module %1.", "Serve il modulo di PulseAudio %1.").arg(modules.configModuleName)
                on: modules.combineSinks
                switchEnabled: modules.configModuleLoaded
                onToggled: on => modules.combineSinks = on
            }
            SwitchRow {
                ring: true
                visible: modules.settingsSupported
                text: card.page.t("Move all that plays to an output just plugged in", "Sposta quello che suona su un'uscita appena collegata")
                hint: modules.configModuleLoaded ? "" : card.page.t("It needs the PulseAudio module %1.", "Serve il modulo di PulseAudio %1.").arg(modules.configModuleName)
                on: modules.switchOnConnect
                switchEnabled: modules.configModuleLoaded
                onToggled: on => modules.switchOnConnect = on
            }
        }
    }
}
