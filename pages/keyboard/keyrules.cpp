/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "keyrules.h"

#include "keymap.h"

#include <KConfig>
#include <KConfigGroup>

#include <algorithm>
#include <optional>

using namespace Qt::StringLiterals;

namespace
{
constexpr auto LayoutsFile = "kxkbrc"_L1;
constexpr auto LayoutsGroup = "Layout"_L1;
constexpr auto HeldFile = "kcminputrc"_L1;
constexpr auto HeldGroup = "Keyboard"_L1;

const QStringList &ours()
{
    static const QStringList keys{u"Use"_s, u"LayoutList"_s, u"VariantList"_s, u"DisplayNames"_s, u"Options"_s, u"ResetOldOptions"_s, u"SwitchMode"_s};
    return keys;
}

struct Entry {
    QString key;
    // none: no word about it
    std::optional<QString> value;
};

using NgKeyRules::Words;

// what the user's own file says, whatever the system's say
Words wordsOf(QLatin1StringView file, QLatin1StringView groupName)
{
    const KConfig config(file, KConfig::SimpleConfig);
    const KConfigGroup group = config.group(groupName);
    Words said;
    const QStringList keys = group.keyList();
    for (const QString &key : keys) {
        said.insert(key, group.readEntry(key, QString()));
    }
    return said;
}

void put(KConfig &config, KConfigGroup &group, const QList<Entry> &entries)
{
    for (const Entry &entry : entries) {
        if (group.isEntryImmutable(entry.key)) {
            continue;
        }
        if (entry.value) {
            group.writeEntry(entry.key, *entry.value, KConfig::Notify);
        } else if (group.hasKey(entry.key)) {
            group.revertToDefault(entry.key, KConfig::Notify);
        }
    }
    if (!config.sync()) {
        config.markAsClean(); // (or it would try again when it goes)
    }
}

// false: not all of it is there. What had gone through is taken back, but not what others have written meanwhile
bool write(QLatin1StringView file, QLatin1StringView groupName, const QList<Entry> &entries)
{
    KConfig config(file, KConfig::NoGlobals);
    KConfigGroup group = config.group(groupName);
    const Words said = wordsOf(file, groupName);
    const bool fixed = std::any_of(entries.cbegin(), entries.cend(), [&](const Entry &entry) {
        // (what is there already is not a change, whoever has fixed it)
        return group.isEntryImmutable(entry.key) && (entry.value ? group.readEntry(entry.key, QString()) != *entry.value : said.contains(entry.key));
    });
    if (fixed) {
        return false;
    }
    put(config, group, entries);
    // (what is told as done is there)
    const KConfig after(file, KConfig::NoGlobals);
    const KConfigGroup written = after.group(groupName);
    const Words now = wordsOf(file, groupName);
    const bool done = std::all_of(entries.cbegin(), entries.cend(), [&](const Entry &entry) {
        return entry.value ? written.readEntry(entry.key, QString()) == *entry.value : !now.contains(entry.key);
    });
    if (done) {
        return true;
    }
    const auto valueIn = [](const Words &words, const QString &key) {
        return words.contains(key) ? std::optional(words.value(key)) : std::nullopt;
    };
    QList<Entry> back;
    for (const Entry &entry : entries) {
        const auto before = valueIn(said, entry.key);
        if (before != entry.value && valueIn(now, entry.key) == entry.value) {
            back.append({entry.key, before});
        }
    }
    if (!back.isEmpty()) {
        KConfig again(file, KConfig::NoGlobals);
        KConfigGroup same = again.group(groupName);
        put(again, same, back);
    }
    return false;
}

// a list with nothing in it is no word at all, unless a system's file has one, that would come back in its place: that of
// another list of layouts
std::optional<QString> listOf(const QStringList &list, bool answered)
{
    const bool empty = std::all_of(list.cbegin(), list.cend(), [](const QString &one) {
        return one.isEmpty();
    });
    return empty && !answered ? std::nullopt : std::optional(list.join(u','));
}

// what else than a "caps:" option changes what Caps Lock is
bool isCapsLocks(const QString &option)
{
    return option.startsWith("caps:"_L1) || option == "ctrl:nocaps"_L1 || option == "ctrl:swapcaps"_L1 || option == "ctrl:hyper_capscontrol"_L1
        || option == "ctrl:grouptoggle_capscontrol"_L1 || option == "ctrl:swapcaps_hyper"_L1;
}
}

