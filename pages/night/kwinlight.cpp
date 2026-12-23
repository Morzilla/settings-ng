/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "kwinlight.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusReply>
#include <QDBusServiceWatcher>

using namespace Qt::StringLiterals;

namespace
{
constexpr auto Light = "org.kde.KWin.NightLight"_L1; // KWin's service, and its interface
constexpr auto LightPath = "/org/kde/KWin/NightLight"_L1;
constexpr int Patience = 3000;

// (asked of the bus itself, which always answers)
bool isThere(QLatin1StringView service)
{
    const auto *bus = QDBusConnection::sessionBus().interface();
    return bus && bus->isServiceRegistered(service).value();
}
}

KWinLight::KWinLight(QObject *parent)
    : QObject(parent)
{
    m_patience.setSingleShot(true);
    m_patience.setInterval(10000);
    connect(&m_patience, &QTimer::timeout, this, [this] {
        m_state = u"none"_s;
        Q_EMIT changed();
    });
    m_retry.setSingleShot(true);
    m_retry.setInterval(4000);
    connect(&m_retry, &QTimer::timeout, this, &KWinLight::ask);

    auto bus = QDBusConnection::sessionBus();
    // (from any name: KWin sends them as itself, whichever of its names one knows it by)
    bus.connect(Light, LightPath, u"org.freedesktop.DBus.Properties"_s, u"PropertiesChanged"_s, this, SLOT(propertiesChanged(QString, QVariantMap, QStringList)));
    auto *watcher = new QDBusServiceWatcher(Light, bus, QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(watcher, &QDBusServiceWatcher::serviceOwnerChanged, this, [this](const QString &, const QString &, const QString &owner) {
        ++m_asking;
        m_asked = false;
        if (owner.isEmpty()) {
            m_retry.stop();
            m_light.clear();
            Q_EMIT thereChanged(false);
            if (m_state != "none"_L1) {
                m_state = u"away"_s;
                m_patience.start();
            }
            Q_EMIT changed();
        } else {
            ask();
        }
    });
}

void KWinLight::ask()
{
    QDBusMessage message = QDBusMessage::createMethodCall(Light, LightPath, u"org.freedesktop.DBus.Properties"_s, u"GetAll"_s);
    message.setArguments({QString(Light)});
    message.setAutoStartService(false);
    const int mine = ++m_asking;
    m_asked = true;
    m_retry.stop();
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message, Patience), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, mine] {
        watcher->deleteLater();
        if (mine != m_asking) {
            return;
        }
        m_asked = false;
        const QDBusReply<QVariantMap> reply(watcher->reply());
        if (reply.isValid() && !reply.value().isEmpty()) {
            m_light = reply.value();
            m_state = m_light.value(u"available"_s, true).toBool() ? u"here"_s : u"unable"_s;
            m_patience.stop();
            Q_EMIT warmthSaid(m_light.value(u"currentTemperature"_s).toInt());
            Q_EMIT thereChanged(m_state == "here"_L1);
        } else {
            const bool there = isThere(Light);
            if (m_state == "asking"_L1 && !there) {
                m_state = u"none"_s;
            } else if (m_state == "here"_L1 || m_state == "unable"_L1) {
                m_state = u"away"_s;
                Q_EMIT thereChanged(false);
                m_patience.start();
            } else if (m_state == "asking"_L1 && !m_patience.isActive()) {
                m_patience.start();
            }
            // (slow is not gone: it is asked until it answers, even after the page has said that it is not there. One that
            // is really gone makes itself known when it comes back)
            if (there) {
                m_retry.start();
            }
        }
        Q_EMIT changed();
    });
}

void KWinLight::propertiesChanged(const QString &interface, const QVariantMap &values, const QStringList &)
{
    if (interface != Light) {
        return;
    }
    if (m_state != "here"_L1) {
        // (it speaks: whatever was thought of it, it is there. Not at each of its steps, or no answer would ever count)
        if (!m_asked) {
            ask();
        }
        return;
    }
    m_light.insert(values);
    Q_EMIT warmthSaid(m_light.value(u"currentTemperature"_s).toInt());
    // (while it changes colour there is one of these at every step: that alone changes nothing here)
    if (values.size() > 1 || !values.contains(u"currentTemperature"_s)) {
        Q_EMIT changed();
    }
}

QString KWinLight::state() const
{
    return m_state;
}

QVariantMap KWinLight::values() const
{
    return m_light;
}

bool KWinLight::working() const
{
    return m_state == "here"_L1 && !m_light.isEmpty();
}

KWinLight::Doing KWinLight::doing(const QDateTime &now) const
{
    return working() ? doingOf(m_light, now) : Doing();
}

KWinLight::Doing KWinLight::doingOf(const QVariantMap &values, const QDateTime &now)
{
    const auto at = [&values](const QString &name) {
        const qulonglong seconds = values.value(name).toULongLong();
        return seconds > 0 ? QDateTime::fromSecsSinceEpoch(qint64(seconds)) : QDateTime();
    };
    const QDateTime next = at(u"scheduledTransitionDateTime"_s);
    const QDateTime last = at(u"previousTransitionDateTime"_s);
    const QDateTime end = last.isValid() ? last.addMSecs(values.value(u"previousTransitionDuration"_s).toUInt()) : QDateTime();
    const bool day = values.value(u"daylight"_s).toBool();
    if (!values.value(u"enabled"_s).toBool()) {
        return {u"off"_s, {}};
    }
    if (values.value(u"inhibited"_s).toBool()) {
        return {u"paused"_s, {}};
    }
    if (values.value(u"mode"_s).toUInt() == 0) {
        return {u"always"_s, {}};
    }
    if (end.isValid() && last <= now && now < end) {
        return {day ? u"cooling"_s : u"warming"_s, end};
    }
    return {day ? u"day"_s : u"night"_s, next};
}

#include "moc_kwinlight.cpp"
