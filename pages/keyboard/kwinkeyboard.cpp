/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "kwinkeyboard.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusReply>
#include <QDBusServiceWatcher>

using namespace Qt::StringLiterals;

namespace
{
constexpr auto Service = "org.kde.keyboard"_L1;
constexpr auto Path = "/Layouts"_L1;
constexpr auto Interface = "org.kde.KeyboardLayouts"_L1;
constexpr int Patience = 3000;

QDBusMessage call(const QString &method)
{
    QDBusMessage message = QDBusMessage::createMethodCall(Service, Path, Interface, method);
    message.setAutoStartService(false);
    return message;
}
}

KWinKeyboard::KWinKeyboard(QObject *parent)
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
    connect(&m_retry, &QTimer::timeout, this, &KWinKeyboard::ask);

    auto bus = QDBusConnection::sessionBus();
    bus.connect(Service, Path, Interface, u"layoutListChanged"_s, this, SLOT(listChanged()));
    bus.connect(Service, Path, Interface, u"layoutChanged"_s, this, SLOT(layoutChanged(uint)));
    auto *watcher = new QDBusServiceWatcher(Service, bus, QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(watcher, &QDBusServiceWatcher::serviceOwnerChanged, this, [this](const QString &, const QString &, const QString &owner) {
        ++m_asking;
        if (owner.isEmpty()) {
            m_retry.stop();
            if (m_state != "none"_L1) {
                m_state = u"away"_s;
                m_patience.start();
            }
            Q_EMIT changed();
        } else {
            // (one that has just started has read them, and is at the first layout)
            m_again = true;
            ask();
        }
    });
}

void KWinKeyboard::listChanged()
{
    m_again = true;
    ask();
}

void KWinKeyboard::layoutChanged(uint index)
{
    m_current = int(index);
    Q_EMIT switched(m_current);
    Q_EMIT changed();
}

void KWinKeyboard::ask()
{
    const int mine = ++m_asking;
    m_retry.stop();
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call(u"getLayoutsList"_s), Patience), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, mine] {
        watcher->deleteLater();
        if (mine != m_asking) {
            return;
        }
        const QDBusMessage reply = watcher->reply();
        if (reply.type() != QDBusMessage::ReplyMessage || reply.signature() != "a(sss)"_L1) {
            said(false);
            return;
        }
        QList<Named> layouts;
        const auto list = reply.arguments().constFirst().value<QDBusArgument>();
        list.beginArray();
        while (!list.atEnd()) {
            Named one;
            list.beginStructure();
            list >> one.code >> one.label >> one.name;
            list.endStructure();
            // (no layout set anywhere, neither in Plasma nor for the computer: KWin leaves the choice to xkbcommon, which
            // takes this one, and has no code to tell)
            if (one.code.isEmpty()) {
                one.code = u"us"_s;
            }
            layouts.append(one);
        }
        list.endArray();
        auto *second = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call(u"getLayout"_s), Patience), this);
        connect(second, &QDBusPendingCallWatcher::finished, this, [this, second, mine, layouts] {
            second->deleteLater();
            if (mine != m_asking) {
                return;
            }
            const QDBusReply<uint> reply(second->reply());
            if (reply.isValid()) {
                m_layouts = layouts;
                m_current = int(reply.value());
            }
            said(reply.isValid());
        });
    });
}

void KWinKeyboard::said(bool there)
{
    if (there) {
        m_state = u"here"_s;
        m_patience.stop();
        if (std::exchange(m_again, false)) {
            Q_EMIT readAgain();
        }
        Q_EMIT answered();
    } else {
        // (asked of the bus itself, which always answers)
        const auto *bus = QDBusConnection::sessionBus().interface();
        const bool registered = bus && bus->isServiceRegistered(Service).value();
        if (m_state == "asking"_L1 && !registered) {
            m_state = u"none"_s;
        } else if (m_state == "here"_L1) {
            m_state = u"away"_s;
            m_patience.start();
        } else if (m_state == "asking"_L1 && !m_patience.isActive()) {
            m_patience.start();
        }
        // (slow is not gone)
        if (registered) {
            m_retry.start();
        }
    }
    Q_EMIT changed();
}

void KWinKeyboard::use(int index)
{
    QDBusMessage message = call(u"setLayout"_s);
    message.setArguments({uint(index)});
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message, Patience), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        watcher->deleteLater();
        // (it says nothing if that one was in use already, or if there is none so: it is asked how things are)
        ask();
    });
}

QString KWinKeyboard::state() const
{
    return m_state;
}

bool KWinKeyboard::isReading() const
{
    return m_again;
}

QList<KWinKeyboard::Named> KWinKeyboard::layouts() const
{
    return m_layouts;
}

int KWinKeyboard::current() const
{
    return m_current;
}

#include "moc_kwinkeyboard.cpp"
