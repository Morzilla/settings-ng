/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "settings.h"

#include <KConfig>
#include <KConfigGroup>

#include <QKeySequence>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace NgAccess
{
namespace
{
const QString KWin = u"kwinrc"_s;
const QString Keys = u"kaccessrc"_s;
const QString Globals = u"kdeglobals"_s;
const QString Plugins = u"Plugins"_s;
const QString Keyboard = u"Keyboard"_s;
const QString Colours = u"Effect-colorblindnesscorrection"_s;
const QString Holds = u"StickyKeysLatch"_s;
// (the history knows them: see history/policy.cpp)
const QString Notes = u"NgAccess"_s;
const QString OnTrial = u"OnTrial"_s;

QString word(bool on)
{
    return on ? u"true"_s : u"false"_s;
}

Entry plugin(const QString &effect, bool on, bool usual)
{
    return {KWin, Plugins, effect + "Enabled"_L1, word(on), on == usual};
}

Entry key(const QString &group, const QString &name, bool on)
{
    return {Keys, group, name, word(on), !on};
}

QStringList filesOf(const QList<Entry> &entries)
{
    QStringList files;
    for (const Entry &entry : entries) {
        if (!files.contains(entry.file)) {
            files.append(entry.file);
        }
    }
    return files;
}
}

Settings read()
{
    // (read anew each time: others write them too)
    const KConfig kwin(KWin, KConfig::CascadeConfig);
    const KConfig access(Keys, KConfig::CascadeConfig);
    const KConfig globals(Globals, KConfig::CascadeConfig);
    const KConfig input(u"kcminputrc"_s, KConfig::CascadeConfig);
    Settings now;

    const KConfigGroup plugins = kwin.group(Plugins);
    now.zoom = plugins.readEntry("zoomEnabled", true);
    now.lens = plugins.readEntry("magnifierEnabled", false);
    now.invert = plugins.readEntry("invertEnabled", false);
    now.colours = plugins.readEntry("colorblindnesscorrectionEnabled", false);
    now.shake = plugins.readEntry("shakecursorEnabled", true);
    now.kind = kwin.group(Colours).readEntry("Mode", 0);
    // (KWin takes one it does not know for the first)
    now.kind = now.kind >= 0 && now.kind <= 3 ? now.kind : 0;
    now.strength = std::clamp(kwin.group(Colours).readEntry("Intensity", 1.0), 0.0, 1.0);
    now.zoomStep = kwin.group(u"Effect-zoom"_s).readEntry("ZoomFactor", 1.2);

    const KConfigGroup keyboard = access.group(Keyboard);
    now.sticky = keyboard.readEntry("StickyKeys", false);
    now.holds = keyboard.readEntry(Holds, true);
    now.slow = keyboard.readEntry("SlowKeys", false);
    now.slowDelay = keyboard.readEntry("SlowKeysDelay", 500);
    now.bounce = keyboard.readEntry("BounceKeys", false);
    now.bounceDelay = keyboard.readEntry("BounceKeysDelay", 500);
    now.mouse = access.group(u"Mouse"_s).readEntry("MouseKeys", false);
    now.flash = access.group(u"Bell"_s).readEntry("VisibleBell", false);

    now.animations = globals.group(u"KDE"_s).readEntry("AnimationDurationFactor", 1.0);
    now.pointerSize = input.group(u"Mouse"_s).readEntry("cursorSize", 24);
    now.repeats = input.group(Keyboard).readEntry("KeyRepeat", u"repeat"_s) == "repeat"_L1;

    const auto fixed = [&](const QList<Entry> &entries) {
        return std::any_of(entries.cbegin(), entries.cend(), [&](const Entry &entry) {
            const KConfig &config = entry.file == KWin ? kwin : entry.file == Keys ? access : globals;
            return config.group(entry.group).isEntryImmutable(entry.key);
        });
    };
    for (const QString &what : {u"zoom"_s, u"lens"_s, u"invert"_s, u"colours"_s, u"shake"_s, u"flash"_s, u"sticky"_s, u"slow"_s, u"bounce"_s, u"mouse"_s}) {
        if (fixed(entriesFor(what, true))) {
            now.locked.append(what);
        }
    }
    if (fixed(holdsOff())) {
        now.locked.append(u"holds"_s);
    }
    if (fixed(kindEntry(0))) {
        now.locked.append(u"kind"_s);
    }
    if (fixed(delayEntry(u"slow"_s, 0))) {
        now.locked.append(u"slowDelay"_s);
    }
    if (fixed(delayEntry(u"bounce"_s, 0))) {
        now.locked.append(u"bounceDelay"_s);
    }
    if (fixed(animationsEntry(1))) {
        now.locked.append(u"animations"_s);
    }
    return now;
}

bool write(const QList<Entry> &entries)
{
    bool done = true;
    for (const QString &file : filesOf(entries)) {
        QList<Entry> its;
        std::copy_if(entries.cbegin(), entries.cend(), std::back_inserter(its), [&file](const Entry &entry) {
            return entry.file == file;
        });
        KConfig config(file, KConfig::CascadeConfig);
        if (std::any_of(its.cbegin(), its.cend(), [&config](const Entry &entry) {
                return config.group(entry.group).isEntryImmutable(entry.key);
            })) {
            return false;
        }
        for (const Entry &entry : std::as_const(its)) {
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
        done = done && std::all_of(its.cbegin(), its.cend(), [&written](const Entry &entry) {
            return written.group(entry.group).readEntry(entry.key, entry.usual ? entry.value : QString()) == entry.value;
        });
    }
    return done;
}

QList<Entry> entriesFor(const QString &what, bool on)
{
    if (what == "zoom"_L1) {
        // (turned off, its keys go on working, as they do from the start; it takes the same ones as the lens)
        return {plugin(u"zoom"_s, true, true), plugin(u"magnifier"_s, false, false)};
    }
    if (what == "lens"_L1) {
        return {plugin(u"magnifier"_s, on, false), plugin(u"zoom"_s, !on, true)};
    }
    if (what == "invert"_L1) {
        return {plugin(u"invert"_s, on, false)};
    }
    if (what == "colours"_L1) {
        return {plugin(u"colorblindnesscorrection"_s, on, false)};
    }
    if (what == "shake"_L1) {
        return {plugin(u"shakecursor"_s, on, true)};
    }
    if (what == "flash"_L1) {
        // (in place of the sound. A note says that it was silenced here: the sound of who had none does not come back)
        const QString bell = u"Bell"_s, sound = u"SystemBell"_s, note = u"NgSilenced"_s;
        const KConfig access(Keys, KConfig::CascadeConfig);
        const KConfigGroup now = access.group(bell);
        QList<Entry> entries{key(bell, u"VisibleBell"_s, on)};
        if (on && now.readEntry(sound, true)) {
            entries += {{Keys, bell, sound, word(false), false}, key(bell, note, true)};
        } else if (!on && now.readEntry(note, false)) {
            entries += {{Keys, bell, sound, word(true), true}, key(bell, note, false)};
        }
        return entries;
    }
    if (what == "sticky"_L1) {
        return {key(Keyboard, u"StickyKeys"_s, on)};
    }
    if (what == "slow"_L1) {
        return {key(Keyboard, u"SlowKeys"_s, on)};
    }
    if (what == "bounce"_L1) {
        return {key(Keyboard, u"BounceKeys"_s, on)};
    }
    if (what == "mouse"_L1) {
        return {key(u"Mouse"_s, u"MouseKeys"_s, on)};
    }
    return {};
}

QList<Entry> stickyOff()
{
    // (KWin only lets go of a held key when told that none is to stay held)
    return QList<Entry>{key(Keyboard, u"StickyKeys"_s, false)} + holdsOff();
}

QList<Entry> holdsOff()
{
    return {{Keys, Keyboard, Holds, word(false), false}};
}

Entry trialNote(const QString &what)
{
    return {KWin, Notes, OnTrial, what, false};
}

QList<Entry> kindEntry(int kind)
{
    return {{KWin, Colours, u"Mode"_s, QString::number(kind), kind == 0}};
}

QList<Entry> delayEntry(const QString &what, int milliseconds)
{
    return {{Keys, Keyboard, what == "slow"_L1 ? u"SlowKeysDelay"_s : u"BounceKeysDelay"_s, QString::number(milliseconds), milliseconds == 500}};
}

QList<Entry> animationsEntry(double factor)
{
    return {{Globals, u"KDE"_s, u"AnimationDurationFactor"_s, QString::number(factor), factor == 1}};
}

namespace
{
QList<Kept> keepAll(const QList<Entry> &entries)
{
    QList<Kept> kept;
    for (const QString &file : filesOf(entries)) {
        // (the user's own file alone, to tell what is written in it from what comes from elsewhere)
        const KConfig own(file, KConfig::SimpleConfig);
        for (const Entry &entry : entries) {
            if (entry.file == file) {
                const KConfigGroup group = own.group(entry.group);
                kept.append({file, entry.group, entry.key, group.hasKey(entry.key), group.readEntry(entry.key, QString()), {entry}});
            }
        }
    }
    return kept;
}

enum Whose {
    Before, // it is as it was
    Tried,
    Others,
};
Whose whose(const KConfig &own, const Kept &one)
{
    const KConfigGroup group = own.group(one.group);
    const bool there = group.hasKey(one.key);
    const QString value = group.readEntry(one.key, QString());
    if (there == one.there && value == one.value) {
        return Before;
    }
    return std::any_of(one.tried.cbegin(), one.tried.cend(), [&](const Entry &entry) {
        return there ? value == entry.value : entry.usual;
    }) ? Tried : Others;
}
}

QList<Kept> keep(const QString &what)
{
    QList<Kept> kept = keepAll(entriesFor(what, true) + QList<Entry>{trialNote(what)});
    kept.last().there = false; // (one left by a trial that ended badly is not to come back)
    kept.last().value.clear();
    if (what == "colours"_L1) {
        kept += keepAll(kindEntry(0));
        kept.last().tried.clear(); // (which ones are tried is not known yet)
    } else if (what == "zoom"_L1 || what == "lens"_L1) {
        // (KWin writes it by itself, and starts both from it the next time)
        kept += keepAll({{KWin, u"Effect-zoom"_s, u"InitialZoom"_s, {}, false}});
        kept.last().byKWin = true;
    }
    return kept;
}

Kept keepHolds()
{
    return keepAll(holdsOff()).first();
}

void tryKind(QList<Kept> &kept, int kind)
{
    for (Kept &one : kept) {
        if (one.group == Colours) {
            one.tried += kindEntry(kind);
        }
    }
}

void forgetTrial()
{
    KConfig own(KWin, KConfig::SimpleConfig);
    KConfigGroup notes = own.group(Notes);
    if (notes.hasKey(OnTrial)) {
        notes.deleteEntry(OnTrial);
        if (!own.sync()) {
            own.markAsClean();
        }
    }
}

bool putBack(const QList<Kept> &kept)
{
    QStringList files;
    for (const Kept &one : kept) {
        if (!files.contains(one.file)) {
            files.append(one.file);
        }
    }
    bool done = true;
    for (const QString &file : std::as_const(files)) {
        KConfig own(file, KConfig::SimpleConfig);
        // (someone else has decided about the effects meanwhile: how large they are is theirs too)
        const bool decided = std::any_of(kept.cbegin(), kept.cend(), [&](const Kept &one) {
            return one.file == file && one.group == Plugins && whose(own, one) == Others;
        });
        QList<Kept> its;
        std::copy_if(kept.cbegin(), kept.cend(), std::back_inserter(its), [&](const Kept &one) {
            return one.file == file && (one.byKWin ? !decided && whose(own, one) != Before : whose(own, one) == Tried);
        });
        for (const Kept &one : std::as_const(its)) {
            KConfigGroup group = own.group(one.group);
            if (one.there) {
                group.writeEntry(one.key, one.value, KConfig::Notify);
            } else {
                group.deleteEntry(one.key, KConfig::Notify);
            }
        }
        if (!own.sync()) {
            own.markAsClean();
            done = false;
        }
    }
    return done;
}

QStringList caps(const QString &shortcut)
{
    const QKeySequence sequence = QKeySequence::fromString(shortcut, QKeySequence::PortableText);
    // (one that is pressed in two times is not told: nobody has such a one here)
    if (sequence.count() != 1 || sequence[0].key() == Qt::Key_unknown) {
        return {};
    }
    QStringList names;
    const Qt::KeyboardModifiers held = sequence[0].keyboardModifiers();
    for (const auto &[modifier, name] : {std::pair(Qt::MetaModifier, u"Meta"_s), std::pair(Qt::ControlModifier, u"Ctrl"_s), std::pair(Qt::AltModifier, u"Alt"_s),
                                         std::pair(Qt::ShiftModifier, QKeySequence(Qt::Key_Shift).toString(QKeySequence::NativeText))}) {
        if (held & modifier) {
            names.append(name);
        }
    }
    const Qt::Key key = sequence[0].key();
    // (the sign, not the hyphen: it is read on a key)
    names.append(key == Qt::Key_Minus ? u"\u2212"_s : QKeySequence(key).toString(QKeySequence::NativeText));
    return names;
}

QStringList keysOf(const QStringList &group, const QString &action, const QString &usual)
{
    const KConfig config(u"kglobalshortcutsrc"_s, KConfig::SimpleConfig);
    KConfigGroup its = config.group(group.value(0));
    for (const QString &inner : group.mid(1)) {
        its = its.group(inner);
    }
    // (the ones in use, KDE's own, the name; an app's actions have the ones in use alone)
    const QString now = its.hasKey(action) ? its.readEntry(action, QStringList()).value(0) : usual;
    const QStringList all = now.split(u'\t', Qt::SkipEmptyParts);
    for (const QString &one : all) {
        if (one != "none"_L1) {
            if (const QStringList names = caps(one); !names.isEmpty()) {
                return names;
            }
        }
    }
    return {};
}
}
