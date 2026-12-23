/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "pagevalues.h"
#include "themes.h"

#include <KConfigGroup>
#include <KDesktopFile>

#include <QFileInfo>
#include <QFont>
#include <QFontDatabase>
#include <QFontInfo>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

namespace PageValues
{
QVariantMap font()
{
    const QFont font = QFontDatabase::systemFont(QFontDatabase::GeneralFont);
    if (font.family().isEmpty() || font.pointSizeF() <= 0) {
        return {};
    }
    return {{u"kind"_s, u"font"_s}, {u"name"_s, font.family()}, {u"size"_s, font.pointSizeF()}};
}

QVariantMap shortcuts(const KConfig &config)
{
    // (as KDE's service of the shortcuts writes them: "now,proposed,name" for each action of a program, and for the apps,
    // under "services", only those that are not as proposed)
    int count = 0;
    const QStringList programs = config.groupList();
    for (const QString &program : programs) {
        if (program == "services"_L1) {
            const KConfigGroup services = config.group(program);
            const QStringList apps = services.groupList();
            for (const QString &app : apps) {
                const QStringList keys = services.group(app).keyList();
                count += int(std::count_if(keys.cbegin(), keys.cend(), [](const QString &key) {
                    return key != "_k_friendly_name"_L1;
                }));
            }
            continue;
        }
        const KConfigGroup group = config.group(program);
        const QStringList actions = group.keyList();
        for (const QString &action : actions) {
            const QStringList parts = group.readEntry(action, QStringList());
            const auto keys = [&parts](int at) {
                const QString text = parts.value(at).trimmed();
                return text == "none"_L1 ? QString() : text;
            };
            if (action != "_k_friendly_name"_L1 && parts.size() >= 3 && keys(0) != keys(1)) {
                ++count;
            }
        }
    }
    return {{u"kind"_s, u"shortcuts"_s}, {u"count"_s, count}};
}

QVariantMap browser(const QStringList &lists, const QStringList &folders)
{
    QStringList removed; // (by the lists seen so far: those that come after decide less)
    for (const QString &list : lists) {
        if (!QFileInfo::exists(list)) {
            continue;
        }
        const KConfig config(list, KConfig::SimpleConfig);
        // (without a default, the first of the apps added there is the one KDE uses)
        for (const char *name : {"Default Applications", "Added Associations"}) {
            const auto appsOf = [&config](const QString &group) {
                return config.group(group).readXdgListEntry("x-scheme-handler/https");
            };
            const QString group = QString::fromLatin1(name);
            if (group == "Added Associations"_L1) {
                if (list.endsWith("-mimeapps.list"_L1)) {
                    break; // (the list of one desktop has only the defaults)
                }
                removed += appsOf(u"Removed Associations"_s);
            }
            const QStringList apps = appsOf(group);
            for (const QString &app : apps) {
                if (removed.contains(app)) {
                    continue;
                }
                for (const QString &folder : folders) {
                    const QString file = folder + u'/' + app;
                    if (!app.contains(u'/') && QFileInfo::exists(file)) {
                        const KDesktopFile desktop(file);
                        if (desktop.desktopGroup().readEntry("Hidden", false)) {
                            break; // (taken away: as if it were in no folder)
                        }
                        const QString title = desktop.readName();
                        return title.isEmpty() ? QVariantMap() : QVariantMap{{u"kind"_s, u"browser"_s}, {u"name"_s, title}};
                    }
                }
            }
        }
    }
    return {};
}

QVariantMap browser()
{
    // (the order in which the lists are looked at, as the standard of the desktops says; not from KDE's own database of the
    // apps, which here could be made anew while everybody waits)
    QStringList names;
    const QStringList desktops = qEnvironmentVariable("XDG_CURRENT_DESKTOP").toLower().split(u':', Qt::SkipEmptyParts);
    for (const QString &desktop : desktops) {
        names.append(desktop + "-mimeapps.list"_L1);
    }
    names.append(u"mimeapps.list"_s);
    const QStringList folders = QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation);
    QStringList lists;
    for (const QStringList &places : {QStandardPaths::standardLocations(QStandardPaths::GenericConfigLocation), folders}) {
        for (const QString &place : places) {
            for (const QString &name : std::as_const(names)) {
                lists.append(place + u'/' + name);
            }
        }
    }
    return browser(lists, folders);
}

namespace
{
QVariantMap themeNamed(const QString &file, const QString &group)
{
    const QString name = file.isEmpty() ? QString() : KConfig(file, KConfig::SimpleConfig).group(group).readEntry("Name");
    return name.isEmpty() ? QVariantMap() : QVariantMap{{u"kind"_s, u"theme"_s}, {u"name"_s, name}};
}
}

QVariantMap icons()
{
    const QString icons = NgThemes::current().value(u"icons"_s);
    return icons.isEmpty() ? QVariantMap() : themeNamed(QStandardPaths::locate(QStandardPaths::GenericDataLocation, u"icons/"_s + icons + u"/index.theme"_s), u"Icon Theme"_s);
}

QVariantMap colours()
{
    return themeNamed(NgThemes::schemeFile(NgThemes::current().value(u"colours"_s)), u"General"_s);
}
}
