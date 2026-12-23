/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "silence.h"
#include "notifysettings.h"
#include "powersettings.h"

#include <KDirWatch>

#include <QDBusConnection>
#include <QDBusReply>
#include <QDBusServiceWatcher>
#include <QGuiApplication>
#include <QQuickItem>
#include <QQuickRenderControl>
#include <QQuickWindow>
#include <QScreen>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

namespace
{
constexpr int Patience = 1500; // (milliseconds: what does not answer by then is not waited for)
constexpr int MorePatience = 10000;

const QString Server = u"org.freedesktop.Notifications"_s;
const QString ServerPath = u"/org/freedesktop/Notifications"_s;
const QString Properties = u"org.freedesktop.DBus.Properties"_s;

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

const QString Silence::Shortcuts = u"org.kde.kglobalaccel"_s;
const QString Silence::Toggle = u"toggle do not disturb"_s;

Silence::Silence(QObject *parent)
    : QObject(parent)
    , m_config(KSharedConfig::openConfig(NotifySettings::File))
{
    for (QTimer *timer : {&m_settling, &m_soon, &m_end, &m_again, &m_check}) {
        timer->setSingleShot(true);
    }
    connect(&m_settling, &QTimer::timeout, this, &Silence::askServer);
    m_soon.setInterval(120);
    connect(&m_soon, &QTimer::timeout, this, &Silence::readFile);
    connect(&m_end, &QTimer::timeout, this, &Silence::look);
    m_again.setInterval(1000);
    connect(&m_again, &QTimer::timeout, this, &Silence::askServer);
    connect(&m_check, &QTimer::timeout, this, &Silence::checkEnd);
    listen();
}

Silence::~Silence()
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

void Silence::listen()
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
    auto *services = new QDBusServiceWatcher(Server, session, QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(services, &QDBusServiceWatcher::serviceOwnerChanged, this, [this] {
        Q_EMIT serverReplaced();
        m_said = NoAnswer;
        look();
        askServer();
    });
    connect(qGuiApp, &QGuiApplication::screenAdded, this, &Silence::look);
    connect(qGuiApp, &QGuiApplication::screenRemoved, this, &Silence::look);
}

void Silence::refresh()
{
    readFile();
    askServer();
}

void Silence::readFile()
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
    Q_EMIT fileRead();
}

void Silence::askServer()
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

void Silence::askInhibited(const std::function<void(Answer)> &then)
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

void Silence::take(Answer answer)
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

void Silence::serverSaid(const QString &interface, const QVariantMap &values, const QStringList &gone)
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

void Silence::settle(int time)
{
    m_settling.start(std::max(time, m_settling.isActive() ? m_settling.remainingTime() : 0));
    if (m_said == Yes) {
        m_said = NoAnswer;
    }
}

void Silence::look()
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
        Q_EMIT changed();
    }
}

void Silence::setPage(QQuickItem *page)
{
    m_page = page;
    look();
}

bool Silence::fullScreen()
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
            connect(window, &QWindow::windowStateChanged, this, &Silence::look);
        }
    }
    return window && window->windowStates().testFlag(Qt::WindowFullScreen);
}

bool Silence::timed() const
{
    return m_settings.value(u"until"_s).toDateTime() > QDateTime::currentDateTime();
}

void Silence::fail(const QString &error, const QString &at)
{
    if (error != m_error || at != m_errorAt) {
        m_error = error;
        m_errorAt = at;
        Q_EMIT errorChanged();
    }
}

void Silence::succeed(const QString &what)
{
    if (m_error == what) {
        dismissError();
    }
}

bool Silence::write(const QString &what, const QVariant &value)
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

QDateTime Silence::lengthOf(const QString &howLong) const
{
    const NotifySettings::Hours hours = NotifySettings::hours(QDateTime::currentDateTime(), m_settings.value(u"until"_s).toDateTime());
    return howLong == "hour"_L1 ? hours.hour : howLong == "evening"_L1 ? hours.evening : howLong == "morning"_L1 ? hours.morning : hours.ever;
}

void Silence::beSilent(const QString &howLong)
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

void Silence::endSilence()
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

void Silence::checkEnd()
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

void Silence::dismissError()
{
    fail(QString(), QString());
}

QVariantMap Silence::settings() const
{
    return m_settings;
}

QVariantMap Silence::silence() const
{
    return m_silence;
}

QString Silence::server() const
{
    return m_server;
}

QString Silence::serverName() const
{
    return m_serverName;
}

QString Silence::error() const
{
    return m_error;
}

QString Silence::errorAt() const
{
    return m_errorAt;
}

KSharedConfig::Ptr Silence::config() const
{
    return m_config;
}

#include "moc_silence.cpp"
