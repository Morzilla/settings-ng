/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "ngpower.h"
#include "batteries.h"
#include "reloader.h"

#include <KPluginFactory>
#include <KService>

#include <Kirigami/Platform/TabletModeWatcher>

#include <QCoreApplication>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusError>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusReply>
#include <QDBusServiceWatcher>
#include <QPointer>
#include <QProcess>

using namespace Qt::StringLiterals;

K_PLUGIN_CLASS_WITH_JSON(NgPower, "kcm_ngpower.json")

namespace
{
const QString UPowerService = u"org.freedesktop.UPower"_s;
const QString UPowerPath = u"/org/freedesktop/UPower"_s;
const QString UPowerDevice = u"org.freedesktop.UPower.Device"_s;
const QString UPowerAll = u"/org/freedesktop/UPower/devices/DisplayDevice"_s;
const QString AgentName = PowerSettings::Service + u".PolicyAgent"_s;
const QString AgentPath = PowerSettings::Path + u"/PolicyAgent"_s;
const QString Properties = u"org.freedesktop.DBus.Properties"_s;
constexpr int DevicePatience = 6000; // (a battery is slower than a service: it is read through the computer's firmware)

const QHash<QString, QString> &profileOf()
{
    static const QHash<QString, QString> names{{u"plugged"_s, u"AC"_s}, {u"battery"_s, u"Battery"_s}};
    return names;
}

QDBusMessage call(const QString &method, const QVariantList &arguments = {})
{
    QDBusMessage message = QDBusMessage::createMethodCall(PowerSettings::Service, PowerSettings::Path, PowerSettings::Service, method);
    message.setArguments(arguments);
    return message;
}

QDBusMessage modeCall(const QString &method, const QVariantList &arguments = {})
{
    QDBusMessage message = QDBusMessage::createMethodCall(PowerSettings::Service, PowerSettings::ModePath, PowerSettings::ModeInterface, method);
    message.setArguments(arguments);
    return message;
}

template<typename T>
T valueOf(const QDBusMessage &message, const T &otherwise = {})
{
    const QDBusReply<T> reply(message);
    return reply.isValid() ? reply.value() : otherwise;
}
}

struct NgPower::Round {
    explicit Round(NgPower *page)
        : page(page)
    {
    }
    // (the last answer lets it go)
    ~Round()
    {
        if (page) {
            page->finish(*this);
        }
    }
    QPointer<NgPower> page;
    Picture picture;
    PowerSettings::Computer computer;
    QList<QVariantMap> devices;
    QVariantMap together;
    QVariantMap upower;
    bool enumerated = false;
    // one of the devices is there and does not say what it is (it is being read: the computer has just woken up)
    bool silent = false;
    int stop = -1;
    bool logindSleep = false;
    bool logindHibernate = false;
    bool sleep = false;
    bool hibernate = false;
};

NgPower::NgPower(QObject *parent, const KPluginMetaData &data)
    : KQuickConfigModule(parent, data)
{
    setButtons(NoAdditionalButton);
    qDBusRegisterMetaType<QList<QVariantMap>>();
    m_later.setSingleShot(true);
    m_later.setInterval(120);
    connect(&m_later, &QTimer::timeout, this, &NgPower::refresh);
    m_gone.setSingleShot(true);
    m_gone.setInterval(5000); // (if nothing comes by then, the limit is really set elsewhere too)
    connect(&m_gone, &QTimer::timeout, this, &NgPower::stopChanged);
    connect(Reloader::self(), &Reloader::told, this, [this](const QString &error) {
        // (a choice made meanwhile that was not saved is the worse news)
        if (!error.isEmpty() && m_error != "write"_L1) {
            m_error = error;
        }
        Q_EMIT changed();
        later();
    });
    connect(Kirigami::Platform::TabletModeWatcher::self(), &Kirigami::Platform::TabletModeWatcher::tabletModeChanged, this, &NgPower::later);
    listen();
    refresh();
}

