/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "effects.h"

#include <KConfig>
#include <KConfigGroup>
#include <KPluginMetaData>

#include <QStandardPaths>

#include <algorithm>
#include <functional>

using namespace Qt::StringLiterals;

namespace NgWindows
{
namespace
{
const QString KWin = u"kwinrc"_s;
const QString Plugins = u"Plugins"_s;
const QString Memory = u"LastEffect"_s;
const QString Folder = u"kwin/effects/plugins"_s;
// (whether it is on without a key depends on the graphics card: it is written, on or off, as KDE's page does)
const QString KdeBlur = u"blur"_s;

QString keyOf(const QString &effect)
{
    return effect + "Enabled"_L1;
}

// at the next start of KWin it would be otherwise
bool toWrite(const Effect &effect, bool on)
{
    return effect.enabled != on || (on && !effect.written && effect.id == KdeBlur);
}

Entry entryFor(const Effect &effect, bool on)
{
    return {KWin, Plugins, keyOf(effect.id), word(on), on == effect.standard && effect.id != KdeBlur};
}

// the one a press would turn on
const Effect *next(const QList<Effect> &effects, const QString &last)
{
    const std::initializer_list<std::function<bool(const Effect &)>> wishes{
        [](const Effect &one) { return one.locked; }, // (and on: the others at the next start would be one too many)
        [&last](const Effect &one) { return one.id == last; },
        [](const Effect &one) { return one.enabled && (one.written || one.id != KdeBlur); },
        [](const Effect &one) { return one.id != KdeBlur; },
        [](const Effect &) { return true; },
    };
    for (const auto &wish : wishes) {
        const auto found = std::ranges::find_if(effects, [&wish](const Effect &one) {
            return one.works && (one.enabled || !one.locked) && wish(one);
        });
        if (found != effects.cend()) {
            return &*found;
        }
    }
    return nullptr;
}
}

const QStringList EffectSwitches{u"wobbly"_s, u"dim"_s, u"blur"_s};

QStringList effectsBehind(const QString &what)
{
    if (what == "wobbly"_L1) {
        return {u"wobblywindows"_s};
    }
    if (what == "dim"_L1) {
        return {u"diminactive"_s};
    }
    if (what == "blur"_L1) {
        // (the names their plugins are installed with; with _x11, for the KWin that runs on X11)
        QStringList all{u"better_blur_dx"_s, u"forceblur"_s, u"forceblur_x11"_s, u"glass"_s, u"glass_x11"_s, u"blurplus"_s, u"better_blur"_s};
        // (and what is made from one of these keeps the word in its name: a new one comes out every few months)
        const QList<KPluginMetaData> others = KPluginMetaData::findPlugins(Folder, [&all](const KPluginMetaData &one) {
            return one.pluginId().contains(KdeBlur, Qt::CaseInsensitive) && one.pluginId() != KdeBlur && !all.contains(one.pluginId());
        });
        for (const KPluginMetaData &one : others) {
            all.append(one.pluginId());
        }
        return all << KdeBlur;
    }
    return {};
}

QList<Effect> effectsFor(const QString &what, const std::optional<Running> &running)
{
    const KConfig config(KWin, KConfig::CascadeConfig);
    const KConfigGroup plugins = config.group(Plugins);
    const QStringList ids = effectsBehind(what);
    // (KDE's own are inside KWin: only the others have a file)
    const QList<KPluginMetaData> files = ids.size() > 1 ? KPluginMetaData::findPlugins(Folder, [&ids](const KPluginMetaData &one) { return ids.contains(one.pluginId()); }) : QList<KPluginMetaData>();
    QList<Effect> all;
    for (const QString &id : ids) {
        const auto file = std::ranges::find(files, id, &KPluginMetaData::pluginId);
        const bool kde = id == ids.constLast();
        const QString key = keyOf(id);
        Effect one{.id = id};
        one.standard = file != files.cend() ? file->isEnabledByDefault() : id == KdeBlur;
        one.written = plugins.hasKey(key);
        one.enabled = plugins.readEntry(key, one.standard);
        one.locked = plugins.isEntryImmutable(key);
        one.here = running ? running->known.contains(id) : kde || file != files.cend();
        one.works = one.here && !(running && running->unsupported.contains(id));
        one.loaded = running ? running->loaded.contains(id) : one.here && one.enabled;
        all.append(one);
    }
    return all;
}

bool isOn(const QList<Effect> &effects)
{
    return std::ranges::any_of(effects, &Effect::loaded);
}

QString hindrance(const QList<Effect> &effects)
{
    if (isOn(effects)) {
        return std::ranges::any_of(effects, [](const Effect &one) { return one.loaded && one.locked; }) ? u"locked"_s : QString();
    }
    if (next(effects, {})) {
        return {};
    }
    return std::ranges::any_of(effects, &Effect::works) ? u"locked"_s : u"computer"_s;
}

Turn turnTo(const QString &what, bool on, const QList<Effect> &effects)
{
    Turn turn;
    if (on == isOn(effects) || !hindrance(effects).isEmpty()) {
        return turn;
    }
    if (on) {
        const Effect *its = next(effects, lastOf(what));
        turn.on = its->id;
        if (toWrite(*its, true)) {
            turn.entries.append(entryFor(*its, true));
        }
    }
    for (const Effect &one : effects) {
        if (one.loaded) {
            turn.off.append(one.id);
        }
    }
    for (const Effect &one : effects) {
        // (one that is not loaded now but would be at the next start goes too: what is chosen here is to last)
        if (one.here && one.id != turn.on && !one.locked && toWrite(one, false)) {
            turn.entries.append(entryFor(one, false));
            if (!on && one.id != turn.off.constFirst()) {
                turn.kept.append(keyOf(one.id));
            }
        }
    }
    if (!on && effects.size() > 1 && lastOf(what) != turn.off.constFirst()) {
        turn.entries.append({memoryFile(), Memory, what, turn.off.constFirst(), false});
    }
    return turn;
}

Turn leftOf(const Turn &wish, const QList<Effect> &effects)
{
    Turn turn;
    bool alone = true;
    for (const Effect &one : effects) {
        if (one.loaded && wish.off.contains(one.id) && !(one.written && one.enabled)) {
            turn.off.append(one.id);
        } else if (one.loaded) {
            alone = false;
        }
    }
    const auto its = std::ranges::find(effects, wish.on, &Effect::id);
    if (alone && its != effects.cend() && its->works && its->enabled) {
        turn.on = its->id;
    }
    return turn;
}

QString memoryFile()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation) + "/ng-settings/windowsrc"_L1;
}

QString lastOf(const QString &what)
{
    return KConfig(memoryFile(), KConfig::SimpleConfig).group(Memory).readEntry(what, QString());
}
}
