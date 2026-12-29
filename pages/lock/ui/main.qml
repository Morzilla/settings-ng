/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Settings NG, Screen lock: when it locks and when it wants the password, what comes of it for who leaves the computer, the
// keys to lock it at once, its picture. What is chosen acts at once; opening the page changes nothing. The picture, the
// clock and the keys are chosen on KDE's own page, one click away.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

NgPage {
    id: root

    readonly property var set: kcm.settings
    readonly property var out: kcm.outcome
    readonly property var locked: set.locked ?? []
    // a password is asked at all, sooner or later
    readonly property bool asks: set.password === true && !kcm.noPassword
    readonly property bool alone: set.after > 0
    readonly property color red: "#b04848"

    // a length of time in full: "1 minuto e 30 secondi"
    function lengthOf(seconds) {
        const h = Math.floor(seconds / 3600), m = Math.floor(seconds % 3600 / 60), s = seconds % 60;
        const parts = [];
        if (h > 0) {
            parts.push(h === 1 ? t("1 hour", "1 ora") : t("%1 hours", "%1 ore").arg(h));
        }
        if (m > 0) {
            parts.push(m === 1 ? t("1 minute", "1 minuto") : t("%1 minutes", "%1 minuti").arg(m));
        }
        if (s > 0 || parts.length === 0) {
            parts.push(s === 1 ? t("1 second", "1 secondo") : t("%1 seconds", "%1 secondi").arg(s));
        }
        return parts.length > 1 ? parts.slice(0, -1).join(", ") + t(" and ", " e ") + parts[parts.length - 1] : parts[0];
    }
    // the same, for a chip
    function shortOf(seconds) {
        const h = Math.floor(seconds / 3600), m = Math.floor(seconds % 3600 / 60), s = seconds % 60;
        return [h > 0 ? h + " h" : "", m > 0 ? m + " min" : "", s > 0 ? s + " s" : ""].filter(part => part.length > 0).join(" ");
    }
    // the short list, plus a value set elsewhere. That one stays while the page is open: it can be put back, and the row
    // does not change under the pointer
    readonly property var usual: [60, 120, 300, 600, 900, 1800]
    readonly property var usualGrace: [5, 30, 60, 300, 900]
    property int foreign
    property int foreignGrace
    property bool foreignSelf
    function meet() {
        const graceNow = set.password === true ? set.grace : 0;
        if (set.after > 0 && !usual.includes(set.after)) {
            foreign = set.after;
        }
        if (graceNow > 0 && !usualGrace.includes(graceNow)) {
            foreignGrace = graceNow;
        }
        foreignSelf = foreignSelf || graceNow < 0;
    }
    onSetChanged: meet()
    Component.onCompleted: meet()
    function times(list, value) {
        const all = value > 0 ? [...list, value].sort((a, b) => a - b) : list;
        return all.map(seconds => ({ value: seconds, text: shortOf(seconds), spoken: lengthOf(seconds) }));
    }

    // what holds only plugged in, or only on battery
    function where(sentence, plug = kcm.power.where) {
        const place = plug === "battery" ? t("On battery", "A batteria") : plug === "plugged" ? t("Plugged in", "Con la corrente") : "";
        return place.length > 0 ? place + ", " + sentence.charAt(0).toLowerCase() + sentence.slice(1) : sentence;
    }
    readonly property string atOnce: set.resume && kcm.power.sleeps ? t("After sleep, or if you lock it, it asks at once.", "Dopo la sospensione, o se lo blocchi tu, la chiede subito.") : t("If you lock it, it asks at once.", "Se lo blocchi tu, la chiede subito.")
    function sentenceOf(outcome) {
        return outcome.how === "lock" ? t("It locks after %1 without use", "Si blocca dopo %1 senza uso").arg(lengthOf(outcome.after))
             : outcome.how === "sleep" ? t("It locks when it goes to sleep, after %1", "Si blocca quando si sospende, dopo %1").arg(lengthOf(outcome.after))
                                       : t("It never locks by itself", "Non si blocca mai da solo");
    }
    readonly property string headline: where(sentenceOf(out))
    // (the same, on the other side of the plug)
    readonly property string elsewhere: kcm.power.where ? where(sentenceOf(kcm.power.elsewhere), kcm.power.where === "plugged" ? "battery" : "plugged") + "." : ""
    // (only what the steps do not show)
    readonly property string subline: out.how === "lock" || out.how === "sleep" ? ""
        : out.how === "open" ? t("Whoever turns it back on gets in.", "Chi lo riaccende entra.")
        : set.resume && kcm.power.rests ? t("Whoever finds it on gets in. It locks if you put it to sleep, or if you lock it.", "Chi lo trova acceso entra. Si blocca se lo sospendi, o se lo blocchi tu.")
                                        : t("Whoever finds it on gets in, unless you have locked it.", "Chi lo trova acceso entra, a meno che non l'abbia bloccato tu.")
    readonly property var steps: {
        if (out.how === "never") {
            return [];
        }
        const list = [{ glyph: "away", text: t("You stop using it", "Smetti di usarlo"), when: "" }];
        const after = seconds => t("after %1", "dopo %1").arg(lengthOf(seconds));
        if (out.off > 0) {
            list.push({ glyph: "off", tint: "#6a5ad8", text: t("The screen goes off", "Lo schermo si spegne"), when: after(out.off) });
        }
        if (out.how !== "lock") {
            list.push({ glyph: "moon", tint: "#3f8fd9", text: out.how === "sleep" ? t("It sleeps, locked", "Si sospende, bloccato") : t("It sleeps", "Si sospende"), when: after(out.after) });
        } else {
            list.push({ glyph: "lock", tint: red, text: t("It locks", "Si blocca"), when: after(out.after) });
        }
        if (out.how === "open") {
            list.push({ glyph: "open", tint: "#d9772f", text: t("It wakes up open", "Si risveglia aperto"), when: t("without a password", "senza password") });
        } else if (!asks || out.password < 0) {
            list.push({ glyph: "open", tint: "#d9772f", text: t("Anyone opens it", "Chiunque lo riapre"), when: t("without a password", "senza password") });
        } else {
            list.push({ glyph: "key", tint: "#2f9e6a", text: t("It asks for the password", "Chiede la password"), when: out.password > 0 ? t("%1 later", "%1 dopo").arg(lengthOf(out.password)) : t("at once", "subito") });
        }
        return list;
    }

    // something went wrong, to put away once read
    component Wrong: Notice {
        id: wrong
        property string remedy
        signal remedied()
        signal closed()
        tint: root.look.bad
        QQC2.Button { visible: text.length > 0; text: wrong.remedy; onClicked: wrong.remedied() }
        QQC2.ToolButton {
            icon.name: "window-close-symbolic"
            Accessible.name: root.t("Close", "Chiudi")
            QQC2.ToolTip.text: Accessible.name
            QQC2.ToolTip.visible: hovered
            onClicked: wrong.closed()
        }
    }

    // (what was changed elsewhere meanwhile)
    onVisibleChanged: if (visible) kcm.refresh()

    ColumnLayout {
        spacing: Kirigami.Units.largeSpacing

        Empty {
            visible: !kcm.ready && slow.done
            busy: true
            text: root.t("Reading the settings…", "Leggo le impostazioni…")
            // (it takes an instant: no flash of it)
            Timer { id: slow; property bool done; interval: 600; running: true; onTriggered: done = true }
        }

        Notice {
            visible: kcm.ready && !kcm.service
            text: root.t("KDE's screen lock is not answering. You can choose, and it is kept, but nothing locks until it is back: at the next login, usually.",
                         "Il blocco schermo di KDE non risponde. Puoi scegliere, e la scelta resta, ma non si blocca niente finché non torna: di solito al prossimo accesso.")
        }
        // when it locks, when it wants the password (first: what comes of it takes more room or less, and what one presses
        // has to stay under the pointer)
        Card {
            visible: kcm.ready
            spacing: 16
            title: root.t("When it locks", "Quando si blocca")
            Chips {
                page: root
                name: root.t("Lock by itself after", "Si blocca da solo dopo")
                value: root.set.after ?? 0
                options: [...root.times(root.usual, root.foreign), { value: 0, text: root.t("Never", "Mai") }]
                locked: root.locked.includes("after")
                note: root.out.late > 0 ? root.where(root.t("It goes to sleep before, after %1.", "Si sospende prima, dopo %1.").arg(root.lengthOf(root.out.late)))
                                            + (root.set.resume ? root.t(" It locks then.", " Si blocca allora.") : root.t(" The lock never comes.", " Il blocco non arriva mai."))
                                        : ""
                onPicked: value => kcm.set("after", value / 60)
            }
            // (when it never locks by itself there is no time to come back: a password or none)
            Chips {
                readonly property int grace: root.set.password !== true ? -1 : root.set.grace
                readonly property bool odd: root.set.password === true && root.set.grace < 0
                page: root
                name: root.alone ? root.t("Once locked, it asks for the password", "Una volta bloccato, chiede la password") : root.t("To open it again, it asks for the password", "Per riaprirlo, chiede la password")
                value: !root.alone ? (root.set.password ? 0 : -1) : odd ? -2 : grace
                options: root.alone ? [{ value: 0, text: root.t("At once", "Subito") }, ...root.times(root.usualGrace, root.foreignGrace).map(option => ({ value: option.value, text: option.text, spoken: root.t("after %1", "dopo %1").arg(option.spoken) })),
                                       ...(root.foreignSelf ? [{ value: -2, text: root.t("Not by itself", "Non da solo"), spoken: root.t("only if I lock it", "solo se lo blocco io") }] : []), { value: -1, text: root.t("Never", "Mai") }]
                                    : [{ value: 0, text: root.t("Yes, at once", "Sì, subito") }, { value: -1, text: root.t("No, never", "No, mai") }]
                locked: root.locked.includes("password")
                note: !kcm.noPassword && (value > 0 || value === -2) ? root.atOnce : ""
                onPicked: value => value === -2 ? kcm.set("byHand", 1) : root.alone ? kcm.set("password", value) : kcm.set("ask", value === 0 ? 1 : 0)
            }
            Divider {}
            SwitchRow {
                id: resume
                // (a virtual machine, often: it never sleeps, and there is nothing to choose. But if it would wake up open one is
                // told, for it may sleep another day; once seen it stays, or it would go away under the pointer)
                property bool seen
                readonly property bool wanted: kcm.ready && (kcm.power.sleeps !== false || root.set.resume === false)
                onWantedChanged: if (wanted) seen = true
                Component.onCompleted: if (wanted) seen = true
                visible: seen
                ring: true
                text: root.t("Lock when it goes to sleep", "Blocca quando si sospende")
                on: root.set.resume === true
                switchEnabled: !root.locked.includes("resume")
                hint: root.locked.includes("resume") ? root.t("Set by who manages this computer", "Fissato da chi gestisce questo computer")
                    : (on && root.asks ? root.t("When it wakes up it asks for the password.", "Al risveglio chiede la password.")
                       : on ? root.t("When it wakes up it is locked, but opens without a password.", "Al risveglio è bloccato, ma si riapre senza password.")
                            : root.t("It wakes up open: anyone gets in.", "Si risveglia aperto: chiunque entra."))
                      + (kcm.power.sleeps === false ? root.t(" Now this computer cannot sleep.", " Adesso questo computer non può sospendersi.")
                         : kcm.power.known && !kcm.power.rests ? root.t(" Now it sleeps only if you ask it to.", " Adesso si sospende solo se glielo chiedi tu.") : "")
                onToggled: on => { kcm.set("resume", on ? 1 : 0); settle(); }
            }
            SwitchRow {
                id: start
                // (once seen it stays, or it would go away under the pointer that has just turned it off)
                property bool seen
                readonly property bool wanted: root.set.start === true || kcm.entersAlone
                onWantedChanged: if (wanted) seen = true
                Component.onCompleted: if (wanted) seen = true
                visible: seen
                ring: true
                text: root.t("Lock as soon as it is turned on", "Blocca appena si accende")
                on: root.set.start === true
                switchEnabled: !root.locked.includes("start")
                hint: root.locked.includes("start") ? root.t("Set by who manages this computer", "Fissato da chi gestisce questo computer")
                    : kcm.entersAlone && !on ? root.t("Turned on, this computer goes in by itself: whoever restarts it finds it open.", "Quando si accende, questo computer entra da solo: chi lo riavvia lo trova aperto.")
                                             : root.t("Your programs open, but the screen stays locked.", "I tuoi programmi si aprono, ma lo schermo resta bloccato.")
                onToggled: on => { kcm.set("start", on ? 1 : 0); settle(); }
            }
        }

        // (beside what was being changed, or it could be out of view; under it, or it would push it away)
        Wrong {
            visible: kcm.ready && (kcm.error === "write" || kcm.error === "service" && kcm.service)
            text: kcm.error === "write" ? root.t("It could not be saved: the settings file cannot be written.", "Non si è potuto salvare: il file delle impostazioni non si può scrivere.")
                                        : root.t("It is saved, but KDE's screen lock has not read it again: it holds from the next login.", "È salvato, ma il blocco schermo di KDE non l'ha riletto: vale dal prossimo accesso.")
            remedy: kcm.error === "service" ? root.t("Try again", "Riprova") : ""
            onRemedied: kcm.tellAgain()
            onClosed: kcm.dismissError()
        }

        // what comes of it
        Card {
            visible: kcm.ready
            spacing: 16
            Accessible.name: root.headline
            RowLayout {
                Layout.fillWidth: true
                spacing: 14
                Tile {
                    readonly property bool shut: root.out.how === "lock" || root.out.how === "sleep"
                    size: 50
                    icon: Qt.resolvedUrl(shut ? "glyphs/lock.svg" : "glyphs/open.svg")
                    tint: root.red
                    lit: shut
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    QQC2.Label {
                        Layout.fillWidth: true
                        text: root.headline
                        font.pointSize: Kirigami.Theme.defaultFont.pointSize * 1.35
                        font.weight: Font.DemiBold
                        wrapMode: Text.Wrap
                    }
                    Hint { visible: text.length > 0; text: root.subline; font: Kirigami.Theme.defaultFont }
                    Hint { visible: text.length > 0; text: root.elsewhere; font: Kirigami.Theme.defaultFont }
                }
            }
            Steps { visible: list.length > 0; page: root; list: root.steps }
            LinkRow {
                steady: true
                // (one that sleeps and wakes up open has a worse thing to say, and says it above)
                visible: root.out.off > 0 && root.out.how !== "open"
                hint: root.out.how !== "never"
                      ? root.t("Between the dark screen and the lock, anyone can turn it back on and use it.", "Tra lo schermo spento e il blocco, chiunque può riaccenderlo e usarlo.")
                      : root.where(root.t("The screen goes off after %1, but it does not lock: a touch and everything is back.", "Lo schermo si spegne dopo %1, ma non si blocca: basta un tocco e torna tutto.").arg(root.lengthOf(root.out.off)), kcm.power.whereOff)
                text: root.t("Change when it goes off", "Cambia quando si spegne")
                onClicked: kcm.openPage("kcm_ngpower")
            }
            Notice {
                visible: kcm.noPassword
                text: root.t("Your user has no password: anyone can open it again.", "Il tuo utente non ha una password: chiunque può riaprirlo.")
                QQC2.Button { text: root.t("Set one", "Mettine una"); onClicked: kcm.openPage("kcm_users") }
            }
        }

        // by hand
        Card {
            id: hand
            readonly property var ways: kcm.keys.ways ?? []
            readonly property bool special: kcm.keys.special === true
            visible: kcm.ready
            Accessible.name: title.text
            RowLayout {
                Layout.fillWidth: true
                spacing: 12
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    QQC2.Label { id: title; Layout.fillWidth: true; text: root.t("Lock it yourself", "Bloccalo tu"); font.weight: Font.DemiBold }
                    Flow {
                        visible: hand.ways.length > 0
                        Layout.fillWidth: true
                        spacing: 10
                        Repeater {
                            model: hand.ways.length
                            delegate: Row {
                                id: way
                                required property int index
                                spacing: 10
                                Hint { visible: way.index > 0; width: implicitWidth; anchors.verticalCenter: parent.verticalCenter; text: root.t("or", "oppure"); font: Kirigami.Theme.defaultFont }
                                KeyCaps { page: root; names: hand.ways[way.index] ?? [] }
                            }
                        }
                    }
                }
                MainButton {
                    around: root
                    enabled: kcm.service && kcm.allowed
                    text: root.t("Lock now", "Blocca adesso")
                    onClicked: kcm.lockNow()
                }
            }
            Wrong {
                visible: kcm.lockFailed
                onClosed: kcm.dismissLockFailed()
                text: root.t("It did not lock: KDE's screen lock did not do it. Try again, or use the keys.", "Non si è bloccato: il blocco schermo di KDE non l'ha fatto. Riprova, o usa i tasti.")
            }
            LinkRow {
                steady: true
                hint: !kcm.allowed ? root.t("Who manages this computer does not let you lock it by hand.", "Chi gestisce questo computer non permette di bloccarlo a mano.")
                    : kcm.keys.known !== true ? root.t("The keys cannot be read now.", "Adesso non si riesce a leggere i tasti.")
                    : hand.ways.length === 0 && !hand.special ? root.t("No keys lock it: choose some to do it without the mouse.", "Nessun tasto lo blocca: sceglili, per farlo senza il mouse.")
                    : [hand.ways.some(way => way.includes("Meta")) ? root.t("Meta is the key with the logo, beside Alt.", "Meta è il tasto con il logo, vicino ad Alt.") : "",
                       hand.special ? (hand.ways.length > 0 ? root.t("The key with the padlock does it too, if your keyboard has one.", "Lo fa anche il tasto con il lucchetto, se la tastiera ce l'ha.")
                                                            : root.t("The key with the padlock does it, if your keyboard has one.", "Lo fa il tasto con il lucchetto, se la tastiera ce l'ha.")) : ""].filter(part => part.length > 0).join(" ")
                text: root.t("Change the keys", "Cambia i tasti")
                onClicked: kcm.openPage("kcm_screenlocker")
            }
        }

        // what one sees
        Card {
            visible: kcm.ready
            Accessible.name: shown.text
            RowLayout {
                Layout.fillWidth: true
                spacing: 16
                LockPicture { page: root }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 3
                    QQC2.Label { id: shown; Layout.fillWidth: true; text: root.t("What you see on the lock", "Cosa si vede sul blocco"); font.weight: Font.DemiBold; wrapMode: Text.Wrap }
                    Hint {
                        readonly property var its: kcm.picture
                        font: Kirigami.Theme.defaultFont
                        color: its.kind === "gone" || its.kind === "missing" ? root.look.text : root.look.hint
                        text: its.kind === "gone" ? root.t("The picture “%1” is not there any more.", "L'immagine «%1» non c'è più.").arg(its.name)
                            : its.kind === "missing" ? root.t("The kind of picture it uses, “%1”, is not installed.", "Il tipo di immagine che usa, «%1», non è installato.").arg(its.name)
                            : its.kind === "colour" ? root.t("A plain colour", "Un colore")
                            : its.kind === "slides" ? root.t("Pictures that change", "Immagini che cambiano")
                                                    : its.name ?? ""
                    }
                    Hint { text: root.t("The picture, the clock, the music controls: there, press “Configure Appearance…”.", "L'immagine, l'orologio, i comandi della musica: lì, premi «Configura l'aspetto…».") }
                    Kirigami.LinkButton {
                        Layout.topMargin: 4
                        activeFocusOnTab: true
                        text: root.t("Change the look", "Cambia l'aspetto")
                        Accessible.name: text
                        onClicked: kcm.openPage("kcm_screenlocker")
                    }
                }
            }
        }
    }
}
