/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "nglock.h"
#include "lockfacts.h"

#include <KAuthorized>
#include <KDirWatch>
#include <KPluginFactory>
#include <KUser>

#include <Kirigami/Platform/TabletModeWatcher>

#include <QCoreApplication>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusObjectPath>
#include <QDBusReply>
#include <QDBusServiceWatcher>
#include <QPointer>
#include <QProcess>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

K_PLUGIN_CLASS_WITH_JSON(NgLock, "kcm_nglock.json")

namespace
{
constexpr int Patience = 1500; // (milliseconds: what does not answer by then is not waited for)

const QString Locker = u"org.kde.screensaver"_s;
const QString LockerPath = u"/ScreenSaver"_s;
const QString Shortcuts = u"org.kde.kglobalaccel"_s;
const QString ShortcutsPath = u"/kglobalaccel"_s;
const QString ShortcutsInterface = u"org.kde.KGlobalAccel"_s;
const QString Accounts = u"org.freedesktop.Accounts"_s;
const QString UPower = u"org.freedesktop.UPower"_s;
const QString UPowerPath = u"/org/freedesktop/UPower"_s;

QString accountPath()
{
    return u"/org/freedesktop/Accounts/User%1"_s.arg(KUserId::currentEffectiveUserId().nativeId());
}

template<typename T>
T valueOf(const QDBusMessage &message, const T &otherwise = {})
{
    const QDBusReply<T> reply(message);
    return reply.isValid() ? reply.value() : otherwise;
}

// "a(ai)": four numbers for each combination
QList<QKeySequence> sequencesOf(const QDBusMessage &message)
{
    QList<QKeySequence> found;
    if (message.signature() != "a(ai)"_L1) {
        return found;
    }
    const auto list = message.arguments().constFirst().value<QDBusArgument>();
    list.beginArray();
    while (!list.atEnd()) {
        QList<int> keys;
        list.beginStructure();
        list >> keys;
        list.endStructure();
        keys.resize(4);
        const auto key = [&keys](int i) {
            return QKeyCombination::fromCombined(keys[i]);
        };
        if (const QKeySequence sequence(key(0), key(1), key(2), key(3)); keys[0] != 0) {
            found.append(sequence);
        }
    }
    list.endArray();
    return found;
}
}

struct NgLock::Round {
    explicit Round(NgLock *page)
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
    QPointer<NgLock> page;
    Picture picture;
    Facts facts;
};

NgLock::NgLock(QObject *parent, const KPluginMetaData &data)
    : KQuickConfigModule(parent, data)
    , m_config(KSharedConfig::openConfig(u"kscreenlockerrc"_s))
{
    setButtons(NoAdditionalButton);
    m_later.setSingleShot(true);
    m_later.setInterval(120);
    connect(&m_later, &QTimer::timeout, this, &NgLock::refresh);
    listen();
    refresh();
}

void NgLock::listen()
{
    // (whoever writes them, telling it or not)
    auto *watch = new KDirWatch(this);
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    for (const auto &file : {u"/kscreenlockerrc"_s, u"/powerdevilrc"_s}) {
        watch->addFile(folder + file);
    }
    connect(watch, &KDirWatch::dirty, this, &NgLock::later);
    connect(watch, &KDirWatch::created, this, &NgLock::later);
    connect(watch, &KDirWatch::deleted, this, &NgLock::later);

    auto session = QDBusConnection::sessionBus();
    session.connect(Shortcuts, ShortcutsPath, ShortcutsInterface, u"yourShortcutsChanged"_s, this, SLOT(later()));
    session.connect(PowerSettings::Service, PowerSettings::Path, PowerSettings::Service, u"profileChanged"_s, this, SLOT(later()));
    auto system = QDBusConnection::systemBus();
    system.connect(UPower, UPowerPath, UPower, u"DeviceAdded"_s, this, SLOT(later()));
    system.connect(UPower, UPowerPath, UPower, u"DeviceRemoved"_s, this, SLOT(later()));
    // (a password set, or taken away, on the page of the users)
    system.connect(Accounts, accountPath(), Accounts + u".User"_s, u"Changed"_s, this, SLOT(later()));
    auto *services = new QDBusServiceWatcher(this);
    services->setConnection(session);
    services->setWatchMode(QDBusServiceWatcher::WatchForOwnerChange);
    services->setWatchedServices({Locker, Shortcuts, PowerSettings::Service});
    connect(services, &QDBusServiceWatcher::serviceOwnerChanged, this, [this](const QString &name, const QString &, const QString &owner) {
        // (it has just read what was written)
        if (name == Locker && !owner.isEmpty() && std::exchange(m_stale, false)) {
            Q_EMIT changed();
        }
        later();
    });
    connect(Kirigami::Platform::TabletModeWatcher::self(), &Kirigami::Platform::TabletModeWatcher::tabletModeChanged, this, &NgLock::later);
}

