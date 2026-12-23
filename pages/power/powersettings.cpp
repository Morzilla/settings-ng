/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "powersettings.h"

#include <KService>

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusPendingCallWatcher>
#include <QDBusReply>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace PowerSettings
{
void ask(QObject *context, const QDBusMessage &message, bool system, const std::function<void(const QDBusMessage &)> &then, int patience)
{
    QDBusMessage question = message;
    question.setAutoStartService(false);
    const auto bus = system ? QDBusConnection::systemBus() : QDBusConnection::sessionBus();
    auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(question, patience), context);
    QObject::connect(watcher, &QDBusPendingCallWatcher::finished, context, [watcher, then] {
        watcher->deleteLater();
        then(watcher->reply());
    });
}

QDBusMessage getAll(const QString &service, const QString &path, const QString &interface)
{
    QDBusMessage message = QDBusMessage::createMethodCall(service, path, u"org.freedesktop.DBus.Properties"_s, u"GetAll"_s);
    message.setArguments({interface});
    return message;
}

QVariantMap mapOf(const QDBusMessage &message)
{
    const QDBusReply<QVariantMap> reply(message);
    return reply.isValid() ? reply.value() : QVariantMap();
}

KSharedConfig::Ptr config()
{
    auto config = KSharedConfig::openConfig(u"powerdevilrc"_s);
    config->reparseConfiguration();
    return config;
}

KConfigGroup group(const KSharedConfig::Ptr &config, const QString &profile, const QString &name)
{
    return config->group(profile).group(name);
}

QVariantMap values(const KSharedConfig::Ptr &config, const QString &profile, const Computer &computer)
{
    // (the values nobody set are PowerDevil's own: powerdevilsettingsdefaults.cpp)
    const bool plugged = profile == "AC"_L1;
    const bool low = profile == "LowBattery"_L1;
    const int off = computer.tablet ? (plugged ? 600 : low ? 60 : 120) : (plugged ? 600 : low ? 120 : 300);
    const int sleep = computer.tablet ? (plugged ? 900 : 300) : (plugged ? 900 : low ? 300 : 600);
    const int action = computer.canSuspend && !computer.virtualMachine ? Sleep : Nothing;
    const int lid = computer.virtualMachine ? Nothing : computer.canSuspend ? Sleep : ScreenOff;

    const KConfigGroup screen = group(config, profile, u"Display"_s);
    const KConfigGroup suspend = group(config, profile, u"SuspendAndShutdown"_s);

    QStringList locked;
    const auto fixed = [&locked](const QString &what, const KConfigGroup &group, std::initializer_list<const char *> keys) {
        if (group.isImmutable() || std::any_of(keys.begin(), keys.end(), [&group](const char *key) {
                return group.isEntryImmutable(key);
            })) {
            locked.append(what);
        }
    };
    fixed(u"off"_s, screen, {"TurnOffDisplayWhenIdle", "TurnOffDisplayIdleTimeoutSec"});
    fixed(u"sleep"_s, suspend, {"AutoSuspendAction", "AutoSuspendIdleTimeoutSec"});
    fixed(u"lid"_s, suspend, {"LidAction"});

    const int offAfter = screen.readEntry("TurnOffDisplayIdleTimeoutSec", off);
    const int then = suspend.readEntry("AutoSuspendAction", action);
    return {
        // (a negative time is "never" for PowerDevil too, and so is no time at all before sleep)
        {u"off"_s, screen.readEntry("TurnOffDisplayWhenIdle", true) && offAfter >= 0 ? std::max(1, offAfter) : 0},
        {u"sleep"_s, then == Nothing ? 0 : std::max(0, suspend.readEntry("AutoSuspendIdleTimeoutSec", sleep))},
        {u"action"_s, then},
        {u"lid"_s, suspend.readEntry("LidAction", lid)},
        {u"lidAlways"_s, !suspend.readEntry("InhibitLidActionWhenExternalMonitorPresent", true)},
        {u"mode"_s, group(config, profile, u"Performance"_s).readEntry("PowerProfile", QString())},
        {u"locked"_s, locked},
    };
}

