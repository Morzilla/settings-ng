/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "notifysettings.h"

#include <KConfigGroup>

#include <functional>

using namespace Qt::StringLiterals;

namespace NotifySettings
{
const QString File = u"plasmanotifyrc"_s;

namespace
{
const QStringList Places{u"CloseToWidget"_s, u"TopLeft"_s, u"TopCenter"_s, u"TopRight"_s, u"BottomLeft"_s, u"BottomCenter"_s, u"BottomRight"_s};

KConfigGroup groupOf(const KConfig &config, const QStringList &path)
{
    KConfigGroup group = config.group(path.value(0));
    for (const QString &name : path.sliced(std::min<qsizetype>(1, path.size()))) {
        group = group.group(name);
    }
    return group;
}

QVariant valueOf(const KConfig &config, const Entry &entry)
{
    return groupOf(config, entry.group).readEntry(entry.key, entry.standard);
}

int placeOf(const QString &text)
{
    for (int i = 0; i < Places.size(); ++i) {
        if (Places.at(i).compare(text, Qt::CaseInsensitive) == 0) {
            return i;
        }
    }
    // (a number is taken too, as KDE does)
    bool number = false;
    const int place = text.toInt(&number);
    return number && place >= 0 && place < Places.size() ? place : NearTray;
}

QStringList lockedOf(const KConfig &config, const QStringList &all, const std::function<Entry(const QString &)> &find)
{
    QStringList locked;
    for (const QString &what : all) {
        const Entry entry = find(what);
        if (groupOf(config, entry.group).isEntryImmutable(entry.key)) {
            locked.append(what);
        }
    }
    return locked;
}
}

Entry entry(const QString &what)
{
    const QStringList silence{u"DoNotDisturb"_s};
    const QStringList shown{u"Notifications"_s};
    static const QHash<QString, Entry> all{
        {u"until"_s, {silence, u"Until"_s, QDateTime()}},
        {u"fullscreen"_s, {silence, u"WhenFullscreen"_s, true}},
        {u"sharing"_s, {silence, u"WhenScreenSharing"_s, true}},
        {u"mirrored"_s, {silence, u"WhenScreensMirrored"_s, true}},
        {u"urgent"_s, {shown, u"CriticalInDndMode"_s, true}},
        {u"position"_s, {shown, u"PopupPosition"_s, Places.at(NearTray)}},
        {u"timeout"_s, {shown, u"PopupTimeout"_s, 5000}},
        {u"badges"_s, {{u"Badges"_s}, u"InTaskManager"_s, true}},
    };
    return all.value(what);
}

Entry entryOf(const QString &sender, const QString &what)
{
    static const QHash<QString, std::pair<QString, bool>> all{
        {u"popups"_s, {u"ShowPopups"_s, true}},
        {u"dnd"_s, {u"ShowPopupsInDndMode"_s, false}},
        {u"history"_s, {u"ShowInHistory"_s, true}},
        {u"badges"_s, {u"ShowBadges"_s, true}},
    };
    const auto found = all.constFind(what);
    const qsizetype slash = sender.indexOf(u'/');
    if (found == all.cend() || slash < 0 || slash == sender.size() - 1) {
        return {};
    }
    return {{sender.startsWith("service/"_L1) ? u"Services"_s : u"Applications"_s, sender.sliced(slash + 1)}, found->first, found->second};
}

QVariantMap general(const KConfig &config)
{
    const QStringList all{u"until"_s, u"fullscreen"_s, u"sharing"_s, u"mirrored"_s, u"urgent"_s, u"position"_s, u"timeout"_s, u"badges"_s};
    QVariantMap map;
    for (const QString &what : all) {
        map.insert(what, valueOf(config, entry(what)));
    }
    map.insert(u"position"_s, placeOf(map.value(u"position"_s).toString()));
    map.insert(u"locked"_s, lockedOf(config, all, entry));
    return map;
}

QVariantMap behaviour(const KConfig &config, const QString &sender)
{
    const QStringList all{u"popups"_s, u"dnd"_s, u"history"_s, u"badges"_s};
    const auto find = [&sender](const QString &what) {
        return entryOf(sender, what);
    };
    QVariantMap map;
    for (const QString &what : all) {
        map.insert(what, valueOf(config, find(what)));
    }
    map.insert(u"locked"_s, lockedOf(config, all, find));
    return map;
}

bool write(const KSharedConfig::Ptr &config, const Entry &entry, const QVariant &value)
{
    if (entry.key.isEmpty()) {
        return false;
    }
    config->reparseConfiguration();
    KConfigGroup group = groupOf(*config, entry.group);
    if (group.isEntryImmutable(entry.key)) {
        return false;
    }
    const auto put = [&](const QVariant &wanted) {
        group.revertToDefault(entry.key, KConfig::Notify);
        if (wanted.isValid() && group.readEntry(entry.key, entry.standard) != wanted) {
            group.writeEntry(entry.key, wanted, KConfig::Notify);
        }
    };
    const KConfig own(File, KConfig::SimpleConfig);
    const QVariant before = groupOf(own, entry.group).hasKey(entry.key) ? valueOf(own, entry) : QVariant();
    put(value);
    const QString ours = group.readEntry(entry.key, QString());
    bool theirs = false;
    // (read again from the disk: what is told as done is there)
    if (config->sync()) {
        const KConfig written(File);
        const KConfig mine(File, KConfig::SimpleConfig);
        if (value.isValid() ? valueOf(written, entry) == value : !groupOf(mine, entry.group).hasKey(entry.key)) {
            return true;
        }
        theirs = groupOf(written, entry.group).readEntry(entry.key, QString()) != ours;
    }
    // (and not later either: the program goes on with this same object; what somebody else has written meanwhile stays)
    if (!theirs) {
        put(before);
        config->sync();
    }
    config->markAsClean();
    config->reparseConfiguration();
    return false;
}

Hours hours(const QDateTime &now, const QDateTime &until)
{
    const QTime Evening(20, 0);
    const QTime Morning(6, 0);
    // (to the minute, which is when the panel looks)
    const auto whole = [](QDateTime time) {
        time.setTime(QTime(time.time().hour(), time.time().minute()));
        return time;
    };
    Hours hours;
    const bool more = until > now && !isForGood(now, until);
    const QDateTime from = more ? until : now;
    hours.hour = whole(from.addSecs(3600));
    if (hours.hour <= whole(from)) {
        hours.hour = whole(from.addSecs(7200)); // (the hour that comes twice, in autumn: the file cannot say which)
    }
    hours.evening = QDateTime(now.date(), Evening);
    if (now.secsTo(hours.evening) < 1800) {
        hours.evening = {};
    }
    hours.morning = QDateTime(now.time() < Morning ? now.date() : now.date().addDays(1), Morning);
    hours.ever = whole(now.addYears(1));
    return hours;
}

bool isForGood(const QDateTime &now, const QDateTime &until)
{
    return now.daysTo(until) >= 100; // (as in Plasma's own icon)
}

bool isFromKeys(const QDateTime &until, const QDateTime &from, const QDateTime &to)
{
    // (a year from then; the file may keep the seconds only)
    return until.isValid() && until >= from.addYears(1).addSecs(-1) && until <= to.addYears(1);
}

QVariantMap panel(const KConfig &desktop)
{
    static const QHash<int, QString> edges{{3, u"top"_s}, {4, u"bottom"_s}, {5, u"left"_s}, {6, u"right"_s}}; // (Plasma::Types::Location)
    const KConfigGroup containments = desktop.group(u"Containments"_s);
    const QStringList ids = containments.groupList();
    for (const QString &id : ids) {
        const KConfigGroup containment = containments.group(id);
        const QString edge = edges.value(containment.readEntry("location", 0));
        if (edge.isEmpty()) {
            continue;
        }
        const KConfigGroup applets = containment.group(u"Applets"_s);
        const QStringList all = applets.groupList();
        for (const QString &applet : all) {
            const QString plugin = applets.group(applet).readEntry("plugin");
            if (plugin == "org.kde.plasma.systemtray"_L1 || plugin == "org.kde.plasma.notifications"_L1) {
                const QStringList order = containment.group(u"General"_s).readEntry("AppletOrder").split(u';', Qt::SkipEmptyParts);
                const qsizetype at = order.indexOf(applet);
                return {{u"edge"_s, edge}, {u"end"_s, at < 0 || at * 2 >= order.size() - 1}};
            }
        }
    }
    return {};
}
}
