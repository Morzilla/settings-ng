/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "unproven.h"

#include <NetworkManagerQt/Connection>
#include <NetworkManagerQt/GenericTypes>
#include <NetworkManagerQt/Manager>
#include <NetworkManagerQt/Settings>

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QEventLoop>
#include <QPointer>

#include <algorithm>
#include <chrono>

namespace NM = NetworkManager;
using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace
{
constexpr auto Every = 200ms;
// (as long as the page would wait)
constexpr auto ToStart = 8s;
constexpr auto Limit = 100s;
// nobody sees a program that is ending: a right password has proved so by then
constexpr auto AtTheEnd = 15s;

const QString Security = u"802-11-wireless-security"_s;

QDBusPendingCall ask(const QString &path, const QString &method, const QVariantList &arguments = {})
{
    auto message = QDBusMessage::createMethodCall(u"org.freedesktop.NetworkManager"_s, path, u"org.freedesktop.NetworkManager.Settings.Connection"_s, method);
    message.setArguments(arguments);
    return QDBusConnection::systemBus().asyncCall(message);
}
}

Unproven *Unproven::self()
{
    static QPointer<Unproven> one;
    if (!one) {
        one = new Unproven(qApp);
    }
    return one;
}

Unproven::Unproven(QObject *parent)
    : QObject(parent)
{
    qDBusRegisterMetaType<NMVariantMapMap>();
    m_look.setInterval(Every);
    connect(&m_look, &QTimer::timeout, this, &Unproven::look);
    connect(qApp, &QCoreApplication::aboutToQuit, this, &Unproven::finish);
}

void Unproven::keep(const Password &password)
{
    Kept kept;
    kept.id = ++m_count;
    kept.password = password;
    kept.over = !password.tried;
    kept.start.setRemainingTime(ToStart);
    kept.limit.setRemainingTime(Limit);
    m_kept.insert(password.uuid, kept);
    m_look.start();
    look();
}

Unproven::Password Unproven::take(const QString &uuid)
{
    return m_kept.take(uuid).password;
}

void Unproven::finish()
{
    Q_EMIT ending();
    if (m_kept.isEmpty()) {
        return;
    }
    m_finishing = true;
    QEventLoop loop;
    connect(this, &Unproven::idle, &loop, &QEventLoop::quit);
    QTimer::singleShot(AtTheEnd, &loop, [this] {
        for (Kept &kept : m_kept) {
            kept.limit.setRemainingTime(0);
        }
        look();
    });
    QTimer::singleShot(AtTheEnd + 2s, &loop, &QEventLoop::quit);
    loop.exec();
}

Unproven::Verdict Unproven::verdict(NM::ActiveConnection::State attempt, NM::Device::State card, NM::Device::StateChangeReason reason)
{
    if (attempt == NM::ActiveConnection::Activated) {
        return Verdict::Right;
    }
    if (attempt == NM::ActiveConnection::Deactivating || attempt == NM::ActiveConnection::Deactivated) {
        return Verdict::Over;
    }
    // (an address is asked for only with the right password)
    if (card >= NM::Device::ConfiguringIp && card <= NM::Device::Activated) {
        return Verdict::Right;
    }
    // (asked again after a try: the password was refused)
    if (card == NM::Device::NeedAuth && (reason == NM::Device::AuthSupplicantDisconnectReason || reason == NM::Device::AuthSupplicantFailedReason)) {
        return Verdict::Over;
    }
    return Verdict::Waiting;
}

Unproven::Verdict Unproven::follow(Kept &kept) const
{
    QString &path = kept.password.active;
    const auto actives = NM::activeConnections();
    const auto its = std::find_if(actives.cbegin(), actives.cend(), [&](const NM::ActiveConnection::Ptr &active) {
        return path.isEmpty() ? active->uuid() == kept.password.uuid && active->state() <= NM::ActiveConnection::Activated : active->path() == path;
    });
    if (its == actives.cend()) {
        return path.isEmpty() && !kept.start.hasExpired() ? Verdict::Waiting : Verdict::Over;
    }
    path = (*its)->path();
    const auto device = NM::findNetworkInterface((*its)->devices().value(0));
    // (the card may still be with the network of before)
    if (!device || !device->activeConnection() || device->activeConnection()->path() != path) {
        return verdict((*its)->state(), NM::Device::UnknownState, NM::Device::NoReason);
    }
    return verdict((*its)->state(), device->state(), device->stateReason().reason());
}