void NgLock::later()
{
    m_later.start();
}

void NgLock::refresh()
{
    if (m_round.lock()) {
        m_again = true;
        return;
    }
    const auto round = std::make_shared<Round>(this);
    m_round = round;
    Round *r = round.get(); // (each question keeps the round: these run only while it is there)
    const auto ask = [this, &round](const QDBusMessage &message, bool system, const std::function<void(const QDBusMessage &)> &then) {
        PowerSettings::ask(
            this, message, system,
            [round, then](const QDBusMessage &reply) {
                then(reply);
            },
            Patience);
    };

    // (the bus itself answers this one)
    QDBusMessage owner = QDBusMessage::createMethodCall(u"org.freedesktop.DBus"_s, u"/org/freedesktop/DBus"_s, u"org.freedesktop.DBus"_s, u"NameHasOwner"_s);
    owner.setArguments({Locker});
    ask(owner, false, [r](const QDBusMessage &reply) {
        r->picture.service = valueOf<bool>(reply);
    });
    QDBusMessage keys = QDBusMessage::createMethodCall(Shortcuts, ShortcutsPath, ShortcutsInterface, u"shortcutKeys"_s);
    // (component and action; the names for people are not looked at)
    keys.setArguments({QStringList{u"ksmserver"_s, u"Lock Session"_s, QString(), QString()}});
    ask(keys, false, [r](const QDBusMessage &reply) {
        r->picture.keys = LockFacts::keys(sequencesOf(reply));
        r->picture.keys.insert(u"known"_s, reply.type() == QDBusMessage::ReplyMessage);
    });

    // when the screen goes off and the computer sleeps, which only PowerDevil sees to
    ask(QDBusMessage::createMethodCall(PowerSettings::Service, PowerSettings::Path, PowerSettings::Service, u"currentProfile"_s), false, [r](const QDBusMessage &reply) {
        r->facts.powerService = reply.type() == QDBusMessage::ReplyMessage;
        r->facts.profile = valueOf<QString>(reply);
    });
    ask(QDBusMessage::createMethodCall(u"org.freedesktop.PowerManagement"_s, u"/org/freedesktop/PowerManagement"_s, u"org.freedesktop.PowerManagement"_s, u"CanSuspend"_s), false,
        [r](const QDBusMessage &reply) {
            r->facts.computer.canSuspend = valueOf<bool>(reply);
            r->facts.noSleep = reply.type() == QDBusMessage::ReplyMessage && !r->facts.computer.canSuspend;
        });
    ask(QDBusMessage::createMethodCall(u"org.freedesktop.PowerManagement"_s, u"/org/freedesktop/PowerManagement"_s, u"org.freedesktop.PowerManagement"_s, u"CanHibernate"_s), false,
        [r](const QDBusMessage &reply) {
            r->facts.noHibernation = reply.type() == QDBusMessage::ReplyMessage && !valueOf<bool>(reply);
        });
    QDBusMessage machine = QDBusMessage::createMethodCall(u"org.freedesktop.systemd1"_s, u"/org/freedesktop/systemd1"_s, u"org.freedesktop.DBus.Properties"_s, u"Get"_s);
    machine.setArguments({u"org.freedesktop.systemd1.Manager"_s, u"Virtualization"_s});
    ask(machine, true, [r](const QDBusMessage &reply) {
        r->facts.computer.virtualMachine = !valueOf<QDBusVariant>(reply).variant().toString().isEmpty();
    });

    // a battery of its own, or a UPS: without one there is nothing to tell apart (not answering, it is as it was)
    round->picture.battery = m_now.battery;
    ask(PowerSettings::getAll(UPower, UPowerPath + u"/devices/DisplayDevice"_s, UPower + u".Device"_s), true, [r](const QDBusMessage &reply) {
        if (reply.type() == QDBusMessage::ReplyMessage) {
            r->picture.battery = PowerSettings::mapOf(reply).value(u"IsPresent"_s).toBool();
        }
    });
    ask(PowerSettings::getAll(UPower, UPowerPath, UPower), true, [r](const QDBusMessage &reply) {
        r->facts.lid = PowerSettings::mapOf(reply).value(u"LidIsPresent"_s, true).toBool();
    });

    round->picture.noPassword = m_now.noPassword; // (not answering, it is as it was)
    QDBusMessage account = QDBusMessage::createMethodCall(Accounts, accountPath(), u"org.freedesktop.DBus.Properties"_s, u"Get"_s);
    account.setArguments({QString(Accounts + u".User"_s), u"PasswordMode"_s});
    ask(account, true, [r](const QDBusMessage &reply) {
        if (reply.type() == QDBusMessage::ReplyMessage) {
            r->picture.noPassword = valueOf<QDBusVariant>(reply).variant().toInt() == 2; // (0: one; 1: to be chosen at the next login; 2: none)
        }
    });
}