QList<Entry> entriesFor(const QString &profile, const QString &what, int value, int action)
{
    if (what == "off"_L1) {
        QList<Entry> entries{{profile, u"Display"_s, u"TurnOffDisplayWhenIdle"_s, value > 0 ? u"true"_s : u"false"_s}};
        if (value > 0) {
            entries.append({profile, u"Display"_s, u"TurnOffDisplayIdleTimeoutSec"_s, QString::number(value)});
        }
        return entries;
    }
    if (what == "sleep"_L1) {
        // (who had chosen to hibernate or to shut down after a while changes the time, not that)
        QList<Entry> entries{{profile, u"SuspendAndShutdown"_s, u"AutoSuspendAction"_s, QString::number(value <= 0 ? int(Nothing) : action == Nothing ? int(Sleep) : action)}};
        if (value > 0) {
            entries.append({profile, u"SuspendAndShutdown"_s, u"AutoSuspendIdleTimeoutSec"_s, QString::number(value)});
        }
        return entries;
    }
    if (what == "lid"_L1) {
        return {{profile, u"SuspendAndShutdown"_s, u"LidAction"_s, QString::number(value)}};
    }
    return {};
}

bool Writer::write(const QList<Entry> &entries)
{
    const auto config = PowerSettings::config();
    // the user's own file alone, to tell a value set by hand from the system's
    const KConfig own(u"powerdevilrc"_s, KConfig::SimpleConfig);
    m_before.clear();
    for (const Entry &entry : entries) {
        const KConfigGroup place = group(config, entry.profile, entry.group);
        if (place.isEntryImmutable(entry.key)) {
            return false;
        }
        m_before.append({entry.profile, entry.group, entry.key, place.readEntry(entry.key, QString()), own.group(entry.profile).group(entry.group).hasKey(entry.key)});
    }
    for (const Entry &entry : entries) {
        group(config, entry.profile, entry.group).writeEntry(entry.key, entry.value, KConfig::Notify);
    }
    // (read again from the disk: what is told as done is there. With the system's own values: one that is the same as
    // theirs is not written in the user's file)
    if (config->sync()) {
        const KConfig written(u"powerdevilrc"_s);
        if (std::all_of(entries.cbegin(), entries.cend(), [&written](const Entry &entry) {
                return written.group(entry.profile).group(entry.group).readEntry(entry.key, QString()) == entry.value;
            })) {
            return true;
        }
    }
    putBack(); // (not half of it)
    return false;
}

bool Writer::putBack()
{
    const auto config = PowerSettings::config();
    for (const Before &entry : std::as_const(m_before)) {
        KConfigGroup place = group(config, entry.profile, entry.group);
        if (entry.own) {
            place.writeEntry(entry.key, entry.value, KConfig::Notify);
        } else {
            place.revertToDefault(entry.key, KConfig::Notify);
        }
    }
    return config->sync();
}

void Writer::forget()
{
    m_before.clear();
}

QString programName(const QString &id)
{
    const QStringList parts = id.split(u'.');
    if (parts.size() < 3 || parts.last().isEmpty() || id.contains(u' ') || id.contains(u'/')) {
        return id;
    }
    return parts.last().at(0).toUpper() + parts.last().mid(1);
}

QVariantList inhibitions(const QVariant &active)
{
    QVariantList found;
    if (!active.canConvert<QDBusArgument>()) {
        return found;
    }
    const auto list = active.value<QDBusArgument>();
    if (list.currentType() != QDBusArgument::ArrayType) {
        return found;
    }
    list.beginArray();
    while (!list.atEnd()) {
        QString what;
        QString who;
        QString why;
        QString mode;
        uint flags = 0;
        list.beginStructure();
        list >> what >> who >> why >> mode >> flags;
        list.endStructure();
        const auto service = KService::serviceByDesktopName(who);
        const QString name = service ? service->name() : programName(who);
        if (name.isEmpty()) {
            continue;
        }
        const bool screen = what.split(u':').contains("idle"_L1);
        const auto known = std::find_if(found.begin(), found.end(), [&name](const QVariant &item) {
            return item.toMap().value(u"name"_s) == name;
        });
        if (known != found.end()) {
            QVariantMap item = known->toMap();
            item[u"screen"_s] = item[u"screen"_s].toBool() || screen;
            *known = item;
            continue;
        }
        found.append(QVariantMap{{u"name"_s, name}, {u"icon"_s, service ? service->icon() : QString()}, {u"reason"_s, why.simplified()}, {u"screen"_s, screen}});
    }
    list.endArray();
    return found;
}
}
