/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "rules.h"
#include "../access/settings.h"

#include <KConfig>
#include <KConfigGroup>

#include <QKeySequence>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace NgWindows
{
namespace
{
const QString KWin = u"kwinrc"_s;
const QString Globals = u"kdeglobals"_s;
const QString Kde = u"KDE"_s;
const QString Windows = u"Windows"_s;
const QString TabBox = u"TabBox"_s;

// The words of a choice are taken by KWin in any case, and what it does not know is its default
QString oneOf(const QStringList &known, const QString &value)
{
    const auto found = std::ranges::find_if(known, [&value](const QString &one) {
        return one.compare(value, Qt::CaseInsensitive) == 0;
    });
    return found != known.cend() ? *found : known.constFirst();
}

const QStringList Focus{u"ClickToFocus"_s, u"FocusFollowsMouse"_s, u"FocusUnderMouse"_s, u"FocusStrictlyUnderMouse"_s};
const QStringList Placements{u"Centered"_s, u"Smart"_s, u"UnderMouse"_s, u"Maximizing"_s, u"ZeroCornered"_s, u"Random"_s, u"OnMainWindow"_s, u"NoPlacement"_s};
// (these are taken as they are written, and one it does not know does nothing)
const QStringList TitleClicks{u"Nothing"_s, u"Maximize"_s, u"Minimize"_s, u"Maximize (vertical only)"_s, u"Maximize (horizontal only)"_s, u"Lower"_s, u"Close"_s, u"OnAllDesktops"_s, u"Move"_s, u"Resize"_s};
}

QString word(bool on)
{
    return on ? u"true"_s : u"false"_s;
}

QList<Entry> entriesFor(const QString &what, const QString &value)
{
    if (what == "oneClick"_L1) {
        return {{Globals, Kde, u"SingleClick"_s, value, value == word(false)}};
    }
    if (what == "animations"_L1) {
        return {{Globals, Kde, u"AnimationDurationFactor"_s, value, value.toDouble() == 1}};
    }
    if (what == "top"_L1) {
        return {{KWin, Windows, u"ElectricBorderMaximize"_s, value, value == word(true)}};
    }
    if (what == "side"_L1) {
        return {{KWin, Windows, u"ElectricBorderTiling"_s, value, value == word(true)}};
    }
    if (what == "titleClick"_L1) {
        return {{KWin, Windows, u"TitlebarDoubleClickCommand"_s, value, value == "Maximize"_L1}};
    }
    if (what == "focus"_L1) {
        return {{KWin, Windows, u"FocusPolicy"_s, value, value == Focus.constFirst()}};
    }
    if (what == "raise"_L1) {
        return {{KWin, Windows, u"AutoRaise"_s, value, value == word(false)}};
    }
    if (what == "placement"_L1) {
        return {{KWin, Windows, u"Placement"_s, value, value == Placements.constFirst()}};
    }
    if (what == "minimized"_L1) {
        return {{KWin, TabBox, u"MinimizedMode"_s, value, value == "0"_L1}};
    }
    if (what == "otherDesktops"_L1) {
        return {{KWin, TabBox, u"DesktopMode"_s, value, value == "1"_L1}};
    }
    if (what == "layout"_L1) {
        return {{KWin, TabBox, u"LayoutName"_s, value, value == "thumbnail_grid"_L1}};
    }
    if (what == "layoutShown"_L1) {
        return {{KWin, TabBox, u"ShowTabBox"_s, value, value == word(true)}};
    }
    return {};
}

Settings read()
{
    // (read anew each time: others write them too)
    const KConfig kwin(KWin, KConfig::CascadeConfig);
    const KConfig globals(Globals, KConfig::CascadeConfig);
    const KConfigGroup kde = globals.group(Kde);
    const KConfigGroup windows = kwin.group(Windows);
    const KConfigGroup tabs = kwin.group(TabBox);
    Settings now;
    now.oneClick = kde.readEntry("SingleClick", false);
    now.animations = std::max(0.0, kde.readEntry("AnimationDurationFactor", 1.0));
    now.top = windows.readEntry("ElectricBorderMaximize", true);
    now.side = windows.readEntry("ElectricBorderTiling", true);
    const QString click = windows.readEntry("TitlebarDoubleClickCommand", u"Maximize"_s);
    now.titleClick = TitleClicks.contains(click) ? click : TitleClicks.constFirst();
    now.focus = oneOf(Focus, windows.readEntry("FocusPolicy", QString()));
    now.raise = windows.readEntry("AutoRaise", false);
    now.placement = oneOf(Placements, windows.readEntry("Placement", QString()));
    now.atEdges = windows.readEntry("ElectricBorders", 0);
    now.overFull = kwin.group(u"ScreenEdges"_s).readEntry("RemainActiveOnFullscreen", false);
    now.layout = tabs.readEntry("LayoutName", u"thumbnail_grid"_s);
    now.layoutShown = tabs.readEntry("ShowTabBox", true);
    now.minimized = tabs.readEntry("MinimizedMode", 0);
    now.otherDesktops = tabs.readEntry("DesktopMode", 1);

    for (const QString &what : {u"oneClick"_s, u"animations"_s, u"top"_s, u"side"_s, u"titleClick"_s, u"focus"_s, u"raise"_s, u"placement"_s, u"layout"_s, u"layoutShown"_s, u"minimized"_s, u"otherDesktops"_s}) {
        const Entry entry = entriesFor(what, {}).constFirst();
        if ((entry.file == KWin ? kwin : globals).group(entry.group).isEntryImmutable(entry.key)) {
            now.locked.append(what);
        }
    }
    // (KWin keeps them there: what it could not write would be gone at the next login)
    if (const KConfigGroup desktops = kwin.group(u"Desktops"_s); desktops.isImmutable() || desktops.isEntryImmutable("Number")) {
        now.locked.append(u"desktops"_s);
    }
    return now;
}

bool isLocked(const QString &file, const QString &group, const QString &key)
{
    return KConfig(file, KConfig::CascadeConfig).group(group).isEntryImmutable(key);
}

bool isLocked(const QList<Entry> &entries)
{
    return std::ranges::any_of(entries, [](const Entry &entry) {
        return isLocked(entry.file, entry.group, entry.key);
    });
}

namespace
{
QStringList filesOf(const auto &list)
{
    QStringList files;
    for (const auto &one : list) {
        if (!files.contains(one.file)) {
            files.append(one.file);
        }
    }
    return files;
}

void take(Step &step, const KConfig &own, bool &there, QString &value)
{
    const KConfigGroup group = own.group(step.group);
    there = group.hasKey(step.key);
    value = group.readEntry(step.key, QString());
}
}

bool write(const QList<Entry> &entries, Steps &done)
{
    if (isLocked(entries)) {
        return false;
    }
    Steps steps;
    const QStringList files = filesOf(entries);
    for (const QString &file : files) {
        // (the user's own file alone tells what is written in it from what comes from elsewhere)
        const KConfig own(file, KConfig::SimpleConfig);
        for (const Entry &entry : entries) {
            if (entry.file == file) {
                Step step{.file = file, .group = entry.group, .key = entry.key, .was = false, .before = {}, .is = false, .after = {}};
                take(step, own, step.was, step.before);
                steps.append(step);
            }
        }
    }
    bool well = true;
    for (const QString &file : files) {
        KConfig config(file, KConfig::CascadeConfig);
        for (const Entry &entry : entries) {
            if (entry.file != file) {
                continue;
            }
            KConfigGroup group = config.group(entry.group);
            if (entry.usual && !group.hasDefault(entry.key)) {
                group.revertToDefault(entry.key, KConfig::Notify);
            } else {
                group.writeEntry(entry.key, entry.value, KConfig::Notify);
            }
        }
        if (!config.sync()) {
            config.markAsClean(); // (or it would try again when it goes)
        }
        // (what is told as done is there)
        const KConfig written(file, KConfig::CascadeConfig);
        well = well && std::ranges::all_of(entries, [&](const Entry &entry) {
            return entry.file != file || written.group(entry.group).readEntry(entry.key, entry.usual ? entry.value : QString()) == entry.value;
        });
        const KConfig own(file, KConfig::SimpleConfig);
        for (Step &step : steps) {
            if (step.file == file) {
                take(step, own, step.is, step.after);
            }
        }
    }
    if (!well) {
        undo(steps);
        return false;
    }
    done += steps;
    return true;
}

bool stands(const Step &step)
{
    const KConfig own(step.file, KConfig::SimpleConfig);
    const KConfigGroup group = own.group(step.group);
    return group.hasKey(step.key) == step.is && group.readEntry(step.key, QString()) == step.after;
}

bool undo(const Steps &steps)
{
    bool well = true;
    const QStringList files = filesOf(steps);
    for (const QString &file : files) {
        KConfig own(file, KConfig::SimpleConfig);
        for (const Step &step : steps) {
            if (step.file != file || !stands(step)) {
                continue;
            }
            KConfigGroup group = own.group(step.group);
            if (step.was) {
                group.writeEntry(step.key, step.before, KConfig::Notify);
            } else {
                group.deleteEntry(step.key, KConfig::Notify);
            }
        }
        if (!own.sync()) {
            own.markAsClean();
            well = false;
        }
    }
    return well;
}

QList<QStringList> shortcutsOf(const QString &action, const QString &usual)
{
    const KConfig own(u"kglobalshortcutsrc"_s, KConfig::SimpleConfig);
    const KConfigGroup kwin = own.group(u"kwin"_s);
    // (the ones in use, KDE's own, the name)
    const QString now = kwin.hasKey(action) ? kwin.readEntry(action, QStringList()).value(0) : usual;
    QList<QStringList> all;
    const QStringList each = now.split(u'\t', Qt::SkipEmptyParts);
    for (const QString &one : each) {
        if (one != "none"_L1) {
            if (QStringList names = NgAccess::caps(one); !names.isEmpty()) {
                // (as they are drawn on the keys)
                for (const auto &[key, sign] : {std::pair(Qt::Key_Left, u"\u2190"_s), std::pair(Qt::Key_Up, u"\u2191"_s), std::pair(Qt::Key_Right, u"\u2192"_s), std::pair(Qt::Key_Down, u"\u2193"_s)}) {
                    if (names.constLast() == QKeySequence(key).toString(QKeySequence::NativeText)) {
                        names.last() = sign;
                    }
                }
                all.append(names);
            }
        }
    }
    return all;
}
}