void NgPower::listen()
{
    auto system = QDBusConnection::systemBus();
    auto session = QDBusConnection::sessionBus();
    // (all its devices: no path)
    system.connect(UPowerService, QString(), Properties, u"PropertiesChanged"_s, this, SLOT(later()));
    system.connect(UPowerService, UPowerPath, UPowerService, u"DeviceAdded"_s, this, SLOT(later()));
    system.connect(UPowerService, UPowerPath, UPowerService, u"DeviceRemoved"_s, this, SLOT(later()));
    for (const char *signal : {"profileChanged", "configurationReloaded", "supportedActionsChanged"}) {
        session.connect(PowerSettings::Service, PowerSettings::Path, PowerSettings::Service, QString::fromLatin1(signal), this, SLOT(later()));
    }
    session.connect(PowerSettings::Service, PowerSettings::Path, PowerSettings::Service, u"chargeStopThresholdChanged"_s, this, SLOT(stopChanged()));
    for (const char *signal : {"currentProfileChanged", "profileChoicesChanged", "profileHoldsChanged", "performanceDegradedReasonChanged", "performanceInhibitedReasonChanged"}) {
        session.connect(PowerSettings::Service, PowerSettings::ModePath, PowerSettings::ModeInterface, QString::fromLatin1(signal), this, SLOT(later()));
    }
    session.connect(AgentName, AgentPath, Properties, u"PropertiesChanged"_s, this, SLOT(later()));

    connect(new QDBusServiceWatcher(PowerSettings::Service, session, QDBusServiceWatcher::WatchForOwnerChange, this), &QDBusServiceWatcher::serviceOwnerChanged, this, [this](const QString &, const QString &, const QString &owner) {
        // (it has just read what was written)
        if (!owner.isEmpty() && m_error == "service"_L1) {
            m_error.clear();
            Q_EMIT changed();
        }
        later();
    });
    connect(new QDBusServiceWatcher(UPowerService, system, QDBusServiceWatcher::WatchForOwnerChange, this), &QDBusServiceWatcher::serviceOwnerChanged, this, &NgPower::later);
}

void NgPower::later()
{
    m_later.start();
}

void NgPower::ask(const std::shared_ptr<Round> &round, const QDBusMessage &message, bool system, const std::function<void(const QDBusMessage &)> &then, int patience)
{
    PowerSettings::ask(this, message, system, [round, then](const QDBusMessage &reply) {
        then(reply);
    }, patience);
}

