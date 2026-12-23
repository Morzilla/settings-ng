/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "timeservice.h"

#include <QDBusConnection>
#include <QDBusPendingCallWatcher>
#include <QDBusReply>

#include <utility>

using namespace Qt::StringLiterals;

namespace
{
const QString Service = u"org.freedesktop.timedate1"_s;
const QString Path = u"/org/freedesktop/timedate1"_s;
const QString Properties = u"org.freedesktop.DBus.Properties"_s;
constexpr int Often = 3000; // (while the network has not set the clock yet)
constexpr int Seldom = 30000;
constexpr int Unhurried = 10 * 60 * 1000; // (longer than one takes to type a password)

QString meaningOf(const QDBusMessage &reply)
{
    if (reply.type() != QDBusMessage::ErrorMessage) {
        return {};
    }
    const QString name = reply.errorName();
    if (name == "org.freedesktop.DBus.Error.AccessDenied"_L1 || name == "org.freedesktop.DBus.Error.AuthFailed"_L1 || name.startsWith("org.freedesktop.PolicyKit1.Error."_L1)) {
        return u"refused"_s;
    }
    if (name == "org.freedesktop.DBus.Error.InteractiveAuthorizationRequired"_L1) {
        return u"agent"_s;
    }
    if (name == "org.freedesktop.timedate1.AutomaticTimeSyncEnabled"_L1) {
        return u"auto"_s;
    }
    if (name == "org.freedesktop.DBus.Error.NoReply"_L1 || name == "org.freedesktop.DBus.Error.Timeout"_L1 || name == "org.freedesktop.DBus.Error.ServiceUnknown"_L1
        || name == "org.freedesktop.DBus.Error.NameHasNoOwner"_L1 || name == "org.freedesktop.DBus.Error.Disconnected"_L1) {
        return u"gone"_s;
    }
    return u"failed"_s;
}
}

TimeService::TimeService(QObject *parent)
    : QObject(parent)
{
    m_again.setSingleShot(true);
    connect(&m_again, &QTimer::timeout, this, &TimeService::refresh);
    m_slow.setSingleShot(true);
    m_slow.setInterval(2500);
    connect(&m_slow, &QTimer::timeout, this, [this] {
        if (m_reach == "asking"_L1) {
            setReach(u"slow"_s);
        }
    });
    QDBusConnection::systemBus().connect(Service, Path, Properties, u"PropertiesChanged"_s, this, SLOT(propertiesChanged(QString, QVariantMap, QStringList)));
}

QString TimeService::reach() const
{
    return m_reach;
}

const TimeService::State &TimeService::state() const
{
    return m_state;
}

void TimeService::setReach(const QString &reach)
{
    if (m_reach != reach) {
        m_reach = reach;
        Q_EMIT changed();
    }
}

void TimeService::watch(bool seen)
{
    m_seen = seen;
    if (seen) {
        refresh();
    } else {
        m_again.stop();
    }
}

void TimeService::refresh()
{
    if (m_asking) {
        m_askAgain = true;
        return;
    }
    m_asking = true;
    m_askAgain = false;
    const bool carriedOut = std::exchange(m_carriedOut, false);
    m_slow.start();
    QDBusMessage message = QDBusMessage::createMethodCall(Service, Path, Properties, u"GetAll"_s);
    message.setArguments({Service});
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(message), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, carriedOut] {
        watcher->deleteLater();
        m_asking = false;
        m_slow.stop();
        const QDBusReply<QVariantMap> reply = watcher->reply();
        if (reply.isValid()) {
            take(reply.value());
            setReach(u"here"_s);
        } else {
            setReach(u"none"_s);
        }
        if (carriedOut) {
            Q_EMIT done({});
        }
        if (m_askAgain) {
            refresh();
        } else if (m_seen) {
            m_again.start(m_reach == "here"_L1 && m_state.ntp && !m_state.synchronized ? Often : Seldom);
        }
    });
}

void TimeService::confirm()
{
    m_carriedOut = true;
    refresh();
}

void TimeService::propertiesChanged(const QString &interface, const QVariantMap &values, const QStringList &others)
{
    if (interface == Service) {
        take(values);
        // (whether the network has set the clock is never told, and the rest may only be named)
        Q_UNUSED(others)
        if (m_seen) {
            refresh();
        }
    }
}

void TimeService::take(const QVariantMap &values)
{
    State state = m_state;
    const auto read = [&values](const QString &name, bool &into) {
        if (const auto value = values.constFind(name); value != values.constEnd()) {
            into = value->toBool();
        }
    };
    if (const auto zone = values.constFind(u"Timezone"_s); zone != values.constEnd()) {
        state.zone = zone->toString().toLatin1();
    }
    read(u"LocalRTC"_s, state.localRtc);
    read(u"CanNTP"_s, state.canNtp);
    read(u"NTP"_s, state.ntp);
    read(u"NTPSynchronized"_s, state.synchronized);
    if (state != m_state) {
        m_state = state;
        Q_EMIT changed();
    }
}

void TimeService::call(const QString &method, const QVariantList &arguments)
{
    QDBusMessage message = QDBusMessage::createMethodCall(Service, Path, Service, method);
    message.setArguments(arguments);
    message.setInteractiveAuthorizationAllowed(true);
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(message, Unhurried), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        watcher->deleteLater();
        const QString error = meaningOf(watcher->reply());
        // (it is done when the service says so of itself, too)
        m_carriedOut = error.isEmpty();
        if (!error.isEmpty()) {
            Q_EMIT done(error);
        }
        refresh();
    });
}

void TimeService::setZone(const QByteArray &id)
{
    call(u"SetTimezone"_s, {QString::fromLatin1(id), true});
}

void TimeService::setNtp(bool on)
{
    call(u"SetNTP"_s, {on, true});
}

void TimeService::moveClock(qint64 milliseconds)
{
    call(u"SetTime"_s, {milliseconds * 1000, true, true});
}
