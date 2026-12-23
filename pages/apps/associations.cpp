/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "associations.h"
#include "uses.h"

#include <KConfig>
#include <KConfigGroup>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QLockFile>
#include <QSaveFile>
#include <QStandardPaths>

#include <functional>

using namespace Qt::StringLiterals;
using NgHistory::ConfigFile;
using NgHistory::Value;

namespace Associations
{
namespace
{
const QString Default = u"Default Applications"_s;
const QString Added = u"Added Associations"_s;

QString inConfig(const QString &name)
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u'/' + name;
}

QStringList listOf(const Value &value)
{
    return value.deleted() ? QStringList() : NgHistory::unescaped(value.raw).split(u';', Qt::SkipEmptyParts);
}

Value valueOf(const QStringList &apps)
{
    return textValue(apps.join(u';') + u';');
}

QByteArray bytesOf(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

bool writeBytes(const QString &path, const QByteArray &bytes)
{
    QSaveFile file(ConfigFile::resolved(path));
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit();
}

// Nobody writes the file meanwhile (KConfig takes the same lock)
class Lock
{
public:
    explicit Lock(const QString &path)
        : m_file(ConfigFile::resolved(path) + ".lock"_L1)
        , m_held(QDir().mkpath(QFileInfo(path).path()) && m_file.tryLock(2000))
    {
    }
    explicit operator bool() const
    {
        return m_held;
    }

private:
    QLockFile m_file;
    bool m_held;
};

// the lines of a group that speak of a type, by any of its names
QStringList namesIn(const ConfigFile &file, const QString &group, const QString &type)
{
    QStringList names;
    const auto keys = file.groups().value(group);
    for (auto it = keys.cbegin(); it != keys.cend(); ++it) {
        if (it.key() == type || Uses::canonical(it.key()) == type) {
            names.append(it.key());
        }
    }
    return names;
}
}

Value textValue(const QString &text)
{
    QString raw = text;
    raw.replace(u'\\', "\\\\"_L1).replace(u'\n', "\\n"_L1).replace(u'\t', "\\t"_L1).replace(u'\r', "\\r"_L1);
    if (raw.startsWith(u' ')) {
        raw.replace(0, 1, "\\s"_L1);
    }
    if (raw.endsWith(u' ')) {
        raw.replace(raw.size() - 1, 1, "\\s"_L1);
    }
    return {.present = true, .options = {}, .raw = raw};
}

QString userList()
{
    return inConfig(u"mimeapps.list"_s);
}

QString chosen(const QString &type)
{
    ConfigFile file(userList());
    if (!file.load()) {
        return QString();
    }
    const QStringList names = namesIn(file, Default, type);
    for (const QString &name : names) {
        if (const QStringList apps = listOf(file.value(Default, name)); !apps.isEmpty()) {
            return apps.constFirst();
        }
    }
    return QString();
}

QStringList locked(const QStringList &types)
{
    // (with the lists of the system's folders, whose marks hold for the user's)
    const KConfig lists(u"mimeapps.list"_s, KConfig::NoGlobals, QStandardPaths::GenericConfigLocation);
    const KConfigGroup byDefault(&lists, Default), added(&lists, Added);
    QStringList fixed;
    for (const QString &type : types) {
        if (byDefault.isEntryImmutable(type) || added.isEntryImmutable(type)) {
            fixed.append(type);
        }
    }
    return fixed;
}

QString overruledBy(const QString &type)
{
    const QStringList desktops = qEnvironmentVariable("XDG_CURRENT_DESKTOP").toLower().split(u':', Qt::SkipEmptyParts);
    for (const QString &desktop : desktops) {
        const QString name = desktop + "-mimeapps.list"_L1;
        ConfigFile file(inConfig(name));
        if (file.load() && !namesIn(file, Default, type).isEmpty()) {
            return name;
        }
    }
    return QString();
}

namespace
{
bool changes(const Step::Key &key)
{
    return key.before != key.after;
}

bool change(const QString &path, Steps &done, const std::function<void(ConfigFile &, Step &)> &edit)
{
    const Lock lock(path);
    ConfigFile file(path);
    if (!lock || !file.load()) {
        return false;
    }
    Step step{.path = path, .file = {}, .existed = QFile::exists(path), .before = bytesOf(path), .after = {}, .keys = {}};
    edit(file, step);
    step.keys.removeIf([&file](const Step::Key &key) {
        return file.isImmutable(key.group, key.key);
    });
    for (auto &key : step.keys) {
        key.before = file.value(key.group, key.key);
        file.setValue(key.group, key.key, key.after);
    }
    if (step.keys.isEmpty()) {
        return true;
    }
    if (std::ranges::any_of(step.keys, changes)) {
        if (!file.save()) {
            return false;
        }
        step.after = file.text();
    } else {
        step.after = step.before;
    }
    step.file = ConfigFile::resolved(path);
    done.append(step);
    return true;
}
}

bool write(const QString &path, const QList<Entry> &entries, Steps &done)
{
    return change(path, done, [&entries](ConfigFile &, Step &step) {
        for (const Entry &entry : entries) {
            step.keys.append({.group = entry.group, .key = entry.key, .before = {}, .after = entry.value});
        }
    });
}

bool prefer(const QList<Wish> &wishes, Steps &done)
{
    const bool written = change(userList(), done, [&wishes](ConfigFile &file, Step &step) {
        for (const Wish &wish : wishes) {
            // (a line with another name of the type would say the contrary, and count as much)
            QStringList names = namesIn(file, Default, wish.type);
            if (!names.contains(wish.type)) {
                names.append(wish.type);
            }
            for (const QString &name : std::as_const(names)) {
                step.keys.append({.group = Default, .key = name, .before = {}, .after = valueOf({wish.app})});
            }
            QStringList apps = listOf(file.value(Added, wish.type));
            apps.removeAll(wish.app);
            apps.prepend(wish.app);
            step.keys.append({.group = Added, .key = wish.type, .before = {}, .after = valueOf(apps)});
        }
    });
    if (!written) {
        return false;
    }
    // (as KDE does: Konqueror shows these files in the app now, not in itself; nothing is lost if it cannot be written)
    QList<Entry> embed;
    for (const Wish &wish : wishes) {
        embed.append({u"EmbedSettings"_s, QString("embed-"_L1 + wish.type), textValue(u"false"_s)});
    }
    write(inConfig(u"filetypesrc"_s), embed, done);
    return true;
}

namespace
{
bool leadsElsewhere(const Step &step)
{
    return ConfigFile::resolved(step.path) != step.file;
}

void take(Step &step, const std::function<bool(const Step::Key &)> &gone)
{
    if (step.keys.removeIf(gone) > 0) {
        step.whole = false;
    }
}
}

Steps own(Steps steps, const Steps &newer)
{
    for (Step &step : steps) {
        take(step, [&](const Step::Key &key) {
            return std::ranges::any_of(newer, [&](const Step &other) {
                return other.file == step.file && std::ranges::any_of(other.keys, [&key](const Step::Key &its) {
                    return its.group == key.group && its.key == key.key;
                });
            });
        });
    }
    return steps;
}

void forget(const QList<Steps *> &changes)
{
    // (the newest change of a key says how it should be now)
    QHash<QStringList, bool> written;
    for (auto steps = changes.crbegin(); steps != changes.crend(); ++steps) {
        for (Step &step : **steps) {
            ConfigFile file(step.path);
            if (!file.load()) {
                continue;
            }
            const bool elsewhere = leadsElsewhere(step);
            take(step, [&](const Step::Key &key) {
                const QStringList id{step.file, key.group, key.key};
                if (!written.contains(id)) {
                    written.insert(id, elsewhere || file.value(key.group, key.key) != key.after);
                }
                return written.value(id);
            });
        }
    }
}

bool stands(const Steps &steps)
{
    if (steps.isEmpty() || leadsElsewhere(steps.constFirst())) {
        return false;
    }
    ConfigFile file(steps.constFirst().path);
    return file.load() && std::ranges::any_of(steps.constFirst().keys, [&file](const Step::Key &key) {
        return key.group != Added && changes(key) && file.value(key.group, key.key) == key.after;
    });
}

namespace
{
bool undoOne(const Step &step, QList<Step::Key> &back)
{
    if (leadsElsewhere(step) || std::ranges::none_of(step.keys, changes)) {
        return true;
    }
    const Lock lock(step.path);
    if (!lock) {
        return false;
    }
    if (step.whole && QFile::exists(step.path) && bytesOf(step.path) == step.after) {
        back = step.keys;
        return step.existed ? writeBytes(step.path, step.before) : QFile::remove(ConfigFile::resolved(step.path));
    }
    ConfigFile file(step.path);
    if (!file.load()) {
        return false;
    }
    for (const Step::Key &key : step.keys) {
        if (file.value(key.group, key.key) == key.after && changes(key)) {
            file.setValue(key.group, key.key, key.before);
            back.append(key);
        }
    }
    return back.isEmpty() || file.save();
}
}

Undone undo(Steps &steps, QStringList &types)
{
    QList<Step::Key> back;
    if (steps.isEmpty() || !undoOne(steps.constFirst(), back)) {
        return Undone::Nothing;
    }
    for (const Step::Key &key : std::as_const(back)) {
        if (key.group == Default) {
            types.append(key.key);
        }
    }
    steps.removeFirst();
    steps.removeIf([](const Step &step) {
        QList<Step::Key> others;
        return undoOne(step, others);
    });
    return steps.isEmpty() ? Undone::All : Undone::Partly;
}
}
