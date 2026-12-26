/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// How things are, in a few words: what the home says of the network, of the battery, of each page

import QtQuick
import "battery.mjs" as Battery

QtObject {
    id: words
    required property var page
    required property var bluetooth
    required property var sound

    function t(en, it) {
        return page.t(en, it);
    }
    // "at 40%", "al 40%", "all'80%"
    function at(percent) {
        return !page.italian ? "at " + percent + "%" : (percent === 0 ? "allo " : [1, 8, 11].includes(percent) || Math.floor(percent / 10) === 8 ? "all'" : "al ") + percent + "%";
    }
    function gigabytes(bytes) {
        const size = bytes / 1e9;
        return size >= 1000 ? (size / 1000).toLocaleString(Qt.locale(), "f", 1) + " TB" : Math.round(size).toLocaleString(Qt.locale(), "f", 0) + " GB";
    }
    function span(seconds) {
        const [hours, minutes] = Battery.hoursAndMinutes(seconds);
        const h = hours === 0 ? "" : hours === 1 ? t("1 hour", "1 ora") : t("%1 hours", "%1 ore").arg(hours);
        const m = minutes === 0 ? "" : minutes === 1 ? t("1 minute", "1 minuto") : t("%1 minutes", "%1 minuti").arg(minutes);
        return h && m ? h + t(" and ", " e ") + m : h || m || t("less than a minute", "meno di un minuto");
    }
    function joined(parts) {
        return parts.length > 1 ? parts.slice(0, -1).join(", ") + t(" and ", " e ") + parts[parts.length - 1] : parts[0] ?? "";
    }

    // as it is looked for: without accents or capitals, and with the hyphen that keyboards have
    function plain(text) {
        return text.normalize("NFD").replace(/[\u0300-\u036f]/g, "").replace(/\u2011/g, "-").toLowerCase();
    }

    // --- the computer
    readonly property bool hasBattery: kcm.computer.battery.percent !== undefined && !kcm.computer.battery.ups
    readonly property string computerName: {
        const c = kcm.computer;
        if (!c.ready) {
            return t("This computer", "Questo computer");
        }
        return c.prettyName || (!c.firstName ? t("This computer", "Questo computer")
            : c.kind === "laptop" ? t("%1’s laptop", "Portatile di %1").arg(c.firstName) : t("%1’s computer", "Computer di %1").arg(c.firstName));
    }
    readonly property string batteryWords: {
        const b = kcm.computer.battery;
        const time = b.seconds !== undefined ? span(b.seconds) : "";
        if (b.ups) {
            return b.state === "discharging" && time ? t("UPS, %1 left", "Gruppo di continuità, ancora %1").arg(time) : b.state === "discharging" ? t("Running on the UPS", "Alimentato dal gruppo di continuità") : t("UPS", "Gruppo di continuità");
        }
        switch (b.state) {
        case "charging": return time ? t("Full in %1", "Batteria piena fra %1").arg(time) : b.stop ? t("Charging, up to %1%", "In carica, fino %1").arg(page.italian ? at(b.stop) : b.stop) : t("Charging", "In carica");
        case "full": return t("Fully charged", "Batteria carica");
        case "held": return t("Kept at its charge limit", "Ferma al limite di carica");
        case "idle": return t("Plugged in, not charging", "Collegata, non in carica");
        case "draining": return t("Plugged in, but going down", "Collegata, ma si scarica");
        case "discharging": return time ? t("%1 left", "Ancora %1").arg(time) : t("On battery", "A batteria");
        }
        return "";
    }

    // --- the network and the devices, in one sentence
    readonly property var link: kcm.network.links[0] ?? null
    readonly property var wifi: kcm.network.links.find(one => one.kind === "wifi") ?? null
    readonly property string connection: {
        const net = kcm.network;
        const bt = bluetooth.on ? bluetooth.devices : [];
        // (the devices: the headphones first, the only other one by its name)
        const others = bt.filter(one => one !== bluetooth.headphones);
        const things = [];
        if (bt.length > 0 && bluetooth.headphones) {
            things.push(t("to the headphones", "alle cuffie"));
        }
        if (others.length === 1) {
            things.push(t("to “%1”", "a «%1»").arg(others[0].name));
        } else if (others.length > 1) {
            things.push(things.length > 0 ? t("to %1 other devices", "ad altri %1 dispositivi").arg(others.length) : t("to %1 devices", "a %1 dispositivi").arg(others.length));
        }
        if (!net.ready || !net.running) {
            return things.length > 0 ? t("Connected %1.", "Collegato %1.").arg(joined(things)) : "";
        }
        if (!link) {
            const hotspot = net.hotspot ? t("Making the hotspot “%1”", "Sta facendo da hotspot, «%1»").arg(net.hotspot) : "";
            return hotspot ? hotspot + (things.length > 0 ? t("; connected %1.", "; collegato %1.").arg(joined(things)) : ".")
                 : things.length > 0 ? t("Connected %1, but to no network.", "Collegato %1, ma a nessuna rete.").arg(joined(things)) : t("Not connected to a network.", "Non è collegato a nessuna rete.");
        }
        if (link.connecting) {
            const going = link.kind === "cable" ? t("Connecting by cable…", "Si sta collegando via cavo…") : t("Connecting to %1…", "Si sta collegando a %1…").arg(link.name);
            return going + (things.length > 0 ? t(" Connected %1.", " Collegato %1.").arg(joined(things)) : "");
        }
        const where = link.kind === "wifi" ? t("to the network %1", "alla rete %1").arg(link.name) : link.kind === "cable" ? t("by cable", "via cavo")
                    : link.kind === "mobile" ? t("by mobile data (%1)", "con la rete mobile (%1)").arg(link.name) : t("through the phone (%1)", "attraverso il telefono (%1)").arg(link.name);
        const all = t("Connected %1", "Collegato %1").arg(joined([where, ...things]));
        return net.internet === "none" || net.internet === "limited" ? all + t(", but there is no internet.", ", ma internet non c'è.")
             : net.internet === "portal" ? all + t(", but one must sign in to use the internet.", ", ma per usare internet bisogna accedere.") : all + ".";
    }

    // --- the switches
    function signalWords(bars) {
        return [t("signal very weak", "segnale debolissimo"), t("signal weak", "segnale debole"), t("signal fair", "segnale discreto"),
                t("signal good", "segnale buono"), t("signal excellent", "segnale ottimo")][bars] ?? "";
    }
    readonly property string wifiWords: {
        const net = kcm.network;
        return net.failed ? t("It could not be changed", "Non è stato possibile cambiarlo")
             : net.changing ? (net.on ? t("Turning on…", "Si accende…") : t("Turning off…", "Si spegne…"))
             : net.blocked ? t("Off by a switch or a key", "Spento da un interruttore o un tasto") : !net.on ? t("Off", "Spento")
             : net.hotspot ? t("Hotspot “%1”", "Hotspot «%1»").arg(net.hotspot) : !wifi ? t("On, no network", "Acceso, nessuna rete")
             : wifi.connecting ? t("Connecting to %1…", "Mi collego a %1…").arg(wifi.name) : [wifi.name, signalWords(wifi.bars)].filter(s => s).join(" · ");
    }
    readonly property string bluetoothWords: {
        const phones = bluetooth.headphones;
        const all = bluetooth.devices;
        return bluetooth.failed ? t("It could not be changed", "Non è stato possibile cambiarlo") : bluetooth.wanted === "on" ? t("Turning on…", "Si accende…") : bluetooth.wanted === "off" ? t("Turning off…", "Si spegne…")
             : !bluetooth.on ? t("Off", "Spento") : all.length === 0 ? t("On, nothing connected", "Acceso, niente di collegato")
             : phones ? t("Headphones connected", "Cuffie collegate") + (phones.battery >= 0 ? ", " + phones.battery + "%" : "")
             : all.length === 1 ? all[0].name + (all[0].battery >= 0 ? ", " + all[0].battery + "%" : "") : t("%1 devices connected", "%1 dispositivi collegati").arg(all.length);
    }
    readonly property string nightWords: {
        const night = kcm.night;
        if (night.error) {
            return night.error === "write" ? t("It could not be saved", "Non è stato possibile salvarla") : t("The screen did not follow", "Lo schermo non ha risposto");
        }
        if (night.state === "away") {
            return t("The desktop does not answer", "Il desktop non risponde");
        }
        if (night.changing) {
            return night.on ? t("Turning on…", "Si accende…") : t("Turning off…", "Si spegne…");
        }
        const until = night.until;
        return ({
            off: t("Off", "Spenta"), paused: t("Paused", "In pausa"), always: t("On, all day", "Accesa, tutto il giorno"),
            day: until ? t("Comes on at %1", "Si accende alle %1").arg(until) : t("On, for the evening", "Accesa, per la sera"),
            warming: t("Coming on, little by little", "Si accende a poco a poco"), cooling: t("Going off, little by little", "Si spegne a poco a poco"),
            night: until ? t("On until %1", "Accesa fino alle %1").arg(until) : t("On", "Accesa")
        })[night.doing] ?? "";
    }
    readonly property bool silent: ["until", "forGood", "other"].includes(kcm.silence.now.how)
    readonly property string silenceWords: {
        const now = kcm.silence.now;
        const hour = at => Qt.formatTime(at, Qt.locale().timeFormat(Locale.ShortFormat));
        if (kcm.silence.error) {
            return kcm.silence.error === "end" ? t("The silence has not ended", "Il silenzio non è finito") : t("It could not be saved", "Non è stato possibile salvarlo");
        }
        switch (now.how) {
        case "none": return t("Notifications show up", "Le notifiche si vedono");
        case "until": return now.days === 0 ? t("Silent until %1", "Silenzio fino alle %1").arg(hour(now.at))
                           : now.days === 1 ? t("Until tomorrow at %1", "Fino a domani alle %1").arg(hour(now.at)) : t("Until %1", "Fino a %1").arg(now.at.toLocaleDateString(Qt.locale(), "dddd d MMMM"));
        case "forGood": return t("On until you stop it", "Finché non lo spegni");
        case "other": return now.why === "mirrored" ? t("Silent: the screen is shared", "Silenzio: schermo condiviso") : now.why === "here" ? t("Silent: full screen", "Silenzio: schermo intero") : t("Silent: a program asked", "Silenzio: l'ha chiesto un programma");
        }
        return "";
    }

    // --- the pages: what can honestly be said of how each is set; "" if nothing can
    function valueOf(id) {
        const value = kcm.topPages.values[id];
        switch (id) {
        case "kcm_ngscreens":
            // (of several, what they have in common: the rest would be cut)
            return !value ? "" : value.count > 1 ? t("%1 screens", "%1 schermi").arg(value.count) + (value.alike ? ", " + at(value.scale) : "")
                 : "%1 × %2, %3".arg(value.width).arg(value.height).arg(at(value.scale));
        case "kcm_ngsound":
            return !sound.sink ? "" : sound.muted ? t("Muted", "Muto") : t("Comes out of: %1", "Esce da: %1").arg(sound.whose);
        case "kcm_ngnetwork":
            return !kcm.network.running ? "" : !link ? t("Not connected", "Non collegato") : link.kind === "cable" ? t("By cable", "Via cavo") : link.name;
        case "kcm_ngbluetooth":
            return bluetooth.there ? bluetoothWords : "";
        case "kcm_ngnight":
            return kcm.night.state === "here" ? nightWords : "";
        case "kcm_ngnotifications":
            return kcm.silence.server === "plasma" ? silenceWords : "";
        case "kcm_nglook":
            return ({ light: t("Light", "Chiaro"), dark: t("Dark", "Scuro"), auto: t("Light and dark, by the hour", "Chiaro e scuro, secondo l'ora") })[kcm.look] ?? "";
        case "kcm_ngpower":
            return kcm.computer.battery.percent === undefined ? "" : (hasBattery ? t("Battery ", "Batteria ") : t("UPS ", "Gruppo di continuità ")) + at(kcm.computer.battery.percent);
        case "kcm_nglock": {
            const lock = kcm.attention.facts.lock;
            return !lock ? "" : !lock.on ? t("Does not lock by itself", "Non si blocca da solo") : lock.minutes === 1 ? t("Locks after 1 minute", "Si blocca dopo 1 minuto")
                 : t("Locks after %1 minutes", "Si blocca dopo %1 minuti").arg(lock.minutes.toLocaleString(Qt.locale(), "g", 4));
        }
        case "kcm_ngcontrol":
            return kcm.attention.ready ? t("%1 of %2 in order", "%1 su %2 a posto").arg(kcm.attention.good).arg(kcm.attention.total) : "";
        }
        switch (value?.kind) {
        case "font": return value.name + ", " + value.size.toLocaleString(Qt.locale(), "g", 4);
        case "browser": return "Browser: " + value.name;
        case "shortcuts": return value.count === 0 ? t("As they come", "Come di fabbrica") : value.count === 1 ? t("One changed by you", "Una cambiata da te") : t("%1 changed by you", "%1 cambiate da te").arg(value.count);
        case "theme": return value.name;
        }
        return "";
    }

    // the glyph of each page: one of the thin ones, that read well on a coloured square; the others have their category's
    readonly property var glyphs: ({
        kcm_fonts: "preferences-desktop-font", kcm_fontinst: "preferences-desktop-font", kcm_ngbluetooth: "network-bluetooth-symbolic", kcm_bluetooth: "network-bluetooth-symbolic",
        kcm_ngnight: "weather-clear-night-symbolic", kcm_ngpower: "battery-symbolic", kcm_ngnotifications: "notifications-symbolic", kcm_ngpointer: "input-mouse-symbolic", kcm_ngkeyboard: "input-keyboard-symbolic",
        kcm_mouse: "input-mouse-symbolic", kcm_touchpad: "input-touchpad-symbolic", kcm_printer_manager: "printer-symbolic", kcm_nglock: "system-lock-screen-symbolic",
        kcm_wallpaper: "preferences-desktop-wallpaper-symbolic", kcm_baloofile: "search-symbolic", kcm_plasmasearch: "search-symbolic", kcm_keys: "input-keyboard-symbolic",
        kcm_updates: "system-software-update-symbolic", kcm_users: "system-users-symbolic", kcm_ngcontrol: "checkmark-symbolic", kcm_ngaccess: "zoom-in-symbolic", kcm_access: "zoom-in-symbolic", kcm_ngsession: "system-run-symbolic", kcm_autostart: "system-run-symbolic", kcm_smserver: "system-run-symbolic", kcm_ngclock: "preferences-system-time-symbolic", kcm_clock: "preferences-system-time-symbolic", kcm_ngwindows: "window-symbolic", "kcm_about-distro": "help-about-symbolic"
    })
    readonly property var glyphOfTint: ({
        "#3f8fd9": "network-wireless-symbolic", "#6a5ad8": "video-display-symbolic", "#d9772f": "audio-volume-high-symbolic", "#c2509a": "preferences-desktop-theme-global-symbolic",
        "#4a55c9": "window-symbolic", "#7085b0": "input-keyboard-symbolic", "#2f9e6a": "view-app-grid-symbolic", "#b04848": "security-high-symbolic", "#8583a8": "preferences-system-symbolic"
    })
    function glyphOf(one) {
        // (the page of the battery, where there is none, is about the power alone)
        if (one?.id === "kcm_ngnetwork" && one.icon === "network-wired") {
            return "network-wired-symbolic";
        }
        return one?.id === "kcm_ngpower" && !hasBattery && kcm.computer.ready ? Qt.resolvedUrl("glyphs/bolt.svg") : glyphs[one?.id] ?? glyphOfTint[one?.tint] ?? "preferences-system-symbolic";
    }
}
