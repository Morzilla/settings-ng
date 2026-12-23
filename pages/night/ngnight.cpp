/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "ngnight.h"

#include <KConfigGroup>
#include <KDirWatch>
#include <KPluginFactory>
#include <KSharedConfig>

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusReply>
#include <QDBusServiceWatcher>
#include <QLocale>
#include <QProcess>
#include <QStandardPaths>

using namespace Qt::StringLiterals;
using namespace NgNightRules;

K_PLUGIN_CLASS_WITH_JSON(NgNight, "kcm_ngnight.json")

namespace
{
constexpr auto Light = "org.kde.KWin.NightLight"_L1; // KWin's service, and its interface
constexpr auto LightPath = "/org/kde/KWin/NightLight"_L1;
constexpr auto Hours = "org.kde.NightTime"_L1;
constexpr auto HoursPath = "/org/kde/NightTime/Manager"_L1;
constexpr auto HoursInterface = "org.kde.NightTime.Manager"_L1;
constexpr int Patience = 3000;

// (asked of the bus itself, which always answers)
bool isThere(QLatin1StringView service)
{
    const auto *bus = QDBusConnection::sessionBus().interface();
    return bus && bus->isServiceRegistered(service).value();
}

QString clock(const QTime &time)
{
    return QLocale().toString(time, QLocale::ShortFormat);
}

QString clock(const QDateTime &time)
{
    return clock(time.toLocalTime().time());
}

bool twelve()
{
    return QLocale().timeFormat(QLocale::ShortFormat).contains(u'a', Qt::CaseInsensitive);
}

double partOfDay(const QDateTime &time)
{
    return time.toLocalTime().time().msecsSinceStartOfDay() / (24 * 60 * 60 * 1000.0);
}
}

NgNight::NgNight(QObject *parent, const KPluginMetaData &data)
    : KQuickConfigModule(parent, data)
    , m_state(u"asking"_s)
{
    setButtons(NoAdditionalButton);

    connect(&m_trial, &Trial::chosen, this, &NgNight::letGo);
    m_soon.setSingleShot(true);
    m_soon.setInterval(120);
    connect(&m_soon, &QTimer::timeout, this, &NgNight::readFiles);
    // (the line of now, and what it is doing, go by the clock)
    m_minute.setInterval(20000);
    connect(&m_minute, &QTimer::timeout, this, &NgNight::look);
    m_minute.start();
    m_patience.setSingleShot(true);
    m_patience.setInterval(10000);
    connect(&m_patience, &QTimer::timeout, this, [this] {
        m_state = u"none"_s;
        look();
    });
    m_retryLight.setSingleShot(true);
    m_retryLight.setInterval(4000);
    connect(&m_retryLight, &QTimer::timeout, this, &NgNight::askLight);
    m_retryHours.setSingleShot(true);
    m_retryHours.setInterval(5000);
    connect(&m_retryHours, &QTimer::timeout, this, &NgNight::askHours);
    m_unheard.setSingleShot(true);
    m_unheard.setInterval(3000);
    connect(&m_unheard, &QTimer::timeout, this, [this] {
        if (working() && !agrees()) {
            m_error = u"unheard"_s;
            Q_EMIT changed();
        }
    });

    auto bus = QDBusConnection::sessionBus();
    // (from any name: KWin sends them as itself, whichever of its names one knows it by)
    bus.connect(Light, LightPath, u"org.freedesktop.DBus.Properties"_s, u"PropertiesChanged"_s, this, SLOT(lightChanged(QString, QVariantMap, QStringList)));
    bus.connect(Hours, HoursPath, HoursInterface, u"Refreshed"_s, this, SLOT(hoursChanged(QVariantMap)));
    auto *watcher = new QDBusServiceWatcher(this);
    watcher->setConnection(bus);
    watcher->setWatchMode(QDBusServiceWatcher::WatchForOwnerChange);
    watcher->addWatchedService(Light);
    watcher->addWatchedService(Hours);
    connect(watcher, &QDBusServiceWatcher::serviceOwnerChanged, this, [this](const QString &service, const QString &, const QString &owner) {
        if (service == Hours) {
            m_hoursThere = false;
            m_hoursAsked = false;
            ++m_askingHours;
            // (one that has just gone is started again if it is needed, by asking it: after a moment, it may be coming back)
            QTimer::singleShot(owner.isEmpty() ? 1500 : 0, this, &NgNight::askHours);
            return;
        }
        ++m_asking;
        m_lightAsked = false;
        if (owner.isEmpty()) {
            m_retryLight.stop();
            m_light.clear();
            m_trial.setThere(false);
            if (m_state != "none"_L1) {
                m_state = u"away"_s;
                m_patience.start();
            }
            look();
        } else {
            askLight();
        }
    });
    // (KWin and the service go by what these programs tell them, and the files are what they tell)
    auto *files = new KDirWatch(this);
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    files->addFile(folder + u"/kwinrc"_s);
    files->addFile(folder + u"/knighttimerc"_s);
    files->addFile(folder + u"/kdeglobals"_s);
    files->addFile(QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation) + u"/knighttimestaterc"_s);
    connect(files, &KDirWatch::dirty, &m_soon, qOverload<>(&QTimer::start));
    connect(files, &KDirWatch::created, &m_soon, qOverload<>(&QTimer::start));
    connect(files, &KDirWatch::deleted, &m_soon, qOverload<>(&QTimer::start));

    refresh();
}

