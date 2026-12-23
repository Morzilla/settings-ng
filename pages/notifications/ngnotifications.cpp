/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "ngnotifications.h"
#include "notifysettings.h"
#include "powersettings.h"

#include <KConfigGroup>
#include <KPluginFactory>

#include <QCoreApplication>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusReply>
#include <QKeySequence>
#include <QProcess>
#include <QQuickItem>

using namespace Qt::StringLiterals;

K_PLUGIN_CLASS_WITH_JSON(NgNotifications, "kcm_ngnotifications.json")

namespace
{
constexpr int Patience = 1500; // (milliseconds: what does not answer by then is not waited for)

const QString Server = u"org.freedesktop.Notifications"_s;
const QString ServerPath = u"/org/freedesktop/Notifications"_s;
const QString Desktop = u"plasma-org.kde.plasma.desktop-appletsrc"_s;

QDBusMessage call(const QString &path, const QString &interface, const QString &method, const QVariantList &arguments, const QString &service = Server)
{
    QDBusMessage message = QDBusMessage::createMethodCall(service, path, interface, method);
    message.setArguments(arguments);
    return message;
}

// the first of "a(ai)", four numbers for each combination
QString firstKeys(const QDBusMessage &message)
{
    if (message.signature() != "a(ai)"_L1) {
        return {};
    }
    QString found;
    const auto list = message.arguments().constFirst().value<QDBusArgument>();
    list.beginArray();
    while (!list.atEnd()) {
        QList<int> keys;
        list.beginStructure();
        list >> keys;
        list.endStructure();
        if (found.isEmpty() && !keys.isEmpty() && keys.constFirst() != 0) {
            found = QKeySequence(QKeyCombination::fromCombined(keys.constFirst())).toString(QKeySequence::NativeText);
        }
    }
    list.endArray();
    return found;
}
}

NgNotifications::NgNotifications(QObject *parent, const KPluginMetaData &data)
    : KQuickConfigModule(parent, data)
{
    setButtons(NoAdditionalButton);
    connect(&m_silence, &Silence::settingsChanged, this, &NgNotifications::settingsChanged);
    connect(&m_silence, &Silence::changed, this, &NgNotifications::silenceChanged);
    connect(&m_silence, &Silence::serverChanged, this, &NgNotifications::serverChanged);
    connect(&m_silence, &Silence::errorChanged, this, &NgNotifications::errorChanged);
    connect(&m_silence, &Silence::fileRead, this, [this] {
        readSenders(false);
    });
    connect(&m_silence, &Silence::serverReplaced, this, [this] {
        m_shown = 0; // (the numbers start again: it would be somebody else's)
    });
    auto session = QDBusConnection::sessionBus();
    session.connect(Server, ServerPath, Server, u"NotificationClosed"_s, this, SLOT(closed(uint)));
    session.connect(Silence::Shortcuts, u"/kglobalaccel"_s, u"org.kde.KGlobalAccel"_s, u"yourShortcutsChanged"_s, this, SLOT(askKeys()));
    refresh();
}

void NgNotifications::refresh()
{
    readSenders(true);
    m_silence.readFile();
    readPanel();
    m_silence.askServer();
    askKeys();
}

void NgNotifications::readSenders(bool anew)
{
    const KConfigGroup applications = m_silence.config()->group(u"Applications"_s);
    const QStringList noted = applications.groupList();
    const KConfig own(NotifySettings::File, KConfig::SimpleConfig);
    const auto ownOf = [&own](const QString &id) {
        return own.group(id.startsWith("app/"_L1) ? u"Applications"_s : u"Services"_s).group(id.section(u'/', 1));
    };
    QSet<QString> seen;
    for (const QString &id : noted) {
        if (applications.group(id).readEntry("Seen", false)) {
            seen.insert(u"app/"_s + id);
        }
    }
    // (the ones that have just sent their first)
    const QSet<QString> fresh = seen - m_seen;
    m_seen = seen;
    const bool more = !fresh.isEmpty() || std::any_of(noted.cbegin(), noted.cend(), [this](const QString &id) {
        return !m_behaviours.contains(u"app/"_s + id);
    });
    if (anew || more) {
        // (while one looks at them, one goes up only when it sends its first, not because its switch was touched)
        QSet<QString> up;
        QSet<QString> down;
        for (const QVariant &sender : std::as_const(m_senders)) {
            const QVariantMap map = sender.toMap();
            if (!anew) {
                (map.value(u"first"_s).toBool() ? up : down).insert(map.value(u"id"_s).toString());
            }
        }
        QVariantList senders;
        const QList<Sender> all = Senders::all(*m_silence.config());
        for (const Sender &sender : all) {
            const bool first = up.contains(sender.id) || ((!down.contains(sender.id) || fresh.contains(sender.id)) && !ownOf(sender.id).keyList().isEmpty());
            senders.append(QVariantMap{{u"id"_s, sender.id},
                                       {u"name"_s, sender.name},
                                       {u"icon"_s, sender.icon},
                                       {u"events"_s, sender.events},
                                       {u"system"_s, sender.system},
                                       {u"other"_s, sender.other},
                                       {u"first"_s, first}});
        }
        if (senders != m_senders) {
            m_senders = senders;
            Q_EMIT sendersChanged();
        }
    }
    QVariantMap behaviours;
    for (const QVariant &sender : std::as_const(m_senders)) {
        const QString id = sender.toMap().value(u"id"_s).toString();
        QVariantMap behaviour = NotifySettings::behaviour(*m_silence.config(), id);
        behaviour.insert(u"mine"_s, ownOf(id).hasKey(NotifySettings::entryOf(id, u"dnd"_s).key));
        behaviours.insert(id, behaviour);
    }
    // (the ones that are noted but gone: known, so as not to look for them again)
    for (const QString &id : noted) {
        if (!behaviours.contains(u"app/"_s + id)) {
            behaviours.insert(u"app/"_s + id, QVariantMap());
        }
    }
    if (behaviours != m_behaviours) {
        m_behaviours = behaviours;
        Q_EMIT behavioursChanged();
    }
}

