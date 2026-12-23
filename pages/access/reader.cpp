/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "reader.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusReply>
#include <QDir>
#include <QStandardPaths>
#include <QTimer>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace
{
// (KDE's service asks systemd in its turn)
constexpr int Patience = 10000;

QDBusMessage message(const QString &method, const QVariantList &arguments = {})
{
    auto message = QDBusMessage::createMethodCall(u"org.kde.kded6"_s, u"/modules/screenreader"_s, u"org.kde.screenreader"_s, method);
    message.setArguments(arguments);
    message.setAutoStartService(false);
    return message;
}

// whether Orca is at work, which KDE's service does not say: it answers whether it is to start by itself
QDBusMessage runningMessage()
{
    auto message = QDBusMessage::createMethodCall(u"org.freedesktop.systemd1"_s, u"/org/freedesktop/systemd1/unit/orca_2eservice"_s, u"org.freedesktop.DBus.Properties"_s, u"Get"_s);
    message.setArguments({u"org.freedesktop.systemd1.Unit"_s, u"ActiveState"_s});
    message.setAutoStartService(false);
    return message;
}

bool runs(const QDBusMessage &answer)
{
    const QDBusReply<QDBusVariant> reply(answer);
    return reply.isValid() && QStringList{u"active"_s, u"activating"_s}.contains(reply.value().variant().toString());
}
}

Reader::Reader(QObject *parent)
    : QObject(parent)
    , m_state(u"asking"_s)
{
}

bool Reader::installed()
{
    return !QStandardPaths::findExecutable(u"orca"_s).isEmpty();
}

QStringList Reader::voiceFolders()
{
    QStringList folders{u"/usr/lib64/speech-dispatcher-modules"_s, u"/usr/lib/speech-dispatcher-modules"_s, u"/usr/libexec/speech-dispatcher-modules"_s};
    // (Debian's, one for each kind of processor)
    const QStringList kinds = QDir(u"/usr/lib"_s).entryList({u"*-linux-gnu*"_s}, QDir::Dirs);
    for (const QString &kind : kinds) {
        folders.append("/usr/lib/"_L1 + kind + "/speech-dispatcher-modules"_L1);
    }
    return folders;
}

bool Reader::hasVoice(const QStringList &folders)
{
    return std::any_of(folders.cbegin(), folders.cend(), [](const QString &folder) {
        const QStringList modules = QDir(folder).entryList({u"sd_*"_s}, QDir::Files | QDir::Executable);
        return std::any_of(modules.cbegin(), modules.cend(), [](const QString &module) {
            // (these are there without a voice: they need another program, or say one fixed sentence)
            return !QStringList{u"sd_dummy"_s, u"sd_generic"_s, u"sd_cicero"_s, u"sd_openjtalk"_s}.contains(module) && !module.endsWith("-mbrola"_L1);
        });
    });
}

QString Reader::state() const
{
    return m_state;
}

bool Reader::on() const
{
    return m_on;
}

void Reader::refresh()
{
    // (what is being set is asked at the end)
    if (!m_setting) {
        ask();
    }
}

void Reader::look()
{
    if (!m_awaited) {
        refresh();
    }
}

void Reader::ask()
{
    const int mine = ++m_asking;
    m_awaited = true;
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message(u"enabled"_s), Patience), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, mine] {
        watcher->deleteLater();
        if (mine != m_asking) {
            return;
        }
        const QDBusReply<bool> reply(watcher->reply());
        if (!reply.isValid() || reply.value()) {
            told(reply.isValid(), reply.isValid());
            return;
        }
        // (one that was started without being enabled speaks all the same)
        auto *second = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(runningMessage(), Patience), this);
        connect(second, &QDBusPendingCallWatcher::finished, this, [this, second, mine] {
            second->deleteLater();
            if (mine == m_asking) {
                told(true, runs(second->reply()));
            }
        });
    });
}

void Reader::told(bool here, bool on)
{
    m_awaited = false;
    if (m_setting && here && on != m_goal && m_tries-- > 0) {
        // (it takes a moment to end)
        QTimer::singleShot(300, this, &Reader::ask);
        return;
    }
    const QString state = here ? u"here"_s : u"none"_s;
    if (state != m_state || on != m_on) {
        m_state = state;
        m_on = on;
        Q_EMIT changed();
    }
    if (std::exchange(m_setting, false)) {
        Q_EMIT done(here);
    }
}

void Reader::set(bool on)
{
    ++m_asking;
    m_awaited = false;
    m_setting = true;
    m_goal = on;
    m_tries = 5;
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message(u"setEnabled"_s, {on}), Patience), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        watcher->deleteLater();
        // (its answer says nothing: whether it is on is asked again)
        ask();
    });
}

std::optional<bool> Reader::onNow()
{
    auto bus = QDBusConnection::sessionBus();
    const QDBusReply<bool> enabled = bus.call(message(u"enabled"_s), QDBus::Block, Patience);
    if (!enabled.isValid()) {
        return {};
    }
    return enabled.value() || runs(bus.call(runningMessage(), QDBus::Block, Patience));
}

bool Reader::setNow(bool on)
{
    QDBusConnection::sessionBus().call(message(u"setEnabled"_s, {on}), QDBus::Block, Patience);
    return onNow() == on;
}

#include "moc_reader.cpp"