NgNight::~NgNight()
{
    // (what was being chosen is kept, and KWin has the word before the program ends)
    const int chosen = m_trial.warmth();
    if (chosen != 0 && chosen != m_settings.night) {
        writeWarmth(chosen);
    }
    m_trial.end(true);
}

// --- what there is to know

void NgNight::refresh()
{
    askLight();
    readFiles();
}

void NgNight::askLight()
{
    QDBusMessage message = QDBusMessage::createMethodCall(Light, LightPath, u"org.freedesktop.DBus.Properties"_s, u"GetAll"_s);
    message.setArguments({QString(Light)});
    message.setAutoStartService(false);
    const int mine = ++m_asking;
    m_lightAsked = true;
    m_retryLight.stop();
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message, Patience), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, mine] {
        watcher->deleteLater();
        if (mine != m_asking) {
            return;
        }
        m_lightAsked = false;
        const QDBusReply<QVariantMap> reply(watcher->reply());
        if (reply.isValid() && !reply.value().isEmpty()) {
            m_light = reply.value();
            m_state = m_light.value(u"available"_s, true).toBool() ? u"here"_s : u"unable"_s;
            m_patience.stop();
            m_trial.onScreen(m_light.value(u"currentTemperature"_s).toInt());
            m_trial.setThere(m_state == "here"_L1);
        } else {
            const bool there = isThere(Light);
            if (m_state == "asking"_L1 && !there) {
                m_state = u"none"_s;
            } else if (m_state == "here"_L1 || m_state == "unable"_L1) {
                m_state = u"away"_s;
                m_trial.setThere(false);
                m_patience.start();
            } else if (m_state == "asking"_L1 && !m_patience.isActive()) {
                m_patience.start();
            }
            // (slow is not gone: it is asked until it answers, even after the page has said that it is not there. One that
            // is really gone makes itself known when it comes back)
            if (there) {
                m_retryLight.start();
            }
        }
        look();
    });
}

void NgNight::lightChanged(const QString &interface, const QVariantMap &values, const QStringList &)
{
    if (interface != Light) {
        return;
    }
    if (m_state != "here"_L1) {
        // (it speaks: whatever was thought of it, it is there. Not at each of its steps, or no answer would ever count)
        if (!m_lightAsked) {
            askLight();
        }
        return;
    }
    m_light.insert(values);
    m_trial.onScreen(m_light.value(u"currentTemperature"_s).toInt());
    // (while it changes colour there is one of these at every step: that alone changes nothing here)
    if (values.size() > 1 || !values.contains(u"currentTemperature"_s)) {
        look();
    }
}

bool NgNight::agrees() const
{
    return m_light.value(u"enabled"_s).toBool() == m_settings.active
        && (!m_settings.active || (m_light.value(u"mode"_s).toUInt() == 0) == m_settings.always);
}

bool NgNight::hoursNeeded() const
{
    return m_settings.active && !m_settings.always;
}