void NgPower::refresh()
{
    if (m_round.lock()) {
        m_again = true;
        return;
    }
    const auto round = std::make_shared<Round>(this);
    m_round = round;
    Round *r = round.get(); // (each question keeps the round: these run only while it is there)

    // UPower: the computer, its batteries and the others'
    ask(round, PowerSettings::getAll(UPowerService, UPowerPath, UPowerService), true, [r](const QDBusMessage &reply) {
        r->upower = PowerSettings::mapOf(reply);
        r->picture.powerKnown = reply.type() == QDBusMessage::ReplyMessage;
    });
    ask(round, PowerSettings::getAll(UPowerService, UPowerAll, UPowerDevice), true, [r](const QDBusMessage &reply) {
        r->together = PowerSettings::mapOf(reply);
    });
    // (not a pointer that keeps the round, or it would never end)
    const std::weak_ptr<Round> weak = round;
    ask(round, QDBusMessage::createMethodCall(UPowerService, UPowerPath, UPowerService, u"EnumerateDevices"_s), true, [this, weak](const QDBusMessage &reply) {
        const auto round = weak.lock();
        round->enumerated = reply.type() == QDBusMessage::ReplyMessage;
        const auto paths = valueOf<QList<QDBusObjectPath>>(reply);
        round->devices.resize(paths.size());
        for (qsizetype i = 0; i < paths.size(); ++i) {
            Round *r = round.get();
            ask(round, PowerSettings::getAll(UPowerService, paths[i].path(), UPowerDevice), true, [r, i, path = paths[i].path()](const QDBusMessage &reply) {
                r->devices[i] = PowerSettings::mapOf(reply);
                r->devices[i].insert(u"path"_s, path);
                const auto error = QDBusError(reply).type();
                r->silent = r->silent || error == QDBusError::NoReply || error == QDBusError::Timeout || error == QDBusError::TimedOut;
            }, DevicePatience);
        }
    });

    // PowerDevil
    ask(round, call(u"currentProfile"_s), false, [r](const QDBusMessage &reply) {
        r->picture.service = reply.type() == QDBusMessage::ReplyMessage;
        r->picture.profile = valueOf<QString>(reply);
    });
    ask(round, call(u"chargeStopThreshold"_s), false, [r](const QDBusMessage &reply) {
        r->stop = valueOf<int>(reply, -1);
    });
    ask(round, call(u"isActionSupported"_s, {u"DPMSControl"_s}), false, [r](const QDBusMessage &reply) {
        // (when it does not answer, a screen that can go off is the rule)
        r->picture.can.insert(u"screen"_s, valueOf<bool>(reply, true));
    });
    for (const auto &[method, to] : {std::pair(u"CanSuspend"_s, &Round::sleep), std::pair(u"CanHibernate"_s, &Round::hibernate)}) {
        ask(round, QDBusMessage::createMethodCall(u"org.freedesktop.PowerManagement"_s, u"/org/freedesktop/PowerManagement"_s, u"org.freedesktop.PowerManagement"_s, method), false,
            [r, to](const QDBusMessage &reply) {
                r->*to = valueOf<bool>(reply);
            });
    }
    // (for when PowerDevil is not there to say it: it asks the same)
    for (const auto &[method, to] : {std::pair(u"CanSuspend"_s, &Round::logindSleep), std::pair(u"CanHibernate"_s, &Round::logindHibernate)}) {
        ask(round, QDBusMessage::createMethodCall(u"org.freedesktop.login1"_s, u"/org/freedesktop/login1"_s, u"org.freedesktop.login1.Manager"_s, method), true,
            [r, to](const QDBusMessage &reply) {
                const QString answer = valueOf<QString>(reply);
                r->*to = answer == "yes"_L1 || answer == "challenge"_L1;
            });
    }
    QDBusMessage machine = QDBusMessage::createMethodCall(u"org.freedesktop.systemd1"_s, u"/org/freedesktop/systemd1"_s, Properties, u"Get"_s);
    machine.setArguments({u"org.freedesktop.systemd1.Manager"_s, u"Virtualization"_s});
    ask(round, machine, true, [r](const QDBusMessage &reply) {
        r->computer.virtualMachine = !valueOf<QDBusVariant>(reply).variant().toString().isEmpty();
    });

    // the modes
    ask(round, modeCall(u"profileChoices"_s), false, [r](const QDBusMessage &reply) {
        r->picture.modes.insert(u"choices"_s, valueOf<QStringList>(reply));
    });
    for (const auto &[method, name] : {std::pair(u"currentProfile"_s, u"now"_s), std::pair(u"performanceDegradedReason"_s, u"slowed"_s), std::pair(u"performanceInhibitedReason"_s, u"barred"_s)}) {
        ask(round, modeCall(method), false, [r, name](const QDBusMessage &reply) {
            r->picture.modes.insert(name, valueOf<QString>(reply));
        });
    }
    ask(round, modeCall(u"profileHolds"_s), false, [r](const QDBusMessage &reply) {
        QVariantList holds;
        const auto found = valueOf<QList<QVariantMap>>(reply);
        for (const QVariantMap &hold : found) {
            const QString id = hold.value(u"ApplicationId"_s).toString();
            const auto service = KService::serviceByDesktopName(id);
            holds.append(QVariantMap{{u"name"_s, service ? service->name() : PowerSettings::programName(id)},
                                     {u"icon"_s, service ? service->icon() : QString()},
                                     {u"reason"_s, hold.value(u"Reason"_s).toString().simplified()},
                                     {u"mode"_s, hold.value(u"Profile"_s).toString()}});
        }
        r->picture.modes.insert(u"holds"_s, holds);
    });

    ask(round, PowerSettings::getAll(AgentName, AgentPath, AgentName), false, [r](const QDBusMessage &reply) {
        r->picture.awake = PowerSettings::inhibitions(PowerSettings::mapOf(reply).value(u"ActiveInhibitions"_s));
    });
}