namespace NgKeyRules
{
System systemFromEnvironment()
{
    return {qEnvironmentVariable("XKB_DEFAULT_LAYOUT"), qEnvironmentVariable("XKB_DEFAULT_VARIANT"), qEnvironmentVariable("XKB_DEFAULT_OPTIONS")};
}

QList<Unit> unitsFrom(const QString &layouts, const QString &variants, const QString &labels)
{
    QList<Unit> units;
    const QStringList codes = layouts.split(u',');
    const QStringList kinds = variants.split(u',');
    const QStringList names = labels.split(u',');
    for (qsizetype i = 0; i < codes.size(); ++i) {
        const QString code = codes[i].trimmed();
        if (code.isEmpty() || code == "\\0"_L1) {
            continue;
        }
        units.append({code, kinds.value(i).trimmed(), names.value(i).trimmed()});
    }
    return units;
}

bool anyLatin(const QList<Unit> &units)
{
    return std::any_of(units.cbegin(), units.cbegin() + qMin<qsizetype>(units.size(), Most), [](const Unit &unit) {
        return NgKeymap::writesLatin(unit.layout, unit.variant);
    });
}

bool losesLatin(const QList<Unit> &before, const QList<Unit> &after)
{
    return anyLatin(before) && !anyLatin(after);
}

QStringList split(const QString &options)
{
    QStringList list;
    const QStringList all = options.split(u',', Qt::SkipEmptyParts);
    for (const QString &one : all) {
        const QString option = one.trimmed();
        if (!option.isEmpty() && option != "\\0"_L1 && !list.contains(option)) {
            list.append(option);
        }
    }
    return list;
}

Settings read(const System &system)
{
    Settings settings;
    {
        // (read from the disk each time: other programs write them too)
        const KConfig config(LayoutsFile, KConfig::NoGlobals);
        const KConfigGroup group = config.group(LayoutsGroup);
        settings.units = unitsFrom(group.readEntry("LayoutList", QString()), group.readEntry("VariantList", QString()), group.readEntry("DisplayNames", QString()));
        // (without ResetOldOptions KWin does not look at the options of the file)
        settings.options = split(group.readEntry("ResetOldOptions", false) ? group.readEntry("Options", QString()) : system.options);
        const QString mode = group.readEntry("SwitchMode", QString()).toLower();
        settings.switchMode = mode == "window"_L1 ? u"Window"_s : mode == "winclass"_L1 ? u"WinClass"_s : mode == "desktop"_L1 ? u"Desktop"_s : u"Global"_s;
        const auto fixed = [&group](std::initializer_list<const char *> keys) {
            return std::any_of(keys.begin(), keys.end(), [&group](const char *key) {
                return group.isEntryImmutable(key);
            });
        };
        if (fixed({"LayoutList", "VariantList", "Use"})) {
            settings.locked << u"layouts"_s;
        }
        if (fixed({"Options", "ResetOldOptions"})) {
            settings.locked << u"options"_s;
        }
        if (fixed({"SwitchMode"})) {
            settings.locked << u"switchMode"_s;
        }
    }
    const KConfig config(HeldFile, KConfig::NoGlobals);
    const KConfigGroup group = config.group(HeldGroup);
    // (as KWin: only "repeat" repeats)
    settings.held = group.readEntry("KeyRepeat", u"repeat"_s);
    settings.delay = group.readEntry("RepeatDelay", 600);
    settings.rate = group.readEntry("RepeatRate", 25.0);
    settings.numLock = group.readEntry("NumLock", 2);
    for (const QString &key : {u"KeyRepeat"_s, u"RepeatDelay"_s, u"RepeatRate"_s, u"NumLock"_s}) {
        if (group.isEntryImmutable(key)) {
            settings.locked << key;
        }
    }
    return settings;
}

QString inGroup(const QStringList &options, const QString &group)
{
    QStringList found;
    for (const QString &option : options) {
        if (option.startsWith(group + u':')) {
            found.append(option);
        }
    }
    return found.join(u',');
}

// "is": the options that go; the first of them leaves its place to the new one
static QStringList replaced(const QStringList &options, const QString &option, const auto &is)
{
    QStringList after;
    bool there = option.isEmpty();
    for (const QString &one : options) {
        if (!is(one)) {
            after.append(one);
        } else if (!there) {
            after.append(option);
            there = true;
        }
    }
    if (!there) {
        after.append(option);
    }
    return after;
}

QStringList withGroup(QStringList options, const QString &group, const QString &option)
{
    return replaced(options, option, [&group](const QString &one) {
        return one.startsWith(group + u':');
    });
}

QString capsLock(const QStringList &options)
{
    QStringList found;
    for (const QString &option : options) {
        if (isCapsLocks(option)) {
            found.append(option);
        }
    }
    if (found.isEmpty()) {
        return QString();
    }
    const QString all = found.join(u',');
    return all == "caps:escape"_L1 ? u"escape"_s : all == "ctrl:nocaps"_L1 || all == "caps:ctrl_modifier"_L1 ? u"ctrl"_s : all == "caps:none"_L1 ? u"none"_s : all;
}

QStringList withCapsLock(QStringList options, const QString &what)
{
    const QString option = what == "escape"_L1 ? u"caps:escape"_s : what == "ctrl"_L1 ? u"ctrl:nocaps"_s : what == "none"_L1 ? u"caps:none"_s : what;
    return replaced(options, option, isCapsLocks);
}

QString capsLockTakenBy(const QStringList &options)
{
    for (const QString &option : options) {
        if (option == "compose:caps"_L1) {
            return u"compose"_s;
        }
        if (option.startsWith("grp:"_L1) && option.contains("caps"_L1)) {
            return u"grp"_s;
        }
        if ((option.startsWith("lv3:"_L1) || option.startsWith("lv5:"_L1)) && option.contains("caps"_L1)) {
            return u"other"_s;
        }
    }
    return QString();
}

bool writeUnits(const QList<Unit> &units)
{
    QStringList layouts;
    QStringList variants;
    QStringList labels;
    for (const Unit &unit : units) {
        layouts.append(unit.layout);
        variants.append(unit.variant);
        labels.append(unit.label);
    }
    if (units.isEmpty()) {
        return false;
    }
    const KConfig config(LayoutsFile, KConfig::NoGlobals);
    const KConfigGroup group = config.group(LayoutsGroup);
    // ("Use" is for KDE's page, which shows the list as not in use without it)
    QList<Entry> entries{{u"Use"_s, u"true"_s},
                         {u"LayoutList"_s, layouts.join(u',')},
                         {u"VariantList"_s, listOf(variants, group.hasDefault("VariantList"))}};
    // (the letters on the panel's button, fixed by others, are no reason to refuse a language)
    if (!group.isEntryImmutable("DisplayNames")) {
        entries.append({u"DisplayNames"_s, listOf(labels, group.hasDefault("DisplayNames"))});
    }
    return write(LayoutsFile, LayoutsGroup, entries);
}

bool writeOptions(const QStringList &options, const System &system)
{
    // what would hold with no word of the user's
    KConfig config(LayoutsFile, KConfig::NoGlobals);
    config.setReadDefaults(true);
    const KConfigGroup group = config.group(LayoutsGroup);
    const bool none = split(group.readEntry("ResetOldOptions", false) ? group.readEntry("Options", QString()) : system.options).isEmpty();
    // (an empty list is a choice too, where the system has options of its own)
    const bool done = options.isEmpty() && none
        ? write(LayoutsFile, LayoutsGroup, {{u"Options"_s, std::nullopt}, {u"ResetOldOptions"_s, std::nullopt}})
        : write(LayoutsFile, LayoutsGroup, {{u"Options"_s, options.join(u',')}, {u"ResetOldOptions"_s, u"true"_s}});
    return done && read(system).options == split(options.join(u','));
}

bool writeSwitchMode(const QString &mode)
{
    return write(LayoutsFile, LayoutsGroup, {{u"SwitchMode"_s, mode}});
}

bool writeHeld(const QMap<QString, QString> &values)
{
    QList<Entry> entries;
    for (auto one = values.cbegin(); one != values.cend(); ++one) {
        entries.append({one.key(), one.value()});
    }
    return write(HeldFile, HeldGroup, entries);
}

Words words()
{
    Words said = wordsOf(LayoutsFile, LayoutsGroup);
    said.removeIf([](const auto &one) {
        return !ours().contains(one.key());
    });
    return said;
}

bool putBack(const Words &words)
{
    const Words now = NgKeyRules::words();
    QList<Entry> entries;
    for (const QString &key : ours()) {
        // (what is so already is left alone: someone else may have fixed it)
        if (now.contains(key) != words.contains(key) || now.value(key) != words.value(key)) {
            entries.append({key, words.contains(key) ? std::optional(words.value(key)) : std::nullopt});
        }
    }
    return write(LayoutsFile, LayoutsGroup, entries);
}
}