void Unproven::look()
{
    const QStringList uuids = m_kept.keys();
    for (const QString &uuid : uuids) {
        Kept &kept = m_kept[uuid];
        if (kept.writing) {
            continue;
        }
        if (!kept.over) {
            const Verdict now = follow(kept);
            if (now == Verdict::Right) {
                m_kept.remove(uuid);
                continue;
            }
            if (now == Verdict::Waiting && !kept.limit.hasExpired()) {
                continue;
            }
            kept.over = true;
            if (NM::findActiveConnection(kept.password.active)) {
                NM::deactivateConnection(kept.password.active);
            }
        }
        if (const auto connection = NM::findConnectionByUuid(uuid)) {
            putBack(uuid, connection->path());
        } else if (m_finishing || kept.limit.hasExpired()) {
            // (deleted; or NetworkManager is away, and may come back)
            m_kept.remove(uuid);
        }
    }
    if (m_kept.isEmpty()) {
        m_look.stop();
        Q_EMIT idle();
    }
}

Unproven::Kept *Unproven::still(const QString &uuid, quint64 id)
{
    const auto kept = m_kept.find(uuid);
    return kept != m_kept.end() && kept->id == id ? &*kept : nullptr;
}

void Unproven::putBack(const QString &uuid, const QString &path)
{
    m_kept[uuid].writing = true;
    const quint64 id = m_kept[uuid].id;
    // (somebody else may have written another password meanwhile: that one stays. If it cannot be read, it is ours)
    auto *secrets = new QDBusPendingCallWatcher(ask(path, u"GetSecrets"_s, {Security}), this);
    connect(secrets, &QDBusPendingCallWatcher::finished, this, [this, uuid, id, path, secrets] {
        secrets->deleteLater();
        const QDBusPendingReply<NMVariantMapMap> reply = *secrets;
        const Kept *kept = still(uuid, id);
        if (!kept) {
            return; // (tried again meanwhile)
        }
        const QVariantMap now = reply.isError() ? QVariantMap() : reply.value().value(Security);
        const QStringList keys = kept->password.previous.keys();
        const bool others = !kept->password.tries.isEmpty() && std::any_of(keys.cbegin(), keys.cend(), [&](const QString &key) {
            // (the old one is still there while ours is on its way: it is written once more, after it)
            const QString its = now.value(key).toString();
            return !its.isEmpty() && its != kept->password.previous.value(key).toString() && !kept->password.tries.contains(its);
        });
        if (others) {
            written(uuid, id, true);
        } else {
            write(uuid, id, path);
        }
    });
}

void Unproven::write(const QString &uuid, quint64 id, const QString &path)
{
    auto *reading = new QDBusPendingCallWatcher(ask(path, u"GetSettings"_s), this);
    connect(reading, &QDBusPendingCallWatcher::finished, this, [this, uuid, id, path, reading] {
        reading->deleteLater();
        const QDBusPendingReply<NMVariantMapMap> reply = *reading;
        const Kept *kept = still(uuid, id);
        if (!kept) {
            return; // (tried again meanwhile)
        }
        if (reply.isError() || reply.value().isEmpty()) {
            written(uuid, id, false);
            return;
        }
        NMVariantMapMap settings = reply.value();
        settings[Security].insert(kept->password.previous);
        constexpr uint toDisk = 0x1;
        constexpr uint noAutoconnect = 0x20;
        auto *writing = new QDBusPendingCallWatcher(ask(path, u"Update2"_s, {QVariant::fromValue(settings), toDisk | noAutoconnect, QVariantMap()}), this);
        connect(writing, &QDBusPendingCallWatcher::finished, this, [this, uuid, id, writing] {
            writing->deleteLater();
            written(uuid, id, !writing->isError());
        });
    });
}

void Unproven::written(const QString &uuid, quint64 id, bool done)
{
    Kept *kept = still(uuid, id);
    if (!kept) {
        return;
    }
    if (done || --kept->tries == 0) {
        m_kept.remove(uuid);
        if (m_kept.isEmpty()) {
            m_look.stop();
            Q_EMIT idle();
        }
    } else {
        kept->writing = false; // (the next look tries again)
    }
}

#include "moc_unproven.cpp"