void NgNight::askHours()
{
    if (m_hoursAsked || m_hoursThere) {
        return;
    }
    // The service may look for the place where the computer is: it is not started only to look at this page. When the
    // night light goes by the hours KWin has already started it.
    if (!isThere(Hours) && !hoursNeeded()) {
        m_hoursSilent = false;
        look();
        return;
    }
    m_hoursAsked = true;
    m_retryHours.stop();
    const int mine = ++m_askingHours;
    QDBusMessage message = QDBusMessage::createMethodCall(Hours, HoursPath, HoursInterface, u"Subscribe"_s);
    message.setArguments({QVariantMap()});
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message, 8000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, mine] {
        watcher->deleteLater();
        const QDBusReply<QVariantMap> reply(watcher->reply());
        if (mine != m_askingHours) {
            return; // (it went away meanwhile, or came back: it is asked again)
        }
        const KDarkLightSchedule schedule = reply.isValid() ? scheduleFrom(reply.value().value(u"Schedule"_s)) : KDarkLightSchedule();
        m_hoursAsked = false;
        // (a word from it may have come meanwhile)
        m_hoursThere = m_hoursThere || !schedule.cycles().isEmpty();
        m_hoursSilent = !m_hoursThere && hoursNeeded();
        if (!schedule.cycles().isEmpty()) {
            m_schedule = schedule;
        } else if (!m_hoursThere && isThere(Hours)) {
            m_retryHours.start(); // (as with KWin: only slow)
        }
        look();
    });
}

void NgNight::hoursChanged(const QVariantMap &data)
{
    const KDarkLightSchedule schedule = scheduleFrom(data.value(u"Schedule"_s));
    if (!schedule.cycles().isEmpty()) {
        m_schedule = schedule;
        m_hoursThere = true;
        m_hoursSilent = false;
        look();
    }
}

void NgNight::readFiles()
{
    m_settings = read();
    m_found = placeFound();
    const auto globals = KSharedConfig::openConfig(u"kdeglobals"_s);
    globals->reparseConfiguration();
    m_lookToo = globals->group(u"KDE"_s).readEntry("AutomaticLookAndFeel", false);
    askHours();
    look();
}

bool NgNight::working() const
{
    return m_state == "here"_L1 && !m_light.isEmpty();
}

void NgNight::look()
{
    if (m_error == "unheard"_L1 && working() && agrees()) {
        m_error.clear();
    }

    const QDateTime now = QDateTime::currentDateTime();
    Picture picture;

    // the hours: the service's own, or the same made here, or the last it gave
    const auto made = scheduleFor(m_settings, m_found, now);
    const KDarkLightSchedule schedule = m_hoursThere ? m_schedule : made.value_or(m_schedule);
    if (const auto night = nightAt(schedule, now)) {
        picture.night = {
            {u"evening"_s, clock(night->evening)},   {u"morning"_s, clock(night->morning)},  {u"from"_s, partOfDay(night->evening)},
            {u"dark"_s, partOfDay(night->eveningEnd)}, {u"to"_s, partOfDay(night->morning)}, {u"light"_s, partOfDay(night->morningEnd)},
            {u"now"_s, partOfDay(now)},
        };
    }
    if (!m_settings.ownHours) {
        // (the service does not say which hours it gives: when they are the fixed ones, either the sun does not set at the
        // place it knows, or it could not find it)
        const bool sunny = !isFixed(schedule, m_settings, now);
        const bool polar = made && isFixed(*made, m_settings, now);
        picture.place = sunny ? u"sun"_s : polar ? u"polar"_s : u"nowhere"_s;
    }

    // what it is doing, as KWin says it
    if (working()) {
        const auto at = [this](const QString &name) {
            const qulonglong seconds = m_light.value(name).toULongLong();
            return seconds > 0 ? QDateTime::fromSecsSinceEpoch(qint64(seconds)) : QDateTime();
        };
        const QDateTime next = at(u"scheduledTransitionDateTime"_s);
        const QDateTime last = at(u"previousTransitionDateTime"_s);
        const QDateTime end = last.isValid() ? last.addMSecs(m_light.value(u"previousTransitionDuration"_s).toUInt()) : QDateTime();
        const bool day = m_light.value(u"daylight"_s).toBool();
        if (!m_light.value(u"enabled"_s).toBool()) {
            picture.doing = u"off"_s;
        } else if (m_light.value(u"inhibited"_s).toBool()) {
            picture.doing = u"paused"_s;
        } else if (m_light.value(u"mode"_s).toUInt() == 0) {
            picture.doing = u"always"_s;
        } else if (end.isValid() && last <= now && now < end) {
            picture.doing = day ? u"cooling"_s : u"warming"_s;
            picture.until = clock(end);
        } else {
            picture.doing = day ? u"day"_s : u"night"_s;
            picture.until = next.isValid() ? clock(next) : QString();
        }
    }

    m_picture = picture;
    Q_EMIT changed();
}

