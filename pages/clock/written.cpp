/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "written.h"

#include <KConfig>
#include <KConfigGroup>

#include <QLocale>
#include <QStandardPaths>

#include <unicode/locid.h>

using namespace Qt::StringLiterals;

namespace
{
QString configPath(const QString &file)
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u'/' + file;
}

// "it_IT.UTF-8" as "it_IT"
QString bare(const QString &name)
{
    return name.section(u'.', 0, 0).section(u'@', 0, 0);
}

void readClock(const KConfigGroup &group, NgWritten::PanelClock &clock)
{
    if (group.readEntry("plugin") == "org.kde.plasma.digitalclock"_L1) {
        clock.there = true;
        const KConfigGroup look = group.group(u"Configuration"_s).group(u"Appearance"_s);
        const QStringList chosen = look.readEntry("selectedTimeZones", QStringList());
        for (const QString &city : chosen) {
            if (city != "Local"_L1 && !clock.cities.contains(city.toLatin1())) {
                clock.cities.append(city.toLatin1());
            }
        }
        // (0: twelve, 1: as the region, 2: twenty-four; with two clocks the first that has a choice of its own)
        if (const int own = look.readEntry("use24hFormat", 1); clock.hours == 0 && own != 1) {
            clock.hours = own == 0 ? 12 : 24;
        }
        return;
    }
    // (a clock may be inside another widget: the system tray)
    const QStringList inner = group.groupList();
    for (const QString &name : inner) {
        if (name != "Configuration"_L1) {
            readClock(group.group(name), clock);
        }
    }
}
}

QString NgWritten::panelFile()
{
    return configPath(u"plasma-org.kde.plasma.desktop-appletsrc"_s);
}

QString NgWritten::regionFile()
{
    return configPath(u"plasma-localerc"_s);
}

NgWritten::Region NgWritten::region()
{
    Region region;
    for (const char *name : {"LC_ALL", "LC_TIME", "LANG"}) {
        if (region.now = bare(qEnvironmentVariable(name)); !region.now.isEmpty()) {
            break;
        }
    }
    const KConfig config(regionFile(), KConfig::SimpleConfig);
    const KConfigGroup formats = config.group(u"Formats"_s);
    const QString chosen = bare(formats.readEntry("LC_TIME", formats.readEntry("LANG", QString())));
    if (!chosen.isEmpty() && chosen != region.now) {
        region.later = chosen;
    }
    return region;
}

QString NgWritten::regionName(const QString &region)
{
    if (region.isEmpty() || region == "C"_L1 || region == "POSIX"_L1) {
        return {};
    }
    const icu::Locale in(QLocale().name().toLatin1().constData());
    const icu::Locale one(region.toLatin1().constData());
    icu::UnicodeString name;
    one.getDisplayCountry(in, name);
    if (name.isEmpty()) {
        one.getDisplayLanguage(in, name);
    }
    return QStringView(name.getBuffer(), name.length()).toString();
}

NgWritten::PanelClock NgWritten::panelClock()
{
    PanelClock clock;
    const KConfig config(panelFile(), KConfig::SimpleConfig);
    const KConfigGroup containments = config.group(u"Containments"_s);
    const QStringList all = containments.groupList();
    for (const QString &one : all) {
        const KConfigGroup applets = containments.group(one).group(u"Applets"_s);
        const QStringList inside = applets.groupList();
        for (const QString &applet : inside) {
            readClock(applets.group(applet), clock);
        }
    }
    return clock;
}
