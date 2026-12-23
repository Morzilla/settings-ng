/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "ngnotifications.h"
#include "notifysettings.h"
#include "powersettings.h"

#include <KConfigGroup>
#include <KDirWatch>
#include <KPluginFactory>

#include <QCoreApplication>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusReply>
#include <QDBusServiceWatcher>
#include <QGuiApplication>
#include <QKeySequence>
#include <QProcess>
#include <QQuickItem>
#include <QQuickRenderControl>
#include <QQuickWindow>
#include <QScreen>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

K_PLUGIN_CLASS_WITH_JSON(NgNotifications, "kcm_ngnotifications.json")

namespace
{
constexpr int Patience = 1500; // (milliseconds: what does not answer by then is not waited for)
constexpr int MorePatience = 10000;

const QString Server = u"org.freedesktop.Notifications"_s;
const QString ServerPath = u"/org/freedesktop/Notifications"_s;
const QString Properties = u"org.freedesktop.DBus.Properties"_s;
const QString Shortcuts = u"org.kde.kglobalaccel"_s;
const QString Desktop = u"plasma-org.kde.plasma.desktop-appletsrc"_s;
// (the panel's own action)
const QString Toggle = u"toggle do not disturb"_s;

QDBusMessage call(const QString &path, const QString &interface, const QString &method, const QVariantList &arguments, const QString &service = Server)
{
    QDBusMessage message = QDBusMessage::createMethodCall(service, path, interface, method);
    message.setArguments(arguments);
    return message;
}

bool isLate(const QDBusMessage &reply)
{
    const QDBusError::ErrorType error = QDBusError(reply).type();
    return error == QDBusError::NoReply || error == QDBusError::Timeout || error == QDBusError::TimedOut;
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

// (as libnotificationmanager tells it, see mirroredscreenstracker.cpp)
bool mirrored()
{
    const auto screens = QGuiApplication::screens();
    for (const QScreen *one : screens) {
        for (const QScreen *other : screens) {
            if (one != other && one->geometry().contains(other->geometry())) {
                return true;
            }
        }
    }
    return false;
}
}

NgNotifications::NgNotifications(QObject *parent, const KPluginMetaData &data)
    : KQuickConfigModule(parent, data)
    , m_config(KSharedConfig::openConfig(NotifySettings::File))
{
    setButtons(NoAdditionalButton);
    for (QTimer *timer : {&m_settling, &m_soon, &m_end, &m_again, &m_check}) {
        timer->setSingleShot(true);
    }
    connect(&m_settling, &QTimer::timeout, this, &NgNotifications::askServer);
    m_soon.setInterval(120);
    connect(&m_soon, &QTimer::timeout, this, &NgNotifications::readFile);
    connect(&m_end, &QTimer::timeout, this, &NgNotifications::look);
    m_again.setInterval(1000);
    connect(&m_again, &QTimer::timeout, this, &NgNotifications::askServer);
    connect(&m_check, &QTimer::timeout, this, &NgNotifications::checkEnd);
    listen();
    refresh();
}

NgNotifications::~NgNotifications()
{
    // (what was asked for just before leaving)
    if (m_ending == Asking) {
        m_config->reparseConfiguration();
        if (const QDateTime until = NotifySettings::general(*m_config).value(u"until"_s).toDateTime(); until == m_ended && until > QDateTime::currentDateTime()) {
            NotifySettings::write(m_config, NotifySettings::entry(u"until"_s), QVariant());
        }
    } else if (m_ending == Asked && !m_next.isEmpty()) {
        NotifySettings::write(m_config, NotifySettings::entry(u"until"_s), lengthOf(m_next));
    }
}

void NgNotifications::listen()
{
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u'/';
    auto *watch = new KDirWatch(this);
    watch->addFile(folder + NotifySettings::File);
    const auto touched = [this] {
        m_soon.start();
    };
    connect(watch, &KDirWatch::dirty, this, touched);
    connect(watch, &KDirWatch::created, this, touched);
    connect(watch, &KDirWatch::deleted, this, touched);

    auto session = QDBusConnection::sessionBus();
    session.connect(Server, ServerPath, Properties, u"PropertiesChanged"_s, this, SLOT(serverSaid(QString, QVariantMap, QStringList)));
    session.connect(Server, ServerPath, Server, u"NotificationClosed"_s, this, SLOT(closed(uint)));
    session.connect(Shortcuts, u"/kglobalaccel"_s, u"org.kde.KGlobalAccel"_s, u"yourShortcutsChanged"_s, this, SLOT(askKeys()));
    auto *services = new QDBusServiceWatcher(Server, session, QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(services, &QDBusServiceWatcher::serviceOwnerChanged, this, [this] {
        m_shown = 0; // (the numbers start again: it would be somebody else's)
        m_said = NoAnswer;
        look();
        askServer();
    });
    connect(qGuiApp, &QGuiApplication::screenAdded, this, &NgNotifications::look);
    connect(qGuiApp, &QGuiApplication::screenRemoved, this, &NgNotifications::look);
}

void NgNotifications::refresh()
{
    readSenders(true);
    readFile();
    readPanel();
    askServer();
    askKeys();
}

void NgNotifications::readFile()
{
    m_config->reparseConfiguration();
    const QVariantMap settings = NotifySettings::general(*m_config);
    const bool sooner = timed() && settings.value(u"until"_s) != m_settings.value(u"until"_s);
    if (settings != m_settings) {
        m_settings = settings;
        Q_EMIT settingsChanged();
    }
    if (sooner) {
        settle(700);
    }
    look();
    readSenders(false);
}

void NgNotifications::readSenders(bool anew)
{
    const KConfigGroup applications = m_config->group(u"Applications"_s);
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
        const QList<Sender> all = Senders::all(*m_config);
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
        QVariantMap behaviour = NotifySettings::behaviour(*m_config, id);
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

void NgNotifications::askServer()
{
    PowerSettings::ask(this, call(ServerPath, Server, u"GetServerInformation"_s, {}), false, [this](const QDBusMessage &reply) {
        const bool here = reply.type() == QDBusMessage::ReplyMessage;
        // (busy, it answers late: only the bus knows that there is nobody)
        const QDBusReply<bool> owned = here ? QDBusReply<bool>() : QDBusReply<bool>(QDBusConnection::sessionBus().call(call(u"/org/freedesktop/DBus"_s, u"org.freedesktop.DBus"_s, u"NameHasOwner"_s, {Server}, u"org.freedesktop.DBus"_s)));
        const bool busy = owned.isValid() && owned.value();
        // (who it is, busy or not, does not change)
        const QString name = here ? reply.arguments().value(0).toString() : busy ? m_serverName : QString();
        const QString server = !here && !busy ? u"none"_s : (here ? name == "Plasma"_L1 : m_server != "other"_L1) ? u"plasma"_s : u"other"_s;
        if (server != m_server || name != m_serverName) {
            m_server = server;
            m_serverName = name;
            Q_EMIT serverChanged();
        }
    }, Patience);
    askInhibited([this](Answer answer) {
        take(answer);
        look();
    });
}

void NgNotifications::askInhibited(const std::function<void(Answer)> &then)
{
    PowerSettings::ask(this, call(ServerPath, Properties, u"Get"_s, {Server, u"Inhibited"_s}), false, [this, then](const QDBusMessage &reply) {
        if (reply.type() == QDBusMessage::ErrorMessage) {
            const QDBusError::ErrorType error = QDBusError(reply).type();
            const bool nobody = error == QDBusError::ServiceUnknown || reply.errorName() == "org.freedesktop.DBus.Error.NameHasNoOwner"_L1;
            // (who is not Plasma may not know the question: there is nothing to wait for)
            then(isLate(reply) || (!nobody && m_server == "plasma"_L1) ? NoAnswer : No);
            return;
        }
        const QDBusReply<QDBusVariant> value(reply);
        const QVariant silent = value.isValid() ? value.value().variant() : QVariant();
        then(silent.typeId() != QMetaType::Bool ? NoAnswer : silent.toBool() ? Yes : No);
    }, m_slow ? MorePatience : Patience);
}

void NgNotifications::take(Answer answer)
{
    m_slow = answer == NoAnswer;
    if (m_slow) {
        m_again.start(); // (until then, what it said last)
    } else {
        m_said = answer == Yes && m_settling.isActive() ? NoAnswer : answer;
        if (m_said == No) {
            succeed(u"end"_s);
        }
    }
}

void NgNotifications::serverSaid(const QString &interface, const QVariantMap &values, const QStringList &gone)
{
    if (interface != Server) {
        return;
    }
    if (values.contains(u"Inhibited"_s)) {
        take(values.value(u"Inhibited"_s).toBool() ? Yes : No);
        if (m_said == No) {
            m_settling.stop(); // (from now on a yes is a new one)
        }
        if (m_ending == Asked && !m_telling) {
            m_check.start(m_said == No ? 250 : 800); // (it says so just before it writes its file)
        }
        look();
    } else if (gone.contains(u"Inhibited"_s)) {
        askServer();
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
    const QStringList action{u"plasmashell"_s, Toggle, QString(), QString()};
    PowerSettings::ask(this, call(u"/kglobalaccel"_s, u"org.kde.KGlobalAccel"_s, u"shortcutKeys"_s, {action}, Shortcuts), false, [this](const QDBusMessage &reply) {
        if (const QString keys = firstKeys(reply); keys != m_keys) {
            m_keys = keys;
            Q_EMIT keysChanged();
        }
    }, Patience);
}

void NgNotifications::settle(int time)
{
    m_settling.start(std::max(time, m_settling.isActive() ? m_settling.remainingTime() : 0));
    if (m_said == Yes) {
        m_said = NoAnswer;
    }
}

void NgNotifications::look()
{
    const QDateTime now = QDateTime::currentDateTime();
    const QDateTime until = m_settings.value(u"until"_s).toDateTime();
    const NotifySettings::Hours hours = NotifySettings::hours(now, until);
    QVariantMap silence{{u"how"_s, u"none"_s}, {u"morning"_s, hours.morning}, {u"today"_s, hours.morning.date() == now.date()}};
    if (hours.evening.isValid()) {
        silence.insert(u"evening"_s, hours.evening);
    }
    const bool full = fullScreen();
    if (until > now) {
        const bool forGood = NotifySettings::isForGood(now, until);
        silence.insert(u"how"_s, forGood ? u"forGood"_s : u"until"_s);
        silence.insert(u"at"_s, until);
        silence.insert(u"days"_s, now.date().daysTo(until.date()));
        silence.insert(u"chosen"_s, forGood ? u"ever"_s : until == hours.evening ? u"evening"_s : until == hours.morning ? u"morning"_s : QString());
    } else {
        // (it has just ended: the panel looks at the clock once a minute, when the minute changes)
        if (m_silence.value(u"how"_s) == "until"_L1) {
            const QTime clock = now.time();
            settle(3000 + (until.time().second() > 0 ? 60000 - clock.second() * 1000 : 0));
        }
        if (m_said == NoAnswer) {
            silence.insert(u"how"_s, u"asking"_s);
        } else if (m_said == Yes) {
            silence.insert(u"how"_s, u"other"_s);
            silence.insert(u"why"_s, m_settings.value(u"mirrored"_s).toBool() && mirrored() ? u"mirrored"_s : m_settings.value(u"fullscreen"_s).toBool() && full ? u"here"_s : QString());
        }
    }
    // (never later than the end of the silence, and now and then for the choices and for a clock that was changed)
    m_end.start(int(std::min<qint64>(30000, until > now ? now.msecsTo(until) + 20 : 30000)));
    if (silence != m_silence) {
        m_silence = silence;
        Q_EMIT silenceChanged();
    }
}

void NgNotifications::setPage(QQuickItem *page)
{
    m_page = page;
    look();
}

bool NgNotifications::fullScreen()
{
    // (the page's own window is never shown: the program draws it inside its own)
    QQuickWindow *inner = m_page ? m_page->window() : nullptr;
    QWindow *outer = inner ? QQuickRenderControl::renderWindowFor(inner) : nullptr;
    QWindow *window = outer ? outer : inner;
    if (window != m_window) {
        if (m_window) {
            m_window->disconnect(this);
        }
        m_window = window;
        if (window) {
            connect(window, &QWindow::windowStateChanged, this, &NgNotifications::look);
        }
    }
    return window && window->windowStates().testFlag(Qt::WindowFullScreen);
}

bool NgNotifications::timed() const
{
    return m_settings.value(u"until"_s).toDateTime() > QDateTime::currentDateTime();
}

void NgNotifications::fail(const QString &error, const QString &at)
{
    if (error != m_error || at != m_errorAt) {
        m_error = error;
        m_errorAt = at;
        Q_EMIT errorChanged();
    }
}

void NgNotifications::succeed(const QString &what)
{
    if (m_error == what) {
        dismissError();
    }
}

bool NgNotifications::write(const QString &what, const QVariant &value)
{
    const bool done = NotifySettings::write(m_config, NotifySettings::entry(what), value);
    if (done) {
        succeed(u"write"_s);
    } else {
        fail(u"write"_s, what == "position"_L1 || what == "timeout"_L1 ? u"where"_s : u"top"_s);
    }
    readFile();
    return done;
}

QDateTime NgNotifications::lengthOf(const QString &howLong) const
{
    const NotifySettings::Hours hours = NotifySettings::hours(QDateTime::currentDateTime(), m_settings.value(u"until"_s).toDateTime());
    return howLong == "hour"_L1 ? hours.hour : howLong == "evening"_L1 ? hours.evening : howLong == "morning"_L1 ? hours.morning : hours.ever;
}

void NgNotifications::beSilent(const QString &howLong)
{
    if (m_ending == Asked) {
        m_next = howLong; // (the panel would take this one away too)
        return;
    }
    m_ending = NotEnding;
    ++m_turn;
    if (const QDateTime until = lengthOf(howLong); until.isValid() && write(u"until"_s, until)) {
        succeed(u"end"_s);
    }
}

void NgNotifications::endSilence()
{
    if (m_ending != NotEnding) {
        return;
    }
    // What a program, a full screen or a mirrored one asked for is known to the panel alone, and it has one way to take it
    // away: the action of its own keys, which ends any silence, the one with a time too. With none it would start one, so it
    // is asked just before, and told once.
    m_ending = Asking;
    m_ended = m_settings.value(u"until"_s).toDateTime();
    m_byHand = false;
    askInhibited([this, turn = ++m_turn](Answer answer) {
        if (turn != m_turn) {
            return;
        }
        readFile();
        if (m_settings.value(u"until"_s).toDateTime() != m_ended) {
            // (chosen elsewhere meanwhile: it is not the silence that was to end)
            m_ending = NotEnding;
            take(answer);
            look();
            return;
        }
        if (answer == Yes) {
            m_ending = Asked;
            m_told = QDateTime::currentDateTime();
            m_telling = true;
            // (who has the keys is not the panel, and may be busy: until it has passed them on, nothing is taken away from
            // here, or they would find no silence and start one)
            PowerSettings::ask(this, call(u"/component/plasmashell"_s, u"org.kde.kglobalaccel.Component"_s, u"invokeShortcut"_s, {Toggle}, Shortcuts), false, [this](const QDBusMessage &reply) {
                m_telling = false;
                m_byHand = isLate(reply); // (they may still arrive)
                m_check.start(m_said == No ? 250 : 800);
            }, MorePatience);
            settle(900);
            return;
        }
        m_ending = NotEnding;
        take(answer);
        if (timed()) {
            // (the panel has not seen it yet, or is not there; whether the silence is over, only the panel can say)
            write(u"until"_s, QVariant());
        } else if (answer == NoAnswer) {
            fail(u"end"_s, u"top"_s);
        } else {
            succeed(u"end"_s);
        }
        look();
    });
}

void NgNotifications::checkEnd()
{
    askInhibited([this, turn = m_turn](Answer answer) {
        if (turn != m_turn || m_check.isActive()) {
            return;
        }
        readFile();
        bool written = true;
        // (a panel that does not answer has not seen the keys yet: it will end it by itself. Or the silence had ended just
        // before, and they have started one)
        const QDateTime until = m_settings.value(u"until"_s).toDateTime();
        const bool still = until == m_ended && !m_byHand && answer != NoAnswer;
        if (timed() && (still || NotifySettings::isFromKeys(until, m_told, QDateTime::currentDateTime()))) {
            m_byHand = true;
            written = write(u"until"_s, QVariant());
            if (written) {
                m_check.start(800);
                return;
            }
        }
        m_ending = NotEnding;
        m_settling.stop();
        take(answer);
        if (answer != No && written && (!timed() || until == m_ended)) { // (another time was chosen elsewhere)
            fail(u"end"_s, u"top"_s);
        }
        look();
        if (const QString next = std::exchange(m_next, QString()); !next.isEmpty()) {
            beSilent(next);
        }
    });
}

void NgNotifications::set(const QString &what, const QVariant &value)
{
    if (what == "position"_L1) {
        static const QStringList places{u"CloseToWidget"_s, u"TopLeft"_s, u"TopCenter"_s, u"TopRight"_s, u"BottomLeft"_s, u"BottomCenter"_s, u"BottomRight"_s};
        write(what, places.value(value.toInt(), places.constFirst()));
    } else if (what == "timeout"_L1) {
        write(what, value.toInt());
    } else {
        write(what, value.toBool());
    }
}

void NgNotifications::setOf(const QString &sender, const QString &what, bool value)
{
    if (NotifySettings::write(m_config, NotifySettings::entryOf(sender, what), value)) {
        succeed(u"write"_s);
    } else {
        fail(u"write"_s, sender);
    }
    readFile();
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
            succeed(u"trial"_s);
        } else {
            fail(u"trial"_s, u"where"_s);
        }
    }, Patience);
}

void NgNotifications::dismissError()
{
    fail(QString(), QString());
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

QVariantMap NgNotifications::settings() const
{
    return m_settings;
}

QVariantMap NgNotifications::silence() const
{
    return m_silence;
}

QString NgNotifications::server() const
{
    return m_server;
}

QString NgNotifications::serverName() const
{
    return m_serverName;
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

QString NgNotifications::error() const
{
    return m_error;
}

QString NgNotifications::errorAt() const
{
    return m_errorAt;
}

#include "moc_ngnotifications.cpp"
#include "ngnotifications.moc"