// --- what one asks for

bool NgNight::wrote(bool done)
{
    m_error = done ? QString() : u"write"_s;
    if (done) {
        m_unheard.start();
    } else {
        m_unheard.stop(); // (what an earlier change waits for is not to hide this)
    }
    readFiles();
    return done;
}

bool NgNight::turn(bool on)
{
    return wrote(write(u"kwinrc"_s, {{u"NightColor"_s, u"Active"_s, on ? u"true"_s : u"false"_s, !on}}));
}

void NgNight::setWhen(const QString &when)
{
    if (when != this->when()) {
        wrote(writeWhen(m_settings, when));
    }
}

QString NgNight::setHour(bool evening, const QString &typed, const QString &other)
{
    const QTime time = timeFrom(typed, twelve(), evening);
    if (!time.isValid()) {
        return u"unclear"_s;
    }
    m_settings = read(); // (the other hour may have been changed elsewhere a moment ago)
    const auto hours = hoursWith(m_settings, evening, time, other.isEmpty() ? QTime() : timeFrom(other, twelve(), !evening));
    if (!hours) {
        return u"close"_s;
    }
    if (hours->first == m_settings.evening && hours->second == m_settings.morning) {
        return QString();
    }
    return wrote(writeHours(m_settings, hours->first, hours->second)) ? QString() : u"write"_s;
}

bool NgNight::hourIs(bool evening, const QString &typed) const
{
    const QTime time = timeFrom(typed, twelve(), evening);
    const QTime set = evening ? m_settings.evening : m_settings.morning;
    return time.isValid() && time.hour() == set.hour() && time.minute() == set.minute();
}

QString NgNight::shifted(bool evening, const QString &typed, int minutes) const
{
    const QTime time = timeFrom(typed, twelve(), evening);
    return time.isValid() ? clock(time.addSecs(minutes * 60)) : typed;
}

void NgNight::tryWarmth(int warmth)
{
    // (the slider goes by hundreds: a warmth set elsewhere between two of them is not lost by touching the handle)
    m_trial.show(qAbs(warmth - m_settings.night) <= 50 ? m_settings.night : warmth);
    Q_EMIT changed();
}

void NgNight::hold(bool held)
{
    m_trial.setHeld(held);
}

void NgNight::letGo()
{
    const int chosen = m_trial.warmth();
    if (chosen == 0) {
        return;
    }
    // (first written, then the screen let go: at night it has nowhere to go back to, and does not flicker)
    if (chosen != m_settings.night) {
        wrote(writeWarmth(chosen));
    }
    m_trial.end();
    Q_EMIT changed();
}

void NgNight::dismissError()
{
    m_error.clear();
    Q_EMIT changed();
}

void NgNight::openPage(const QString &pluginId)
{
    letGo();
    // the program is unique: started again with a page, the window that is open shows it
    QProcess::startDetached(QCoreApplication::applicationFilePath(), {pluginId});
}

// --- for the page

QString NgNight::state() const
{
    return m_state;
}

QString NgNight::doing() const
{
    return m_picture.doing;
}

QString NgNight::until() const
{
    return m_picture.until;
}

bool NgNight::on() const
{
    return working() ? m_light.value(u"enabled"_s).toBool() : m_settings.active;
}

QString NgNight::when() const
{
    return m_settings.always ? u"always"_s : m_settings.ownHours ? u"own"_s : u"sunset"_s;
}

int NgNight::warmth() const
{
    return m_trial.warmth() ? m_trial.warmth() : m_settings.night;
}

int NgNight::dayWarmth() const
{
    return m_settings.day;
}

QString NgNight::ownEvening() const
{
    return clock(m_settings.evening);
}

QString NgNight::ownMorning() const
{
    return clock(m_settings.morning);
}

QVariantMap NgNight::night() const
{
    return m_picture.night;
}

QString NgNight::place() const
{
    return m_picture.place;
}

bool NgNight::hoursSilent() const
{
    return m_hoursSilent;
}

int NgNight::change() const
{
    return qRound(m_settings.change / 60.0);
}

bool NgNight::lookToo() const
{
    return m_lookToo;
}

QStringList NgNight::locked() const
{
    return m_settings.locked;
}

QString NgNight::error() const
{
    return m_error;
}

#include "moc_ngnight.cpp"
#include "ngnight.moc"
