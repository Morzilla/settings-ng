/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "associations.h"
#include "uses.h"

#include <KConfig>
#include <KConfigGroup>

#include <QFile>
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
bool change(const QString &path, Steps &done, const std::function<void(ConfigFile &, Step &)> &edit)
{
    ConfigFile file(path);
    if (!file.load()) {
        return false;
    }
    Step step{.path = path, .existed = QFile::exists(path), .before = bytesOf(path), .after = {}, .keys = {}};
    edit(file, step);
    for (auto &key : step.keys) {
        key.before = file.value(key.group, key.key);
        file.setValue(key.group, key.key, key.after);
    }
    if (step.keys.isEmpty()) {
        return true;
    }
    if (!file.save()) {
        return false;
    }
    step.after = bytesOf(path);
    done.append(step);
    return true;
}
}

bool write(const QString &path, const QList<Entry> &entries, Steps &done)
{
    return change(path, done, [&entries](ConfigFile &file, Step &step) {
        for (const Entry &entry : entries) {
            if (file.value(entry.group, entry.key) != entry.value) {
                step.keys.append({.group = entry.group, .key = entry.key, .before = {}, .after = entry.value});
            }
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

bool stands(const Steps &steps)
{
    // (the first file is the one the change is about)
    if (steps.isEmpty()) {
        return false;
    }
    ConfigFile file(steps.constFirst().path);
    return file.load() && std::ranges::any_of(steps.constFirst().keys, [&file](const Step::Key &key) {
        return key.group != Added && key.before != key.after && file.value(key.group, key.key) == key.after;
    });
}

namespace
{
bool undoOne(const Step &step)
{
    if (QFile::exists(step.path) && bytesOf(step.path) == step.after) {
        return step.existed ? writeBytes(step.path, step.before) : QFile::remove(ConfigFile::resolved(step.path));
    }
    ConfigFile file(step.path);
    if (!file.load()) {
        return false;
    }
    bool changed = false;
    for (const Step::Key &key : step.keys) {
        if (file.value(key.group, key.key) == key.after && key.before != key.after) {
            file.setValue(key.group, key.key, key.before);
            changed = true;
        }
    }
    return !changed || file.save();
}
}

bool undo(const Steps &steps)
{
    // (the first file is the one that counts: the others follow if it could be put back)
    if (steps.isEmpty() || !undoOne(steps.constFirst())) {
        return false;
    }
    for (qsizetype i = 1; i < steps.size(); ++i) {
        undoOne(steps.at(i));
    }
    return true;
}
}
