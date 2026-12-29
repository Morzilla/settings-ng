/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "edges.h"

#include <KConfig>
#include <KConfigGroup>
#include <KPluginMetaData>

#include <QDir>
#include <QStandardPaths>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace NgWindows
{
namespace
{
const QString KWin = u"kwinrc"_s;
const QString Own = u"ElectricBorders"_s;
const QString None = u"none"_s;
constexpr int Nowhere = 9; // (KWin's ElectricNone, which KDE's page writes for an empty list)

const std::array<QString, Places> Names{u"Top"_s, u"TopRight"_s, u"Right"_s, u"BottomRight"_s, u"Bottom"_s, u"BottomLeft"_s, u"Left"_s, u"TopLeft"_s};

const QList<std::pair<QString, QString>> OwnActions{
    {u"desktop"_s, u"ShowDesktop"_s}, {u"lock"_s, u"LockScreen"_s}, {u"search"_s, u"KRunner"_s}, {u"activities"_s, u"ActivityManager"_s}, {u"launcher"_s, u"ApplicationLauncher"_s},
};

struct List {
    QString group;
    QString key;
    QList<int> usual;
};
List listOf(const QString &action)
{
    if (action == "overview"_L1) {
        return {u"Effect-overview"_s, u"BorderActivate"_s, {TopLeft}};
    }
    if (action == "grid"_L1) {
        return {u"Effect-overview"_s, u"GridBorderActivate"_s, {}};
    }
    if (action == "all"_L1) {
        return {u"Effect-windowview"_s, u"BorderActivateAll"_s, {}};
    }
    if (action == "current"_L1) {
        return {u"Effect-windowview"_s, u"BorderActivate"_s, {}};
    }
    if (action == "class"_L1) {
        return {u"Effect-windowview"_s, u"BorderActivateClass"_s, {}};
    }
    if (action == "switch"_L1) {
        return {u"TabBox"_s, u"BorderActivate"_s, {}};
    }
    if (action == "switch2"_L1) {
        return {u"TabBox"_s, u"BorderAlternativeActivate"_s, {}};
    }
    if (action.startsWith("effect/"_L1)) {
        return {"Effect-"_L1 + action.mid(7), u"BorderActivate"_s, {}};
    }
    if (action.startsWith("script/"_L1)) {
        return {"Script-"_L1 + action.mid(7), u"BorderActivate"_s, {}};
    }
    return {};
}

QList<int> placesOf(const KConfig &config, const List &list)
{
    // (one place may come up twice, and the "nowhere" among true ones)
    QList<int> places;
    const QList<int> written = config.group(list.group).readEntry(list.key, list.usual);
    for (const int place : written) {
        if (place >= 0 && place < Places && !places.contains(place)) {
            places.append(place);
        }
    }
    return places;
}

QString ownWord(const QString &action)
{
    const auto found = std::ranges::find(OwnActions, action, &std::pair<QString, QString>::first);
    return found != OwnActions.cend() ? found->second : u"None"_s;
}

QString ownAction(const QString &word)
{
    const auto found = std::ranges::find_if(OwnActions, [&word](const auto &one) {
        return one.second.compare(word, Qt::CaseInsensitive) == 0;
    });
    return found != OwnActions.cend() ? found->first : None;
}

// the effects or the scripts that say they want a corner
QList<KPluginMetaData> wanting(const QString &folder)
{
    QList<KPluginMetaData> all;
    QStringList seen;
    const QStringList roots = QStandardPaths::locateAll(QStandardPaths::GenericDataLocation, folder, QStandardPaths::LocateDirectory);
    for (const QString &root : roots) {
        const QStringList each = QDir(root).entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
        for (const QString &one : each) {
            const QString file = root + u'/' + one + "/metadata.json"_L1;
            if (seen.contains(one) || !QFile::exists(file)) {
                continue;
            }
            seen.append(one);
            if (const auto data = KPluginMetaData::fromJsonFile(file); data.isValid() && data.value(u"X-KWin-Border-Activate"_s, false)) {
                all.append(data);
            }
        }
    }
    return all;
}
}

QList<Action> actions()
{
    const KConfig config(KWin, KConfig::CascadeConfig);
    const KConfigGroup plugins = config.group(u"Plugins"_s);
    const bool overview = plugins.readEntry("overviewEnabled", true);
    const bool present = plugins.readEntry("windowviewEnabled", true);
    // (with the focus under the pointer there is no list to go through)
    const QString focus = config.group(u"Windows"_s).readEntry("FocusPolicy", QString());
    const bool tabs = focus.compare("FocusUnderMouse"_L1, Qt::CaseInsensitive) != 0 && focus.compare("FocusStrictlyUnderMouse"_L1, Qt::CaseInsensitive) != 0;

    QList<Action> all{{.id = None, .owner = {}, .name = {}}};
    for (const auto &[id, word] : OwnActions) {
        all.append({.id = id, .owner = {}, .name = {}});
    }
    all += {
        {.id = u"overview"_s, .owner = u"overview"_s, .name = {}, .on = overview},
        {.id = u"grid"_s, .owner = u"overview"_s, .name = {}, .on = overview},
        {.id = u"all"_s, .owner = u"windowview"_s, .name = {}, .on = present},
        {.id = u"current"_s, .owner = u"windowview"_s, .name = {}, .on = present},
        {.id = u"class"_s, .owner = u"windowview"_s, .name = {}, .on = present},
        {.id = u"switch"_s, .owner = {}, .name = {}, .on = tabs},
        {.id = u"switch2"_s, .owner = {}, .name = {}, .on = tabs},
    };
    for (const auto &[folder, kind] : {std::pair(u"kwin/effects"_s, "effect/"_L1), std::pair(u"kwin/scripts"_s, "script/"_L1)}) {
        const QList<KPluginMetaData> found = wanting(folder);
        for (const KPluginMetaData &one : found) {
            all.append({.id = kind + one.pluginId(), .owner = one.pluginId(), .name = one.name(), .on = plugins.readEntry(one.pluginId() + "Enabled"_L1, one.isEnabledByDefault())});
        }
    }
    for (Action &action : all) {
        if (const List list = listOf(action.id); !list.group.isEmpty()) {
            action.locked = config.group(list.group).isEntryImmutable(list.key);
        }
    }
    return all;
}

std::array<Corner, Places> corners(const QList<Action> &actions)
{
    const KConfig config(KWin, KConfig::CascadeConfig);
    std::array<Corner, Places> all;
    for (int place = 0; place < Places; ++place) {
        const KConfigGroup own = config.group(Own);
        all[place].locked = own.isEntryImmutable(Names[place]);
        if (const QString action = ownAction(own.readEntry(Names[place], QString())); action != None) {
            all[place].actions.append(action);
        }
    }
    for (const Action &action : actions) {
        const List list = listOf(action.id);
        if (list.group.isEmpty()) {
            continue;
        }
        const QList<int> places = placesOf(config, list);
        for (const int place : places) {
            (action.on ? all[place].actions : all[place].asleep).append(action.id);
            all[place].locked = all[place].locked || (action.on && action.locked);
        }
    }
    return all;
}

QList<Entry> entriesFor(Place place, const QString &wanted, const QList<Action> &actions)
{
    const KConfig config(KWin, KConfig::CascadeConfig);
    QList<Entry> entries;
    const QString own = ownWord(wanted);
    if (ownWord(ownAction(config.group(Own).readEntry(Names[place], QString()))) != own) {
        entries.append({KWin, Own, Names[place], own, own == "None"_L1});
    }
    for (const Action &action : actions) {
        const List list = listOf(action.id);
        if (list.group.isEmpty() || (!action.on && action.id != wanted)) {
            continue;
        }
        QList<int> places = placesOf(config, list);
        if (places.contains(place) == (action.id == wanted)) {
            continue;
        }
        action.id == wanted ? places.append(place) : void(places.removeAll(place));
        QStringList words;
        for (const int one : std::as_const(places)) {
            words.append(QString::number(one));
        }
        entries.append({KWin, list.group, list.key, words.isEmpty() ? QString::number(Nowhere) : words.join(u','), std::ranges::is_permutation(places, list.usual)});
    }
    return entries;
}

QStringList effectsIn(const Steps &steps)
{
    QStringList effects;
    for (const Step &step : steps) {
        if (step.group.startsWith("Effect-"_L1) && !effects.contains(step.group.mid(7))) {
            effects.append(step.group.mid(7));
        }
    }
    return effects;
}
}
