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
            {"kcm_networkmanagement", "kcm_bluetooth", "kcm_kdeconnect", "kcm_krdpserver", "kcm_samba", "kcm_proxy", "kcm_kaccounts",
             "kcm_push_notifications", "kcm_netpref", "kcm_cookies", "kcm_smb"});
        add("ng-display", {"kcm_kscreen", "kcm_nightlight", "kcm_nighttime", "kcm_colord", "kcm_touchscreen", "kcm_kwintouchscreen"});
        add("ng-sound", {"kcm_pulseaudio", "kcm_soundtheme", "kcm_audiocd", "kcm_cddb"});
        add("ng-appearance",
            {"kcm_lookandfeel", "kcm_colors", "kcm_wallpaper", "kcm_fonts", "kcm_fontinst", "kcm_icons", "kcm_cursortheme", "kcm_style",
             "kcm_desktoptheme", "kcm_kwindecoration", "kcm_splashscreen", "kcm_animations", "kcm_gtk"});
        add("ng-windows",
            {"kcm_workspace", "kcm_kwinoptions", "kcm_kwin_virtualdesktops", "kcm_activities", "kcm_kwinscreenedges", "kcm_kwintabbox",
             "kcm_kwin_effects", "kcm_kwinrules", "kcm_kwin_scripts", "kcm_notifications", "kcm_kwinxwayland"});
        add("ng-devices",
            {"kcm_keyboard", "kcm_mouse", "kcm_touchpad", "kcm_printer_manager", "kcm_device_automounter", "kcm_solid_actions", "kcm_kamera",
             "kcm_tablet", "kcm_gamecontroller", "kcm_bolt", "kcm_plasmakeyboard", "kcm_virtualkeyboard", "kcm_disks"});
        add("ng-apps",
            {"kcm_componentchooser", "kcm_filetypes", "kcm_keys", "kcm_autostart", "kcm_baloofile", "kcm_plasmasearch", "kcm_recentFiles",
             "kcm_webshortcuts", "kcm_desktoppaths", "kcm_spellchecking", "kcm_kded"});
        add("ng-privacy", {"kcm_screenlocker", "kcm_app-permissions", "kcm_kwallet", "kcm_feedback", "kcm_firmware_security"});
        add("ng-system",
            {"kcm_users", "kcm_plasmalogin", "kcm_sddm", "kcm_access", "kcm_regionandlang", "kcm_clock", "kcm_powerdevilprofilesconfig", "kcm_updates",
             "kcm_smserver", "kcm_about-distro", "kcm_qtquicksettings", "kcm_debugsettings"});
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

// the category of a page in Settings NG, and its weight in it
inline Place placeOf(const KPluginMetaData &metaData)
{
    if (const auto known = pages().constFind(metaData.pluginId()); known != pages().constEnd()) {
        return *known;
    }
    QString kde = metaData.value(QStringLiteral("X-KDE-System-Settings-Parent-Category-V2"));
    if (kde.isEmpty()) {
        kde = metaData.value(QStringLiteral("X-KDE-System-Settings-Parent-Category"));
    }
    // (after the known ones, in KDE's own order)
    return Place{fromKdeCategory(kde), 1000 + metaData.value(QStringLiteral("X-KDE-Weight"), 100)};
}
}