void NgNotifications::readPanel()
{
    const QVariantMap panel = NotifySettings::panel(KConfig(Desktop, KConfig::SimpleConfig));
    if (panel != m_panel) {
        m_panel = panel;
        Q_EMIT panelChanged();
    }
}

void NgNotifications::closed(uint id)
{
    if (id == m_shown) {
        m_shown = 0;
    }
}

void NgNotifications::askKeys()
{
    // (component and action; the names for people are not looked at)
    const QStringList action{u"plasmashell"_s, Silence::Toggle, QString(), QString()};
    PowerSettings::ask(this, call(u"/kglobalaccel"_s, u"org.kde.KGlobalAccel"_s, u"shortcutKeys"_s, {action}, Silence::Shortcuts), false, [this](const QDBusMessage &reply) {
        if (const QString keys = firstKeys(reply); keys != m_keys) {
            m_keys = keys;
            Q_EMIT keysChanged();
        }
    }, Patience);
}

void NgNotifications::set(const QString &what, const QVariant &value)
{
    if (what == "position"_L1) {
        static const QStringList places{u"CloseToWidget"_s, u"TopLeft"_s, u"TopCenter"_s, u"TopRight"_s, u"BottomLeft"_s, u"BottomCenter"_s, u"BottomRight"_s};
        m_silence.write(what, places.value(value.toInt(), places.constFirst()));
    } else if (what == "timeout"_L1) {
        m_silence.write(what, value.toInt());
    } else {
        m_silence.write(what, value.toBool());
    }
}

void NgNotifications::setOf(const QString &sender, const QString &what, bool value)
{
    if (NotifySettings::write(m_silence.config(), NotifySettings::entryOf(sender, what), value)) {
        m_silence.succeed(u"write"_s);
    } else {
        m_silence.fail(u"write"_s, sender);
    }
    m_silence.readFile();
}

void NgNotifications::showOne(const QString &app, const QString &title, const QString &text)
{
    if (m_shown > 0) {
        PowerSettings::ask(this, call(ServerPath, Server, u"CloseNotification"_s, {m_shown}), false, [](const QDBusMessage &) {}, Patience);
        m_shown = 0;
    }
    // (with no desktop entry: this program does not end up among the ones that sent some, nor in the list)
    QDBusMessage message = call(ServerPath, Server, u"Notify"_s,
                                {app, 0u, u"notifications"_s, title, text, QStringList(), QVariantMap{{u"transient"_s, true}, {u"urgency"_s, QVariant::fromValue<uchar>(1)}}, -1});
    PowerSettings::ask(this, message, false, [this](const QDBusMessage &reply) {
        const QDBusReply<uint> id(reply);
        m_shown = id.isValid() ? id.value() : 0;
        if (id.isValid()) {
            m_silence.succeed(u"trial"_s);
        } else {
            m_silence.fail(u"trial"_s, u"where"_s);
        }
    }, Patience);
}

void NgNotifications::openAdvanced(const QString &sender)
{
    QStringList arguments{u"kcm_notifications"_s};
    const QString id = sender.section(u'/', 1);
    // (the arguments are split at the spaces)
    if (!id.isEmpty() && !id.contains(u' ')) {
        // (by the file of its events, if it has one: KDE's page may know the app by another name)
        QString events;
        for (const QVariant &one : std::as_const(m_senders)) {
            if (one.toMap().value(u"id"_s) == sender) {
                events = one.toMap().value(u"events"_s).toString();
            }
        }
        arguments += {u"--args"_s, (events.isEmpty() ? u"--desktop-entry "_s : u"--notifyrc "_s) + (events.isEmpty() ? id : events)};
    }
    QProcess::startDetached(QCoreApplication::applicationFilePath(), arguments);
}

QVariantList NgNotifications::senders() const
{
    return m_senders;
}

QVariantMap NgNotifications::behaviours() const
{
    return m_behaviours;
}

QVariantMap NgNotifications::panel() const
{
    return m_panel;
}

QString NgNotifications::keys() const
{
    return m_keys;
}

QVariantMap NgNotifications::settings() const
{
    return m_silence.settings();
}

QVariantMap NgNotifications::silence() const
{
    return m_silence.silence();
}

QString NgNotifications::server() const
{
    return m_silence.server();
}

QString NgNotifications::serverName() const
{
    return m_silence.serverName();
}

QString NgNotifications::error() const
{
    return m_silence.error();
}

QString NgNotifications::errorAt() const
{
    return m_silence.errorAt();
}

void NgNotifications::beSilent(const QString &howLong)
{
    m_silence.beSilent(howLong);
}

void NgNotifications::endSilence()
{
    m_silence.endSilence();
}

void NgNotifications::dismissError()
{
    m_silence.dismissError();
}

void NgNotifications::setPage(QQuickItem *page)
{
    m_silence.setPage(page);
}

#include "moc_ngnotifications.cpp"
#include "ngnotifications.moc"