void NgLock::readPower(Picture &picture, const Facts &facts)
{
    picture.power = {};
    picture.rests = false;
    picture.where.clear();
    picture.elsewhere.clear();
    picture.whereOff.clear();
    if (!facts.powerService || facts.profile.isEmpty()) {
        return;
    }
    PowerSettings::Computer computer = facts.computer;
    computer.tablet = Kirigami::Platform::TabletModeWatcher::self()->isTabletMode();
    const auto config = PowerSettings::config();
    const auto powerOf = [&config, &computer](const QString &profile) {
        const QVariantMap values = PowerSettings::values(config, profile, computer);
        return LockSettings::Power{.known = true, .off = values.value(u"off"_s).toInt(), .sleep = values.value(u"sleep"_s).toInt(), .action = values.value(u"action"_s).toInt()};
    };
    picture.power = powerOf(facts.profile);
    const bool plugged = facts.profile == "AC"_L1;
    const bool battery = picture.battery || !plugged;
    // (said only where it matters: with the same outcome, the plug changes nothing)
    if (battery) {
        const QString place = plugged ? u"plugged"_s : u"battery"_s;
        QVariantMap here = LockSettings::outcome(picture.values, picture.power);
        const QVariantMap other = LockSettings::outcome(picture.values, powerOf(plugged ? u"Battery"_s : u"AC"_s));
        QVariantMap there = other;
        picture.whereOff = here.take(u"off"_s) != there.take(u"off"_s) ? place : QString();
        if (here != there) {
            picture.where = place;
            picture.elsewhere = other;
        }
    }
    for (const auto &profile : battery ? QStringList{u"AC"_s, u"Battery"_s, u"LowBattery"_s} : QStringList{u"AC"_s}) {
        const QVariantMap values = PowerSettings::values(config, profile, computer);
        const auto sleeps = [](int action) {
            return action == PowerSettings::Sleep || action == PowerSettings::Hibernate;
        };
        picture.rests = picture.rests || (values.value(u"sleep"_s).toInt() > 0 && sleeps(values.value(u"action"_s).toInt())) || (facts.lid && sleeps(values.value(u"lid"_s).toInt()));
    }
}

void NgLock::finish(Round &round)
{
    Picture &picture = round.picture;
    m_config->reparseConfiguration();
    picture.values = LockSettings::read(*m_config);
    picture.picture = LockFacts::picture(*m_config);
    picture.entersAlone = LockFacts::entersAlone(KUser(KUser::UseEffectiveUID).loginName());
    m_facts = round.facts;
    readPower(picture, m_facts);
    m_now = picture;
    if (m_now.service && std::exchange(m_untold, false)) {
        tellAgain();
    }
    const bool first = !std::exchange(m_ready, true);
    const QVariantMap all{{u"settings"_s, settings()}, {u"outcome"_s, outcome()}, {u"power"_s, power()}, {u"keys"_s, keys()}, {u"picture"_s, m_now.picture},
                          {u"others"_s, QVariantList{m_now.service, m_now.entersAlone, m_now.noPassword}}};
    if (first || all != m_shown) {
        m_shown = all;
        Q_EMIT changed();
    }
    if (std::exchange(m_again, false)) {
        later();
    }
}

