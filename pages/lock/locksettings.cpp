/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "locksettings.h"

#include <KConfigGroup>

#include <algorithm>
#include <limits>

using namespace Qt::StringLiterals;

namespace LockSettings
{
namespace
{
const QString File = u"kscreenlockerrc"_s;
const QString Group = u"Daemon"_s;

// (PowerDevil's PowerButtonAction)
constexpr int Sleep = 1;
constexpr int Hibernate = 2;
constexpr int LockScreen = 32;
constexpr int ScreenOff = 64;

struct Entry {
    const char *key;
    QString value;
};

QString text(bool value)
{
    return value ? u"true"_s : u"false"_s;
}

QList<Entry> entriesFor(const KConfigGroup &daemon, const QString &what, double value)
{
    const auto ask = [&daemon](bool on) {
        QList<Entry> entries{{"RequirePassword", text(on)}};
        if (on && !daemon.readEntry("Lock", true)) {
            entries.append({"Lock", text(true)}); // (off, it never asks after it has locked by itself, whatever the rest says)
        }
        return entries;
    };
    if (what == "after"_L1) {
        // (KDE's page looks at the time alone: "never" is written in both)
        return {{"Autolock", text(value > 0)}, {"Timeout", QString::number(std::max(0.0, value))}};
    }
    if (what == "password"_L1) {
        QList<Entry> entries = ask(value >= 0);
        if (value >= 0) {
            entries.append({"LockGrace", QString::number(int(value))});
        }
        return entries;
    }
    if (what == "byHand"_L1) {
        return {{"RequirePassword", text(true)}, {"LockGrace", QString::number(Never)}};
    }
    if (what == "ask"_L1) {
        return ask(value > 0);
    }
    if (what == "resume"_L1) {
        return {{"LockOnResume", text(value > 0)}};
    }
    if (what == "start"_L1) {
        return {{"LockOnStart", text(value > 0)}};
    }
    return {};
}
}

Values read(const KConfig &config)
{
    // (what nobody set is as in kscreenlockersettings.kcfg)
    const KConfigGroup daemon = config.group(Group);
    Values values;
    const double minutes = daemon.readEntry("Timeout", 5.0);
    values.minutes = daemon.readEntry("Autolock", true) && minutes > 0 ? minutes : 0;
    values.password = daemon.readEntry("RequirePassword", true);
    // (below zero, or with "Lock" off, the time to come back never ends)
    const int grace = daemon.readEntry("LockGrace", 5);
    values.grace = grace < 0 || !daemon.readEntry("Lock", true) ? Never : grace;
    values.resume = daemon.readEntry("LockOnResume", true);
    values.start = daemon.readEntry("LockOnStart", false);
    const auto fixed = [&values, &daemon](const QString &what, std::initializer_list<const char *> keys) {
        if (std::any_of(keys.begin(), keys.end(), [&daemon](const char *key) {
                return daemon.isEntryImmutable(key);
            })) {
            values.locked.append(what);
        }
    };
    fixed(u"after"_s, {"Autolock", "Timeout"});
    if (!daemon.readEntry("Lock", true) && daemon.isEntryImmutable("Lock")) {
        values.locked.append(u"password"_s); // (to ask for one it would have to be turned on, see entriesFor)
    } else {
        fixed(u"password"_s, {"RequirePassword", "LockGrace"});
    }
    fixed(u"resume"_s, {"LockOnResume"});
    fixed(u"start"_s, {"LockOnStart"});
    return values;
}

QVariantMap toMap(const Values &values)
{
    return {{u"after"_s, qRound(values.minutes * 60)},
            {u"password"_s, values.password},
            {u"grace"_s, values.grace},
            {u"resume"_s, values.resume},
            {u"start"_s, values.start},
            {u"locked"_s, values.locked}};
}

bool write(const KSharedConfig::Ptr &config, const QString &what, double value)
{
    config->reparseConfiguration();
    KConfigGroup daemon = config->group(Group);
    const QList<Entry> entries = entriesFor(daemon, what, value);
    if (entries.isEmpty() || std::any_of(entries.cbegin(), entries.cend(), [&daemon](const Entry &entry) {
            return daemon.isEntryImmutable(entry.key);
        })) {
        return false;
    }
    struct Before {
        const char *key;
        QString value;
        bool own; // in the user's own file, not only a default
    };
    QList<Before> before;
    const KConfig own(File, KConfig::SimpleConfig);
    for (const Entry &entry : entries) {
        before.append({entry.key, daemon.readEntry(entry.key, QString()), own.group(Group).hasKey(entry.key)});
        daemon.writeEntry(entry.key, entry.value, KConfig::Notify);
    }
    // (read again from the disk: what is told as done is there)
    if (config->sync()) {
        const KConfig written(File);
        if (std::all_of(entries.cbegin(), entries.cend(), [&written](const Entry &entry) {
                return written.group(Group).readEntry(entry.key, QString()) == entry.value;
            })) {
            return true;
        }
    }
    // (Not half of it, and not later either: the program goes on with this same object. Only what is ours: another value
    // was written meanwhile by somebody else, and stays.)
    config->markAsClean();
    config->reparseConfiguration();
    for (qsizetype i = 0; i < before.size(); ++i) {
        const Before &entry = before.at(i);
        if (daemon.readEntry(entry.key, QString()) != entries.at(i).value) {
            continue;
        }
        if (entry.own) {
            daemon.writeEntry(entry.key, entry.value, KConfig::Notify);
        } else {
            daemon.revertToDefault(entry.key, KConfig::Notify);
        }
    }
    config->sync();
    config->markAsClean();
    config->reparseConfiguration();
    return false;
}

QVariantMap outcome(const Values &values, const Power &power)
{
    constexpr double never = std::numeric_limits<double>::infinity();
    double lock = values.minutes > 0 ? values.minutes * 60 : never;
    int grace = values.grace;
    // (PowerDevil waits half a minute at the least before it turns the screen off)
    double off = power.known && power.off > 0 ? std::max(power.off, 30) : never;
    double sleep = never;
    if (power.known && power.sleep > 0) {
        if (power.action == Sleep || power.action == Hibernate) {
            sleep = power.sleep;
        } else if (power.action == LockScreen && power.sleep < lock) {
            lock = power.sleep;
            grace = 0; // (locked by another program: at once)
        } else if (power.action == ScreenOff) {
            off = std::min<double>(off, power.sleep);
        }
    }

    QString how = u"never"_s;
    double after = never;
    if (lock <= sleep && lock < never) {
        how = u"lock"_s;
        after = lock;
    } else if (sleep < never) {
        how = values.resume ? u"sleep"_s : u"open"_s;
        after = sleep;
        grace = 0; // (what locks before sleep asks at once)
    }
    // (already locked, it is told to lock again: the time to come back ends there)
    const double again = values.resume && sleep < never ? sleep : power.known && power.action == LockScreen && power.sleep > 0 ? power.sleep : never;
    if (how == "lock"_L1 && again < never && (grace == Never || after + grace > again)) {
        grace = std::max(0, qRound(again - after));
    }
    return {{u"how"_s, how},
            {u"after"_s, after < never ? qRound(after) : 0},
            {u"password"_s, values.password ? grace : Never},
            {u"off"_s, off < after ? qRound(off) : 0},
            {u"late"_s, lock < never && sleep < lock ? qRound(sleep) : 0}};
}
}
