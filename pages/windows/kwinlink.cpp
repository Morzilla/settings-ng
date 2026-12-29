/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "kwinlink.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusError>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusServiceWatcher>
#include <QDBusVariant>

#include <algorithm>
#include <utility>

using namespace Qt::StringLiterals;

namespace NgWindows
{
namespace
{
const QString Service = u"org.kde.KWin"_s;
const QString Desktops = u"/VirtualDesktopManager"_s;
const QString DesktopsInterface = u"org.kde.KWin.VirtualDesktopManager"_s;
const QString Effects = u"/Effects"_s;
const QString EffectsInterface = u"org.kde.kwin.Effects"_s;
const QString Properties = u"org.freedesktop.DBus.Properties"_s;
constexpr int Patience = 2000;

// (the ones behind the corners, and those the page turns on and off)
QStringList offered()
{
    QStringList all{u"overview"_s, u"windowview"_s};
    for (const QString &what : EffectSwitches) {
        all += effectsBehind(what);
    }
    return all;
}

QDBusMessage call(const QString &path, const QString &interface, const QString &method, const QVariantList &arguments)
{
    QDBusMessage message = QDBusMessage::createMethodCall(Service, path, interface, method);
    message.setArguments(arguments);
    message.setAutoStartService(false);
    return message;
}
}

KWinLink::KWinLink(QObject *parent)
    : QObject(parent)
    , m_state(u"asking"_s)
{
    m_soon.setSingleShot(true);
    m_soon.setInterval(60);
    connect(&m_soon, &QTimer::timeout, this, &KWinLink::refresh);
    m_patience.setSingleShot(true);
    m_patience.setInterval(12000);
    connect(&m_patience, &QTimer::timeout, this, [this] {
        m_state = u"none"_s;
        Q_EMIT changed();
    });

    QDBusConnection bus = QDBusConnection::sessionBus();
    for (const QString &signal : {u"countChanged"_s, u"rowsChanged"_s, u"currentChanged"_s, u"desktopDataChanged"_s, u"desktopCreated"_s, u"desktopRemoved"_s}) {
        bus.connect(Service, Desktops, DesktopsInterface, signal, this, SLOT(soon()));
    }
    auto *watcher = new QDBusServiceWatcher(Service, bus, QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(watcher, &QDBusServiceWatcher::serviceOwnerChanged, this, [this](const QString &, const QString &, const QString &owner) {
        ++m_asking;
        ++m_askingEffects;
        m_effects.reset();
        if (owner.isEmpty()) {
            if (m_state != "none"_L1) {
                m_state = u"away"_s;
                m_patience.start();
            }
            Q_EMIT changed();
        } else {
            refresh();
        }
    });
    // (it answers in a moment: the page is not to move as soon as it is open. If it does not, it is asked again without waiting)
    if (const QDBusMessage reply = bus.call(call(Desktops, Properties, u"GetAll"_s, {DesktopsInterface}), QDBus::Block, 250); reply.type() == QDBusMessage::ReplyMessage) {
        take(reply);
    }
    refresh();
}

QString KWinLink::state() const
{
    return m_state;
}

const QList<Desktop> &KWinLink::desktops() const
{
    return m_desktops;
}

int KWinLink::rows() const
{
    return m_rows;
}

QString KWinLink::current() const
{
    return m_current;
}

void KWinLink::soon()
{
    m_soon.start();
}

QDBusMessage KWinLink::ask(const QString &path, const QString &interface, const QString &method, const QVariantList &arguments) const
{
    return QDBusConnection::sessionBus().call(call(path, interface, method, arguments), QDBus::Block, Patience);
}

void KWinLink::refresh()
{
    const int mine = ++m_asking;
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call(Desktops, Properties, u"GetAll"_s, {DesktopsInterface}), 4000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, mine] {
        watcher->deleteLater();
        if (mine == m_asking) {
            take(watcher->reply());
            Q_EMIT changed();
        }
    });
    askEffects();
}

bool KWinLink::look()
{
    ++m_asking;
    take(ask(Desktops, Properties, u"GetAll"_s, {DesktopsInterface}));
    return m_state == "here"_L1;
}

void KWinLink::take(const QDBusMessage &reply)
{
    if (reply.type() != QDBusMessage::ReplyMessage) {
        const bool there = QDBusConnection::sessionBus().interface() && QDBusConnection::sessionBus().interface()->isServiceRegistered(Service).value();
        if (there) {
            // (it takes its name before its desktops are there)
            QTimer::singleShot(1500, this, &KWinLink::soon);
        }
        if (m_state == "asking"_L1 && !there) {
            m_state = u"none"_s;
        } else if (m_state != "none"_L1) {
            m_state = u"away"_s;
            if (!m_patience.isActive()) {
                m_patience.start();
            }
        }
        return;
    }
    m_patience.stop();
    m_state = u"here"_s;
    const auto values = qdbus_cast<QVariantMap>(reply.arguments().value(0));
    m_rows = std::max(1, values.value(u"rows"_s).toInt());
    m_current = values.value(u"current"_s).toString();
    QList<std::pair<int, Desktop>> found;
    const auto list = values.value(u"desktops"_s).value<QDBusArgument>();
    if (list.currentSignature().startsWith("a("_L1)) {
        list.beginArray();
        while (!list.atEnd()) {
            list.beginStructure();
            const int position = list.asVariant().toInt();
            const QString id = list.asVariant().toString();
            const QString name = list.asVariant().toString();
            list.endStructure();
            found.append({position, {id, name}});
        }
        list.endArray();
    }
    std::ranges::stable_sort(found, {}, &std::pair<int, Desktop>::first);
    m_desktops.clear();
    for (const auto &[position, desktop] : std::as_const(found)) {
        m_desktops.append(desktop);
    }
}