void NgLock::set(const QString &what, double value)
{
    const bool done = LockSettings::write(m_config, what, value);
    m_unsaved = !done;
    m_now.values = LockSettings::read(*m_config);
    readPower(m_now, m_facts);
    m_shown.clear(); // (what is read next may be again what was shown before this)
    Q_EMIT changed();
    if (done && m_now.service) {
        tellAgain();
    } else if (done) {
        m_untold = true; // (it may have come meanwhile, and have read the old ones)
    }
    later();
}

void NgLock::tellAgain()
{
    PowerSettings::ask(this, QDBusMessage::createMethodCall(Locker, LockerPath, Locker, u"configure"_s), false, [this](const QDBusMessage &reply) {
        const bool well = reply.type() == QDBusMessage::ReplyMessage;
        if (std::exchange(m_stale, !well) == well) {
            Q_EMIT changed();
        }
    });
}

void NgLock::lockNow()
{
    PowerSettings::ask(this, QDBusMessage::createMethodCall(Locker, LockerPath, u"org.freedesktop.ScreenSaver"_s, u"Lock"_s), false, [this](const QDBusMessage &reply) {
        const auto went = [this](bool well) {
            if (std::exchange(m_lockFailed, !well) == well) {
                Q_EMIT changed();
            }
        };
        if (reply.type() != QDBusMessage::ReplyMessage) {
            went(false);
            return;
        }
        // It answers before the lock is on the screen, and lets go at once if that cannot start: looked at a moment later,
        // too soon for anyone to have opened it.
        QTimer::singleShot(300, this, [this, went] {
            PowerSettings::ask(this, QDBusMessage::createMethodCall(Locker, LockerPath, u"org.freedesktop.ScreenSaver"_s, u"GetActive"_s), false, [went](const QDBusMessage &reply) {
                went(valueOf<bool>(reply, true));
            });
        });
    });
}

void NgLock::dismissError()
{
    (m_unsaved ? m_unsaved : m_stale) = false;
    Q_EMIT changed();
}

void NgLock::dismissLockFailed()
{
    m_lockFailed = false;
    Q_EMIT changed();
}

void NgLock::openPage(const QString &pluginId)
{
    QProcess::startDetached(QCoreApplication::applicationFilePath(), {pluginId});
}

bool NgLock::ready() const
{
    return m_ready;
}

bool NgLock::service() const
{
    return m_now.service;
}

bool NgLock::allowed() const
{
    return KAuthorized::authorizeAction(u"lock_screen"_s);
}

QVariantMap NgLock::settings() const
{
    return LockSettings::toMap(m_now.values);
}

QVariantMap NgLock::outcome() const
{
    return LockSettings::outcome(m_now.values, m_now.power);
}

QVariantMap NgLock::power() const
{
    return {{u"known"_s, m_now.power.known}, {u"rests"_s, m_now.rests}, {u"sleeps"_s, !(m_facts.noSleep && m_facts.noHibernation)}, {u"where"_s, m_now.where}, {u"elsewhere"_s, m_now.elsewhere}, {u"whereOff"_s, m_now.whereOff}};
}

QVariantMap NgLock::keys() const
{
    return m_now.keys;
}

QVariantMap NgLock::picture() const
{
    return m_now.picture;
}

bool NgLock::entersAlone() const
{
    return m_now.entersAlone;
}

bool NgLock::noPassword() const
{
    return m_now.noPassword;
}

QString NgLock::error() const
{
    return m_unsaved ? u"write"_s : m_stale ? u"service"_s : QString();
}

bool NgLock::lockFailed() const
{
    return m_lockFailed;
}

#include "moc_nglock.cpp"
#include "nglock.moc"
