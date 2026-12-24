/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "soundthemes.h"

#include <KConfig>
#include <KConfigGroup>

#include <QCollator>
#include <QDir>
#include <QStandardPaths>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace NgSounds
{
namespace
{
const QString File = u"kdeglobals"_s;
const QString Group = u"Sounds"_s;
const QString Plain = u"freedesktop"_s;

bool write(const QString &key, const QString &value)
{
    KConfig config(File, KConfig::CascadeConfig);
    KConfigGroup group = config.group(Group);
    if (group.isEntryImmutable(key)) {
        return false;
    }
    group.writeEntry(key, value, KConfig::Notify);
    if (!config.sync()) {
        config.markAsClean(); // (or it would try again when it goes)
        return false;
    }
    return KConfig(File, KConfig::CascadeConfig).group(Group).readEntry(key, QString()) == value;
}
}

QList<Theme> themes()
{
    QList<Theme> all;
    QStringList seen;
    const QStringList folders = QStandardPaths::locateAll(QStandardPaths::GenericDataLocation, u"sounds"_s, QStandardPaths::LocateDirectory);
    for (const QString &folder : folders) {
        const QStringList names = QDir(folder).entryList(QDir::Dirs | QDir::Readable | QDir::NoDotAndDotDot);
        for (const QString &id : names) {
            if (seen.contains(id)) {
                continue;
            }
            seen.append(id);
            // (what the user has of a theme goes on top of the system's)
            KConfig config{QString()};
            QStringList files = QStandardPaths::locateAll(QStandardPaths::GenericDataLocation, "sounds/%1/index.theme"_L1.arg(id));
            std::ranges::reverse(files); // (the last one holds)
            config.addConfigSources(files);
            const KConfigGroup says = config.group(u"Sound Theme"_s);
            if (says.exists() && !says.readEntry("Hidden", false)) {
                all.append({.id = id, .name = says.readEntry("Name", id), .example = says.readEntry("Example", QString())});
            }
        }
    }
    QCollator collator;
    std::ranges::stable_sort(all, [&collator](const Theme &a, const Theme &b) {
        return (a.id == Plain) != (b.id == Plain) ? b.id == Plain : collator.compare(a.name, b.name) < 0;
    });
    return all;
}

Rules rules()
{
    const KConfig config(File, KConfig::CascadeConfig);
    const KConfigGroup group = config.group(Group);
    return {.on = group.readEntry("Enable", true),
            .theme = group.readEntry("Theme", u"ocean"_s),
            .onLocked = group.isEntryImmutable(u"Enable"_s),
            .themeLocked = group.isEntryImmutable(u"Theme"_s)};
}

bool setOn(bool on)
{
    return write(u"Enable"_s, on ? u"true"_s : u"false"_s);
}

bool setTheme(const QString &id)
{
    return write(u"Theme"_s, id);
}
}
