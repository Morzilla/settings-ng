/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Settings NG: where each page goes.
//
// KDE's pages say themselves which of System Settings' categories they belong to (X-KDE-System-Settings-Parent-
// Category in their metadata). Settings NG has categories of its own, named for what one wants to do (nine of them,
// see categories/), so the place of a page is taken from the table below; a page that is not in it (a new one, one
// from another project) goes by the category it names, through the second table, from KDE's categories to ours.
// The order of the pages in a category is the order in the table, in three groups: the pages of Settings NG, the others of
// KDE's, and last those of KDE's that Settings NG has drawn again in a plainer page ("advanced": more to choose from, for who
// looks for it).

#pragma once

#include <KPluginMetaData>

#include <QHash>
#include <QLocale>
#include <QSet>
#include <QString>

namespace NgCategories
{
struct Place {
    QString category;
    int weight = 100;
};

// What the computer has, for the names: a page is not called after a battery that is not there. Where nothing is known yet
// everything is taken to be there, and nothing is lost
struct Has {
    bool battery = true;
    bool touchpad = true;
    bool wifi = true;
    bool operator==(const Has &) const = default;
};

// KDE's own page on a matter that a page of Settings NG shows plainly: kept, and listed after the others
inline bool isAdvanced(const QString &pluginId)
{
    static const QSet<QString> twins = {
        QStringLiteral("kcm_networkmanagement"), QStringLiteral("kcm_bluetooth"), QStringLiteral("kcm_nightlight"), QStringLiteral("kcm_pulseaudio"),
        QStringLiteral("kcm_lookandfeel"), QStringLiteral("kcm_notifications"), QStringLiteral("kcm_keyboard"), QStringLiteral("kcm_mouse"),
        QStringLiteral("kcm_touchpad"), QStringLiteral("kcm_componentchooser"), QStringLiteral("kcm_autostart"), QStringLiteral("kcm_smserver"),
        QStringLiteral("kcm_screenlocker"), QStringLiteral("kcm_access"), QStringLiteral("kcm_clock"), QStringLiteral("kcm_powerdevilprofilesconfig"),
        // (those that the page "Using windows" shows the plain part of)
        QStringLiteral("kcm_kwinoptions"), QStringLiteral("kcm_kwin_virtualdesktops"), QStringLiteral("kcm_kwinscreenedges"), QStringLiteral("kcm_kwintabbox"),
        QStringLiteral("kcm_kwin_effects"),
        // (and those for who writes programs)
        QStringLiteral("kcm_qtquicksettings"), QStringLiteral("kcm_debugsettings"), QStringLiteral("kcm_kded"),
    };
    return twins.contains(pluginId);
}

// the weights of the three groups; a page that is not in the table comes after the second one (see placeOf)
constexpr int KdeWeight = 500;
constexpr int AdvancedWeight = 5000;

inline const QHash<QString, Place> &pages()
{
    static const QHash<QString, Place> table = [] {
        QHash<QString, Place> t;
        const auto add = [&t](const char *category, std::initializer_list<const char *> ids) {
            int weight = 10;
            for (const char *name : ids) {
                const QString id = QString::fromLatin1(name);
                const int group = isAdvanced(id) ? AdvancedWeight : id.startsWith(QLatin1String("kcm_ng")) ? 0 : KdeWeight;
                t.insert(id, Place{QString::fromLatin1(category), group + weight});
                weight += 10;
            }
        };
        add("ng-network",
            {"kcm_ngnetwork", "kcm_networkmanagement", "kcm_ngbluetooth", "kcm_bluetooth", "kcm_kdeconnect", "kcm_krdpserver", "kcm_samba", "kcm_proxy", "kcm_kaccounts",
             "kcm_push_notifications", "kcm_netpref", "kcm_cookies", "kcm_smb"});
        add("ng-display", {"kcm_ngscreens", "kcm_ngnight", "kcm_nightlight", "kcm_nighttime", "kcm_colord", "kcm_touchscreen", "kcm_kwintouchscreen"});
        add("ng-sound", {"kcm_ngsound", "kcm_soundtheme", "kcm_audiocd", "kcm_cddb", "kcm_pulseaudio"});
        add("ng-appearance",
            {"kcm_nglook", "kcm_lookandfeel", "kcm_colors", "kcm_wallpaper", "kcm_fonts", "kcm_fontinst", "kcm_icons", "kcm_cursortheme", "kcm_style",
             "kcm_desktoptheme", "kcm_kwindecoration", "kcm_splashscreen", "kcm_animations", "kcm_gtk"});
        add("ng-windows",
            {"kcm_ngwindows", "kcm_workspace", "kcm_kwinoptions", "kcm_kwin_virtualdesktops", "kcm_activities", "kcm_kwinscreenedges", "kcm_kwintabbox",
             "kcm_kwin_effects", "kcm_kwinrules", "kcm_kwin_scripts", "kcm_ngnotifications", "kcm_notifications", "kcm_kwinxwayland"});
        add("ng-devices",
            {"kcm_ngkeyboard", "kcm_keyboard", "kcm_ngpointer", "kcm_mouse", "kcm_touchpad", "kcm_printer_manager", "kcm_device_automounter", "kcm_solid_actions", "kcm_kamera",
             "kcm_tablet", "kcm_gamecontroller", "kcm_bolt", "kcm_plasmakeyboard", "kcm_virtualkeyboard", "kcm_disks"});
        add("ng-apps",
            {"kcm_ngapps", "kcm_componentchooser", "kcm_filetypes", "kcm_ngsession", "kcm_autostart", "kcm_smserver", "kcm_keys", "kcm_baloofile", "kcm_plasmasearch",
             "kcm_recentFiles", "kcm_webshortcuts", "kcm_desktoppaths", "kcm_spellchecking", "kcm_kded"});
        add("ng-privacy", {"kcm_nglock", "kcm_screenlocker", "kcm_app-permissions", "kcm_kwallet", "kcm_feedback", "kcm_firmware_security"});
        // (pages that Settings NG has redrawn in a page of its own, which takes their place: not listed)
        add("ng-hidden", {"kcm_kscreen"});
        add("ng-system",
            {"kcm_ngcontrol", "kcm_users", "kcm_plasmalogin", "kcm_sddm", "kcm_ngaccess", "kcm_access", "kcm_regionandlang", "kcm_ngclock", "kcm_clock", "kcm_ngpower", "kcm_powerdevilprofilesconfig", "kcm_updates",
             "kcm_qtquicksettings", "kcm_debugsettings"});
        // (About this system: the overview first, then Info Center's technical pages, in their own order)
        add("ng-info", {"kcm_about-distro", "kcm_energyinfo", "kcm_memory", "kcm_cpu", "kcm_disks"});
        return t;
    }();
    return table;
}

// KDE's categories (and sub-categories) to ours, for a page that is not in the table
inline QString fromKdeCategory(const QString &kde)
{
    static const QHash<QString, QString> map = {
        {QStringLiteral("network"), QStringLiteral("ng-network")},
        {QStringLiteral("networksettings"), QStringLiteral("ng-network")},
        {QStringLiteral("display"), QStringLiteral("ng-display")},
        {QStringLiteral("multimedia"), QStringLiteral("ng-sound")},
        {QStringLiteral("appearance"), QStringLiteral("ng-appearance")},
        {QStringLiteral("themes"), QStringLiteral("ng-appearance")},
        {QStringLiteral("font"), QStringLiteral("ng-appearance")},
        {QStringLiteral("windowmanagement"), QStringLiteral("ng-windows")},
        {QStringLiteral("workspace"), QStringLiteral("ng-windows")},
        {QStringLiteral("personalization"), QStringLiteral("ng-windows")},
        {QStringLiteral("input-devices"), QStringLiteral("ng-devices")},
        {QStringLiteral("keyboard"), QStringLiteral("ng-devices")},
        {QStringLiteral("pointing-devices"), QStringLiteral("ng-devices")},
        {QStringLiteral("touchscreen"), QStringLiteral("ng-devices")},
        {QStringLiteral("hardware"), QStringLiteral("ng-devices")},
        {QStringLiteral("removable-storage"), QStringLiteral("ng-devices")},
        {QStringLiteral("applications"), QStringLiteral("ng-apps")},
        {QStringLiteral("default_applications"), QStringLiteral("ng-apps")},
        {QStringLiteral("search"), QStringLiteral("ng-apps")},
        {QStringLiteral("security-privacy"), QStringLiteral("ng-privacy")},
        {QStringLiteral("permissions"), QStringLiteral("ng-privacy")},
        {QStringLiteral("regionalsettings"), QStringLiteral("ng-system")},
        {QStringLiteral("system-administration"), QStringLiteral("ng-system")},
        {QStringLiteral("session"), QStringLiteral("ng-system")},
    };
    return map.value(kde, QStringLiteral("ng-system"));
}

// Settings NG's own name for a page, shorter or plainer than KDE's (as in the mock-up of 2026-12-21); empty: KDE's
inline QString nameOf(const QString &pluginId, const Has &has = {})
{
    struct Names {
        const char *en;
        const char *it;
    };
    static const QHash<QString, Names> names = {
        {QStringLiteral("kcm_ngscreens"), {"Screens", "Schermi"}},
        // (what is true of every computer; of one with more, see below)
        {QStringLiteral("kcm_ngpower"), {"Power", "Energia"}},
        {QStringLiteral("kcm_ngpointer"), {"Mouse", "Mouse"}},
        {QStringLiteral("kcm_ngnetwork"), {"Network", "Rete"}},
        {QStringLiteral("kcm_networkmanagement"), {"Advanced connections", "Connessioni avanzate"}},
        {QStringLiteral("kcm_bluetooth"), {"Advanced Bluetooth", "Bluetooth avanzato"}},
        {QStringLiteral("kcm_keyboard"), {"Advanced keyboard", "Tastiera avanzata"}},
        {QStringLiteral("kcm_mouse"), {"Advanced mouse", "Mouse avanzato"}},
        {QStringLiteral("kcm_touchpad"), {"Advanced touchpad", "Touchpad avanzato"}},
        {QStringLiteral("kcm_pulseaudio"), {"Advanced audio", "Audio avanzato"}},
        {QStringLiteral("kcm_soundtheme"), {"System sound themes", "Temi dei suoni di sistema"}},
        {QStringLiteral("kcm_nightlight"), {"Advanced night light", "Luce notturna avanzata"}},
        {QStringLiteral("kcm_nighttime"), {"Day and night hours", "Orari di giorno e notte"}},
        {QStringLiteral("kcm_lookandfeel"), {"Get or remove themes", "Scarica o rimuovi temi"}},
        // (as the page "Look" calls them)
        {QStringLiteral("kcm_colors"), {"Colours", "Colori"}},
        {QStringLiteral("kcm_cursortheme"), {"Pointer", "Puntatore"}},
        {QStringLiteral("kcm_fonts"), {"Typeface", "Carattere"}},
        {QStringLiteral("kcm_style"), {"Buttons and fields", "Pulsanti e campi"}},
        {QStringLiteral("kcm_kwindecoration"), {"Window frames", "Cornici delle finestre"}},
        {QStringLiteral("kcm_desktoptheme"), {"Panel style", "Stile del pannello"}},
        {QStringLiteral("kcm_splashscreen"), {"Start picture", "Schermata di avvio"}},
        {QStringLiteral("kcm_workspace"), {"Clicks and scrolling", "Clic e scorrimento"}},
        {QStringLiteral("kcm_kwinoptions"), {"Advanced windows", "Finestre avanzate"}},
        {QStringLiteral("kcm_kwin_virtualdesktops"), {"Advanced desktops", "Scrivanie avanzate"}},
        {QStringLiteral("kcm_kwinscreenedges"), {"Advanced corners", "Angoli avanzati"}},
        {QStringLiteral("kcm_kwintabbox"), {"Advanced Alt+Tab", "Alt+Tab avanzato"}},
        {QStringLiteral("kcm_kwin_effects"), {"All the effects", "Tutti gli effetti"}},
        {QStringLiteral("kcm_kwin_scripts"), {"Window scripts", "Script per le finestre"}},
        {QStringLiteral("kcm_powerdevilprofilesconfig"), {"Advanced power", "Energia avanzata"}},
        {QStringLiteral("kcm_screenlocker"), {"Lock: look and keys", "Blocco: aspetto e tasti"}},
        {QStringLiteral("kcm_notifications"), {"Advanced notifications", "Notifiche avanzate"}},
        {QStringLiteral("kcm_componentchooser"), {"Advanced apps", "App avanzate"}},
        {QStringLiteral("kcm_access"), {"Advanced accessibility", "Accessibilità avanzata"}},
        {QStringLiteral("kcm_clock"), {"Advanced clock", "Data e ora avanzate"}},
        {QStringLiteral("kcm_autostart"), {"Advanced autostart", "Avvio avanzato"}},
        {QStringLiteral("kcm_smserver"), {"Advanced session", "Sessione avanzata"}},
        {QStringLiteral("kcm_kwallet"), {"Passwords", "Password"}},
        {QStringLiteral("kcm_feedback"), {"Reports to KDE", "Segnalazioni a KDE"}},
        {QStringLiteral("kcm_regionandlang"), {"Language & region", "Lingua e regione"}},
        {QStringLiteral("kcm_about-distro"), {"Overview", "Panoramica"}},
        // (short enough for the sidebar)
        {QStringLiteral("kcm_updates"), {"Updates", "Aggiornamenti"}},
        {QStringLiteral("kcm_app-permissions"), {"App permissions", "Permessi delle app"}},
        {QStringLiteral("kcm_device_automounter"), {"USB sticks & drives", "Chiavette e dischi"}},
        {QStringLiteral("kcm_webshortcuts"), {"Web searches", "Ricerche sul web"}},
        {QStringLiteral("kcm_kwintouchscreen"), {"Touch gestures", "Gesti tattili"}},
        {QStringLiteral("kcm_kwinxwayland"), {"Older apps (X11)", "App vecchie (X11)"}},
        {QStringLiteral("kcm_kamera"), {"Cameras", "Fotocamere"}},
    };
    const auto found = names.constFind(pluginId);
    if (found == names.constEnd()) {
        return QString();
    }
    Names name = *found;
    if (has.battery && pluginId == QLatin1String("kcm_ngpower")) {
        name = {"Power & battery", "Energia e batteria"};
    } else if (has.touchpad && pluginId == QLatin1String("kcm_ngpointer")) {
        name = {"Mouse & touchpad", "Mouse e touchpad"};
    } else if (has.wifi && pluginId == QLatin1String("kcm_ngnetwork")) {
        name = {"Wi‑Fi & networks", "Wi‑Fi e reti"};
    }
    return QString::fromUtf8(QLocale().language() == QLocale::Italian ? name.it : name.en);
}

// Settings NG's own icon for a page, where it is not always the same; empty: the page's
inline QString iconOf(const QString &pluginId, const Has &has = {})
{
    return pluginId == QLatin1String("kcm_ngpower") && has.battery ? QStringLiteral("battery-symbolic")
        : pluginId == QLatin1String("kcm_ngnetwork") && !has.wifi  ? QStringLiteral("network-wired")
                                                                   : QString();
}

// the category of a page in Settings NG, and its weight in it
inline Place placeOf(const KPluginMetaData &metaData)
{
    if (const auto known = pages().constFind(metaData.pluginId()); known != pages().constEnd()) {
        return *known;
    }
    // (a page of Info Center's: About this system)
    if (!metaData.value(QStringLiteral("X-KDE-KInfoCenter-Category")).isEmpty() && metaData.value(QStringLiteral("X-KDE-System-Settings-Parent-Category")).isEmpty()) {
        return Place{QStringLiteral("ng-info"), 1000 + metaData.value(QStringLiteral("X-KDE-Weight"), 100)};
    }
    QString kde = metaData.value(QStringLiteral("X-KDE-System-Settings-Parent-Category-V2"));
    if (kde.isEmpty()) {
        kde = metaData.value(QStringLiteral("X-KDE-System-Settings-Parent-Category"));
    }
    // (after the known ones, in KDE's own order)
    return Place{fromKdeCategory(kde), 1000 + metaData.value(QStringLiteral("X-KDE-Weight"), 100)};
}
}