void NgPower::finish(const Round &round)
{
    Picture picture = round.picture;
    m_computer = round.computer;
    m_computer.tablet = Kirigami::Platform::TabletModeWatcher::self()->isTabletMode();
    m_computer.canSuspend = picture.service ? round.sleep : round.logindSleep;

    const auto stop = [this, &round] {
        return m_gone.isActive() && round.stop == m_goneStop ? -1 : round.stop;
    };
    Batteries found = Batteries::read(round.devices, round.together, round.upower, stop());
    if (m_now.limit.value(u"on"_s).toBool() && found.limit.value(u"supported"_s).toBool() && !found.limit.value(u"on"_s).toBool()) {
        // (taken away by another program, that does not tell PowerDevil)
        limitGone(round.stop);
        PowerSettings::ask(this, call(u"reparseConfiguration"_s), false, [](const QDBusMessage &) { });
        found = Batteries::read(round.devices, round.together, round.upower, stop());
    }
    picture.battery = found.main;
    picture.batteries = found.each;
    picture.accessories = found.others;
    picture.limit = found.limit;
    picture.limited = found.limited;
    picture.can.insert(u"sleep"_s, m_computer.canSuspend);
    picture.can.insert(u"hibernate"_s, picture.service ? round.hibernate : round.logindHibernate);
    // (a battery that does not answer is not one that is not there: it is asked again, not for ever)
    const bool silent = round.silent && picture.battery.isEmpty();
    m_silences = silent ? m_silences + 1 : 0;
    if (silent && m_silences <= 5) {
        QTimer::singleShot(3000, this, &NgPower::later);
    }
    // (of the lid UPower speaks by itself, whatever its devices do)
    const QVariant lid = round.upower.value(u"LidIsPresent"_s);
    picture.powerKnown = picture.powerKnown && round.enumerated && !silent;
    picture.portable = picture.powerKnown ? !picture.battery.isEmpty() : m_ready ? m_now.portable : ComputerParts::self()->battery();
    picture.can.insert(u"lid"_s, lid.isValid() ? lid.toBool() : m_now.can.value(u"lid"_s, true).toBool());
    readSettings(picture);
    picture.modes[u"now"_s] = Reloader::self()->modeToShow(picture.modes.value(u"now"_s).toString());

    const bool news = !m_ready || !(picture == m_now);
    m_now = picture;
    m_ready = true;
    if (news) {
        Q_EMIT changed();
    }
    if (std::exchange(m_again, false)) {
        later();
    }
}

void NgPower::readSettings(Picture &picture)
{
    const auto config = PowerSettings::config();
    picture.settings.clear();
    for (auto it = profileOf().cbegin(); it != profileOf().cend(); ++it) {
        QVariantMap values = PowerSettings::values(config, it.value(), m_computer);
        if (const int action = values.value(u"action"_s).toInt(); action != PowerSettings::Nothing) {
            m_then[it.key()] = action;
        }
        values.insert(u"then"_s, m_then.value(it.key(), PowerSettings::Sleep));
        picture.settings.insert(it.key(), values);
    }
    picture.settings.insert(u"low"_s, PowerSettings::values(config, u"LowBattery"_s, m_computer));
    picture.lowLevel = config->group(u"BatteryManagement"_s).readEntry("BatteryLowLevel", 10);
}

void NgPower::set(const QString &where, const QString &what, int value)
{
    const QString profile = profileOf().value(where);
    const QVariantMap now = m_now.settings.value(where).toMap();
    if (profile.isEmpty() || !now.contains(what) || now.value(what).toInt() == value) {
        return;
    }
    // (the action as it is on the disk: another page may have changed it since it was read here)
    const int action = PowerSettings::values(PowerSettings::config(), profile, m_computer).value(u"action"_s).toInt();
    PowerSettings::Writer writer;
    const bool done = writer.write(PowerSettings::entriesFor(profile, what, value, action != PowerSettings::Nothing ? action : now.value(u"then"_s).toInt()));
    m_error = done ? QString() : u"write"_s;
    readSettings(m_now);
    if (done) {
        Reloader::self()->written(profile);
    }
    Q_EMIT changed();
}

void NgPower::setMode(const QString &mode)
{
    if (mode == m_modeAsked || (m_modeAsked.isEmpty() && mode == m_now.modes.value(u"now"_s).toString())) {
        return;
    }
    m_modeAsked = mode;
    m_modeFailed = false;
    Q_EMIT changed();
    Reloader::self()->chooseMode(mode, this, [this, mode, turn = ++m_modeTurn](bool done) {
        if (turn != m_modeTurn) {
            return; // (another was chosen meanwhile)
        }
        m_modeAsked.clear();
        m_modeFailed = !done;
        if (done) {
            m_now.modes[u"now"_s] = mode;
        }
        Q_EMIT changed();
        later();
    });
}