KWinLink::Answer KWinLink::outcome(const QDBusMessage &reply, const std::function<bool()> &so)
{
    if (reply.type() != QDBusMessage::ReplyMessage) {
        // (it said no, or was not there to be asked: anything else is silence, and it may have done it all the same)
        const QDBusError::ErrorType error = QDBusError(reply).type();
        if (error != QDBusError::NoReply && error != QDBusError::Timeout && error != QDBusError::TimedOut && error != QDBusError::Disconnected) {
            return Answer::No;
        }
    }
    return !look() ? Answer::Unsure : so() ? Answer::Yes : Answer::No;
}

KWinLink::Answer KWinLink::create(int position, const QString &name, QString &id)
{
    const QList<Desktop> before = m_desktops;
    Answer answer = Answer::No;
    const Answer asked = outcome(ask(Desktops, DesktopsInterface, u"createDesktop"_s, {uint(position), name}), [&] {
        answer = made(before, name, id);
        return answer != Answer::No;
    });
    return asked == Answer::Yes ? answer : asked;
}

KWinLink::Answer KWinLink::made(const QList<Desktop> &before, const QString &name, QString &id) const
{
    QStringList found;
    for (const Desktop &desktop : m_desktops) {
        if (std::ranges::find(before, desktop.id, &Desktop::id) == before.cend() && (name.isEmpty() || desktop.name == name)) {
            found.append(desktop.id);
        }
    }
    if (found.size() != 1) {
        return found.isEmpty() ? Answer::No : Answer::Mixed;
    }
    id = found.constFirst();
    return Answer::Yes;
}

KWinLink::Answer KWinLink::rename(const QString &id, const QString &name)
{
    return outcome(ask(Desktops, DesktopsInterface, u"setDesktopName"_s, {id, name}), [&] {
        return m_desktops.contains(Desktop{id, name});
    });
}

KWinLink::Answer KWinLink::remove(const QString &id)
{
    return outcome(ask(Desktops, DesktopsInterface, u"removeDesktop"_s, {id}), [&] {
        return std::ranges::find(m_desktops, id, &Desktop::id) == m_desktops.cend();
    });
}

KWinLink::Answer KWinLink::setRows(int rows)
{
    return outcome(ask(Desktops, Properties, u"Set"_s, {DesktopsInterface, u"rows"_s, QVariant::fromValue(QDBusVariant(uint(rows)))}), [&] {
        return m_rows == rows;
    });
}

void KWinLink::takeEffects(const QDBusMessage &reply)
{
    if (reply.type() == QDBusMessage::ReplyMessage) {
        const auto values = qdbus_cast<QVariantMap>(reply.arguments().value(0));
        m_effects = Running{.known = values.value(u"listOfEffects"_s).toStringList(), .loaded = values.value(u"loadedEffects"_s).toStringList(), .unsupported = m_unsupported};
    }
}

void KWinLink::askEffects()
{
    const int mine = ++m_askingEffects;
    // (first what it can run: when it says what there is, the page knows both)
    const QStringList names = offered();
    auto *support = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call(Effects, EffectsInterface, u"areEffectsSupported"_s, {names}), 4000), this);
    connect(support, &QDBusPendingCallWatcher::finished, this, [this, support, names, mine] {
        support->deleteLater();
        const QDBusMessage reply = support->reply();
        const auto each = reply.type() == QDBusMessage::ReplyMessage ? qdbus_cast<QList<bool>>(reply.arguments().value(0)) : QList<bool>();
        if (mine == m_askingEffects && each.size() == names.size()) {
            m_unsupported.clear();
            for (int i = 0; i < names.size(); ++i) {
                if (!each[i]) {
                    m_unsupported.append(names[i]);
                }
            }
        }
    });
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call(Effects, Properties, u"GetAll"_s, {EffectsInterface}), 4000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, mine] {
        watcher->deleteLater();
        // (an answer from before something was turned on or off is not how things are)
        if (mine == m_askingEffects) {
            takeEffects(watcher->reply());
            Q_EMIT changed();
        }
    });
}

bool KWinLink::can(const QString &effect) const
{
    return !m_effects || (m_effects->known.contains(effect) && !m_effects->unsupported.contains(effect));
}

const std::optional<Running> &KWinLink::effects() const
{
    return m_effects;
}

bool KWinLink::lookEffects()
{
    ++m_askingEffects;
    const QDBusMessage reply = ask(Effects, Properties, u"GetAll"_s, {EffectsInterface});
    takeEffects(reply);
    if (reply.type() != QDBusMessage::ReplyMessage) {
        m_effects.reset();
        soon();
        return false;
    }
    return true;
}

bool KWinLink::turn(const QStringList &off, const QString &on)
{
    for (const QString &effect : off) {
        ask(Effects, EffectsInterface, u"unloadEffect"_s, {effect});
    }
    if (!on.isEmpty()) {
        ask(Effects, EffectsInterface, u"loadEffect"_s, {on});
    }
    // (it says that it did not load one that was there already, too: how things are is what counts)
    return lookEffects() && (on.isEmpty() || m_effects->loaded.contains(on)) && std::ranges::none_of(off, [this](const QString &effect) {
        return m_effects->loaded.contains(effect);
    });
}

void KWinLink::reload(const QStringList &effects)
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    // (as KDE's pages do)
    bus.send(QDBusMessage::createSignal(u"/KWin"_s, Service, u"reloadConfig"_s));
    for (const QString &effect : effects) {
        bus.send(call(Effects, EffectsInterface, u"reconfigureEffect"_s, {effect}));
    }
}
}

#include "moc_kwinlink.cpp"
