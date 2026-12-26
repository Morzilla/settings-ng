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
// The order of the pages in a category is the order in the table.

#pragma once

#include <KPluginMetaData>

#include <QHash>
#include <QLocale>
#include <QString>

namespace NgCategories
{
struct Place {
    QString category;
    int weight = 100;
};

inline const QHash<QString, Place> &pages()
{
    static const QHash<QString, Place> table = [] {
        QHash<QString, Place> t;
        const auto add = [&t](const char *category, std::initializer_list<const char *> ids) {
            int weight = 10;
            for (const char *id : ids) {
                t.insert(QString::fromLatin1(id), Place{QString::fromLatin1(category), weight});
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
inline QString nameOf(const QString &pluginId)
{
    struct Names {
        const char *en;
        const char *it;
    };
    static const QHash<QString, Names> names = {
        {QStringLiteral("kcm_ngscreens"), {"Screens", "Schermi"}},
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
        {QStringLiteral("kcm_componentchooser"), {"Advanced default apps", "App predefinite avanzate"}},
        {QStringLiteral("kcm_access"), {"Advanced accessibility", "Accessibilità avanzata"}},
        {QStringLiteral("kcm_clock"), {"Advanced date and time", "Data e ora avanzate"}},
        {QStringLiteral("kcm_autostart"), {"Advanced autostart", "Avvio avanzato"}},
        {QStringLiteral("kcm_smserver"), {"Advanced session", "Sessione avanzata"}},
        {QStringLiteral("kcm_kwallet"), {"Passwords", "Password"}},
        {QStringLiteral("kcm_feedback"), {"Reports to KDE", "Segnalazioni a KDE"}},
        {QStringLiteral("kcm_regionandlang"), {"Language & region", "Lingua e regione"}},
        {QStringLiteral("kcm_about-distro"), {"Overview", "Panoramica"}},
    };
    const auto found = names.constFind(pluginId);
    if (found == names.constEnd()) {
        return QString();
    }
    return QString::fromUtf8(QLocale().language() == QLocale::Italian ? found->it : found->en);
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