void NgPower::limitGone(int stop)
{
    m_goneStop = stop;
    m_gone.start();
}

void NgPower::stopChanged()
{
    m_goneStop = -1;
    later();
}

void NgPower::setLimit(bool on)
{
    // (only those that are not yet so: one that never accepts it has nothing to refuse when it is taken away)
    const QStringList paths = m_now.limited.keys(!on);
    if (m_limitWaits > 0 || paths.isEmpty()) {
        return;
    }
    m_limitAsked = on;
    m_limitRefused = false;
    m_limitFailed = false;
    m_limitWaits = int(paths.size());
    Q_EMIT changed();
    for (const QString &path : paths) {
        QDBusMessage message = QDBusMessage::createMethodCall(UPowerService, path, UPowerDevice, u"EnableChargeThreshold"_s);
        message.setArguments({on});
        message.setInteractiveAuthorizationAllowed(true);
        // (time to type a password, where one is asked)
        PowerSettings::ask(this, message, true, [this](const QDBusMessage &reply) {
            if (reply.type() != QDBusMessage::ReplyMessage) {
                const bool refused = reply.errorName().contains("NotAuthorized"_L1) || reply.errorName().contains("AccessDenied"_L1)
                    || reply.errorMessage().contains("not authorized"_L1, Qt::CaseInsensitive);
                (refused ? m_limitRefused : m_limitFailed) = true;
            }
            if (--m_limitWaits > 0) {
                return;
            }
            if (!m_limitRefused && !m_limitFailed) {
                if (!m_limitAsked) {
                    limitGone(m_now.limit.value(u"end"_s).toInt());
                }
                m_now.limit[u"on"_s] = m_limitAsked; // (until it is read again)
                m_now.limit[u"partly"_s] = false;
            }
            // PowerDevil keeps the numbers it read, for its own page: this makes it read them again, and nothing else
            PowerSettings::ask(this, call(u"reparseConfiguration"_s), false, [this](const QDBusMessage &) {
                later();
            });
            refresh();
            Q_EMIT changed();
        }, 180000);
    }
}

void NgPower::dismissError()
{
    m_error.clear();
    m_modeFailed = false;
    Q_EMIT changed();
}

void NgPower::openPage(const QString &pluginId)
{
    QProcess::startDetached(QCoreApplication::applicationFilePath(), {pluginId});
}

bool NgPower::ready() const
{
    return m_ready;
}

bool NgPower::service() const
{
    return m_now.service;
}

QVariantMap NgPower::battery() const
{
    return m_now.battery;
}

QVariantList NgPower::batteries() const
{
    return m_now.batteries;
}

QVariantList NgPower::accessories() const
{
    return m_now.accessories;
}

QVariantMap NgPower::limit() const
{
    QVariantMap limit = m_now.limit;
    limit.insert(u"busy"_s, m_limitWaits > 0);
    limit.insert(u"refused"_s, m_limitRefused);
    limit.insert(u"failed"_s, m_limitFailed);
    if (m_limitWaits > 0) {
        limit.insert(u"on"_s, m_limitAsked);
    }
    return limit;
}

QVariantMap NgPower::modes() const
{
    QVariantMap modes = m_now.modes;
    modes.insert(u"asked"_s, m_modeAsked);
    modes.insert(u"failed"_s, m_modeFailed);
    return modes;
}

QVariantMap NgPower::settings() const
{
    return m_now.settings;
}

QString NgPower::waiting() const
{
    return Reloader::self()->waiting();
}

bool NgPower::powerKnown() const
{
    return m_now.powerKnown;
}

bool NgPower::portable() const
{
    return m_now.portable;
}

QString NgPower::profile() const
{
    return m_now.profile;
}

int NgPower::lowLevel() const
{
    return m_now.lowLevel;
}

QVariantMap NgPower::can() const
{
    return m_now.can;
}

QVariantList NgPower::awake() const
{
    return m_now.awake;
}

QString NgPower::error() const
{
    return m_error;
}

ComputerParts *NgPower::parts() const
{
    return ComputerParts::self();
}

#include "moc_ngpower.cpp"
#include "ngpower.moc"
