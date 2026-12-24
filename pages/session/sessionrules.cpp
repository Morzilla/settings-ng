/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "sessionrules.h"

#include <KConfig>
#include <KConfigGroup>

#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace NgSession
{
namespace
{
const QString File = u"ksmserverrc"_s;
const QString General = u"General"_s;
const QString Mode = u"loginMode"_s;
const QString Ask = u"confirmLogout"_s;
const QString Never = u"excludeApps"_s;

const QList<std::pair<QString, QString>> &modes()
{
    static const QList<std::pair<QString, QString>> all{{u"previous"_s, u"restorePreviousLogout"_s}, {u"saved"_s, u"restoreSavedSession"_s}, {u"empty"_s, u"emptySession"_s}};
    return all;
}

QString own(const QString &key, bool &there)
{
    const KConfig config(File, KConfig::SimpleConfig);
    there = config.group(General).hasKey(key);
    return config.group(General).readEntry(key, QString());
}

bool write(const QString &key, const QString &value, KeyStep &done)
{
    KConfig config(File, KConfig::CascadeConfig);
    if (config.group(General).isEntryImmutable(key)) {
        return false;
    }
    KeyStep step{.key = key, .was = false, .before = {}, .after = value};
    step.before = own(key, step.was);
    config.group(General).writeEntry(key, value, KConfig::Notify);
    if (!config.sync()) {
        config.markAsClean(); // (or it would try again when it goes)
        return false;
    }
    if (KConfig(File, KConfig::CascadeConfig).group(General).readEntry(key, QString()) != value) {
        return false;
    }
    done = step;
    return true;
}
}

Rules rules()
{
    // (read anew each time: others write it too)
    const KConfig config(File, KConfig::CascadeConfig);
    const KConfigGroup general = config.group(General);
    Rules now;
    // Anything else in its place (Fedora writes "default") is none of Plasma's words, and then it writes down nothing
    // when one leaves: nothing opens again
    now.mode = u"empty"_s;
    const QString mode = general.readEntry(Mode, modes().constFirst().second);
    for (const auto &[ours, its] : modes()) {
        if (mode == its) {
            now.mode = ours;
        }
    }
    now.ask = general.readEntry(Ask, true);
    static const QRegularExpression between(u"[,:]"_s); // (KDE's own)
    const QStringList never = general.readEntry(Never, QString()).split(between, Qt::SkipEmptyParts);
    for (const QString &app : never) {
        if (!app.trimmed().isEmpty() && !now.never.contains(app.trimmed())) {
            now.never.append(app.trimmed());
        }
    }
    now.modeLocked = general.isEntryImmutable(Mode);
    now.askLocked = general.isEntryImmutable(Ask);
    now.neverLocked = general.isEntryImmutable(Never);
    return now;
}

bool setMode(const QString &mode, KeyStep &done)
{
    for (const auto &[ours, its] : modes()) {
        if (mode == ours) {
            return write(Mode, its, done);
        }
    }
    return false;
}

bool setAsk(bool ask, KeyStep &done)
{
    return write(Ask, ask ? u"true"_s : u"false"_s, done);
}

bool setNever(const QStringList &apps, KeyStep &done)
{
    return write(Never, apps.join(u','), done);
}

bool isNever(const QStringList &list, const QString &app, const ProgramOf &programOf)
{
    const QString program = programOf(app);
    return list.contains(app) || (!program.isEmpty() && list.contains(program, Qt::CaseInsensitive));
}

QStringList withNever(QStringList list, const QString &app, const ProgramOf &programOf)
{
    for (const QString &one : {app, programOf(app)}) {
        // (what parts the list cannot be in a word of it)
        if (!one.isEmpty() && !one.contains(u',') && !one.contains(u':') && !list.contains(one, Qt::CaseInsensitive)) {
            list.append(one);
        }
    }
    return list;
}

QStringList withoutNever(QStringList list, const QString &app, const ProgramOf &programOf)
{
    list.removeAll(app);
    const QString program = programOf(app);
    const bool others = std::ranges::any_of(list, [&](const QString &other) {
        return programOf(other).compare(program, Qt::CaseInsensitive) == 0;
    });
    if (!program.isEmpty() && !others) {
        list.removeIf([&program](const QString &one) {
            return one.compare(program, Qt::CaseInsensitive) == 0;
        });
    }
    return list;
}

QStringList appsIn(const QStringList &list, const ProgramOf &programOf)
{
    QStringList programs;
    for (const QString &one : list) {
        if (const QString program = programOf(one); program.compare(one, Qt::CaseInsensitive) != 0) {
            programs.append(program);
        }
    }
    QStringList apps = list;
    apps.removeIf([&programs](const QString &one) {
        return programs.contains(one, Qt::CaseInsensitive);
    });
    return apps;
}

bool stands(const KeyStep &step)
{
    bool there = false;
    return own(step.key, there) == step.after && there;
}

bool undo(const KeyStep &step)
{
    {
        // (the user's file alone: a value of the system's comes back by itself)
        KConfig config(File, KConfig::SimpleConfig);
        KConfigGroup general = config.group(General);
        if (step.was) {
            general.writeEntry(step.key, step.before, KConfig::Notify);
        } else {
            general.deleteEntry(step.key, KConfig::Notify);
        }
        if (!config.sync()) {
            config.markAsClean();
            return false;
        }
    }
    bool there = false;
    return own(step.key, there) == step.before && there == step.was;
}

QString savedFile()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation) + "/plasmasessionrestorestaterc"_L1;
}

Saved saved()
{
    const QFileInfo info(savedFile());
    if (!info.exists()) {
        return {};
    }
    const KConfig config(info.filePath(), KConfig::SimpleConfig);
    Saved now{.apps = {}, .when = info.lastModified()};
    const QStringList groups = config.groupList();
    for (const QString &group : groups) {
        if (const QString app = config.group(group).readEntry("appId", QString()); !app.isEmpty() && !now.apps.contains(app)) {
            now.apps.append(app);
        }
    }
    now.apps.sort();
    return now;
}
}
