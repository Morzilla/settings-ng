/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "ngpointer.h"

#include <KDirWatch>
#include <KPluginFactory>

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusPendingCallWatcher>
#include <QDBusServiceWatcher>
#include <QDBusVariant>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>

#include <memory>

using namespace Qt::StringLiterals;
using namespace NgPointers;

K_PLUGIN_CLASS_WITH_JSON(NgPointer, "kcm_ngpointer.json")

namespace
{
constexpr auto KWin = "org.kde.KWin"_L1;
constexpr auto ManagerPath = "/org/kde/KWin/InputDevice"_L1;
constexpr auto Manager = "org.kde.KWin.InputDeviceManager"_L1;
constexpr auto Interface = "org.kde.KWin.InputDevice"_L1;
constexpr auto Properties = "org.freedesktop.DBus.Properties"_L1;

constexpr int Patience = 4000;
// (KWin writes its file at every change: a slider that is being dragged asks for a few a second, and for the last one)
constexpr int Pace = 120;
constexpr int Seconds = 15;

const QStringList Known{u"enabled"_s, u"pointerAcceleration"_s, u"scrollFactor"_s, u"naturalScroll"_s, u"tapToClick"_s, u"disableWhileTyping"_s, u"disableEventsOnExternalMouse"_s, u"leftHanded"_s};

const QList<std::pair<Kind, QString>> &kinds()
{
    static const QList<std::pair<Kind, QString>> all{{Kind::Touchpad, u"touchpad"_s}, {Kind::Mouse, u"mouse"_s}, {Kind::Stick, u"stick"_s}};
    return all;
}

Kind kindNamed(const QString &name)
{
    for (const auto &[kind, its] : kinds()) {
        if (its == name) {
            return kind;
        }
    }
    return Kind::None;
}

QString pathOf(const QString &sysName)
{
    return ManagerPath + u'/' + sysName;
}

bool alike(const QVariant &one, const QVariant &other)
{
    if (one.typeId() == QMetaType::Double || other.typeId() == QMetaType::Double) {
        return qAbs(one.toDouble() - other.toDouble()) < 0.001;
    }
    return one == other;
}

QByteArray inputProperties(const QString &sysName)
{
    QFile file(u"/sys/class/input/"_s + sysName + u"/device/properties"_s);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

// what the kernel says of a device, beside what KWin does
Device described(const QString &sysName, const QVariantMap &properties)
{
    const QString path = u"/sys/class/input/"_s + sysName + u"/device"_s;
    QFile bus(path + u"/id/bustype"_s);
    return {sysName, kindOf(properties, inputProperties(sysName)), properties, bus.open(QIODevice::ReadOnly) ? bus.readAll().trimmed().toUInt(nullptr, 16) : 0,
            QFileInfo(path).canonicalFilePath().contains("/devices/virtual/misc/uhid/"_L1)};
}

bool tooLate(const QDBusError &error)
{
    return error.type() == QDBusError::NoReply || error.type() == QDBusError::TimedOut || error.type() == QDBusError::Timeout;
}

// (what takes the pointer away, if there is no other)
bool leavesWithout(const QString &property, const QVariant &value)
{
    return (property == "enabled"_L1 && !value.toBool()) || (property == "disableEventsOnExternalMouse"_L1 && value.toBool());
}

QString guardProgram()
{
    const QString name = u"ng-settings-pointer-guard"_s;
    // (the second one: installed under another prefix than it was built for)
    return QStandardPaths::findExecutable(name, {QStringLiteral(NG_LIBEXECDIR), QDir::cleanPath(QCoreApplication::applicationDirPath() + u"/../libexec"_s)});
}
}

NgPointer::NgPointer(QObject *parent, const KPluginMetaData &data)
    : KQuickConfigModule(parent, data)
    , m_state(u"asking"_s)
{
    setButtons(NoAdditionalButton);

    m_readSoon.setSingleShot(true);
    m_readSoon.setInterval(120);
    connect(&m_readSoon, &QTimer::timeout, this, &NgPointer::read);
    m_patience.setSingleShot(true);
    m_patience.setInterval(10000);
    connect(&m_patience, &QTimer::timeout, this, [this] {
        m_state = u"none"_s;
        m_devices.clear();
        picture();
    });

    auto bus = QDBusConnection::sessionBus();
    bus.connect(KWin, ManagerPath, Manager, u"deviceAdded"_s, this, SLOT(deviceAdded(QString)));
    bus.connect(KWin, ManagerPath, Manager, u"deviceRemoved"_s, this, SLOT(deviceRemoved(QString)));
    bus.connect(KWin, {}, Properties, u"PropertiesChanged"_s, {QString(Interface)}, QString(), this, SLOT(propertiesChanged(QDBusMessage)));
    auto *watcher = new QDBusServiceWatcher(KWin, bus, QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(watcher, &QDBusServiceWatcher::serviceOwnerChanged, this, [this](const QString &, const QString &, const QString &owner) {
        ++m_reading;
        m_writes.clear();
        if (owner.isEmpty()) {
            if (m_state != "none"_L1) {
                m_state = u"away"_s;
                m_patience.start();
            }
        } else {
            m_readSoon.start();
        }
        picture();
        Q_EMIT settle();
    });
    // (KWin does not say when another program changes a device, but it writes it down)
    auto *file = new KDirWatch(this);
    file->addFile(QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) + u"/kcminputrc"_s);
    connect(file, &KDirWatch::dirty, &m_readSoon, qOverload<>(&QTimer::start));
    connect(file, &KDirWatch::created, &m_readSoon, qOverload<>(&QTimer::start));

    picture();
    read();
}

NgPointer::~NgPointer()
{
    // (what was still waiting its turn goes out without waiting for the answer; what is in question is the guard's)
    for (auto it = m_writes.cbegin(); it != m_writes.cend(); ++it) {
        const auto &[sysName, property] = it.key();
        if (!alike(it->wanted, it->sent) && !(m_questionOf.contains(sysName) && m_question.value(u"property"_s) == property)) {
            auto message = QDBusMessage::createMethodCall(KWin, pathOf(sysName), Properties, u"Set"_s);
            message.setArguments({QString(Interface), property, QVariant::fromValue(QDBusVariant(it->wanted))});
            message.setAutoStartService(false);
            QDBusConnection::sessionBus().send(message);
        }
    }
    if (m_guard) {
        // (with the page gone the question has no answer: the guard, which outlives this, sees it and gives the pointer back)
        m_guard->disconnect(this);
        m_guard->closeWriteChannel();
        m_guard->kill();
        m_guard->waitForFinished(500);
    }
}

// --- what KWin says

void NgPointer::call(const QString &path, const QString &method, const QVariantList &arguments, const std::function<void(const QDBusMessage &)> &then)
{
    auto message = QDBusMessage::createMethodCall(KWin, path, Properties, method);
    message.setArguments(arguments);
    // (a program that is not running is not started for this)
    message.setAutoStartService(false);
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message, Patience), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [watcher, then] {
        watcher->deleteLater();
        then(watcher->reply());
    });
}

void NgPointer::refresh()
{
    if (!m_readSoon.isActive()) {
        m_readSoon.start();
    }
}

void NgPointer::read()
{
    m_readSoon.stop();
    const int mine = ++m_reading;
    call(ManagerPath, u"Get"_s, {QString(Manager), u"devicesSysNames"_s}, [this, mine](const QDBusMessage &reply) {
        if (mine != m_reading) {
            return;
        }
        if (reply.type() == QDBusMessage::ErrorMessage) {
            unreadable(QDBusError(reply));
        } else {
            readDevices(mine, reply.arguments().value(0).value<QDBusVariant>().variant().toStringList());
        }
    });
}

void NgPointer::readDevices(int mine, const QStringList &sysNames)
{
    struct Answers {
        QHash<QString, QVariantMap> found;
        qsizetype missing;
        QDBusError late;
    };
    const auto answers = std::make_shared<Answers>(Answers{{}, sysNames.size(), {}});
    const auto finish = [this, sysNames, answers] {
        if (answers->late.isValid()) {
            // (busy, not unplugged: what was known stays)
            unreadable(answers->late);
            return;
        }
        QList<Device> now;
        for (const QString &sysName : sysNames) {
            if (Device one = described(sysName, answers->found.value(sysName)); one.kind != Kind::None) {
                now.append(std::move(one));
            }
        }
        m_devices = withoutGhosts(std::move(now));
        m_state = u"here"_s;
        m_patience.stop();
        picture();
    };
    if (sysNames.isEmpty()) {
        finish();
        return;
    }
    for (const QString &sysName : sysNames) {
        call(pathOf(sysName), u"GetAll"_s, {QString(Interface)}, [this, mine, sysName, answers, finish](const QDBusMessage &reply) {
            if (mine != m_reading) {
                return;
            }
            // (one unplugged meanwhile has no answer)
            if (reply.type() == QDBusMessage::ReplyMessage) {
                answers->found.insert(sysName, qdbus_cast<QVariantMap>(reply.arguments().value(0)));
            } else if (const QDBusError error(reply); tooLate(error)) {
                answers->late = error;
            }
            if (--answers->missing == 0) {
                finish();
            }
        });
    }
}

void NgPointer::unreadable(const QDBusError &error)
{
    if (tooLate(error)) {
        // (busy: asked again, without a word if the answer was there before)
        if (m_state == "asking"_L1 || m_state == "away"_L1) {
            m_state = u"away"_s;
            if (!m_patience.isActive()) {
                m_patience.start();
            }
        }
        QTimer::singleShot(1500, this, [this, mine = m_reading] {
            if (mine == m_reading) {
                read();
            }
        });
    } else if (m_state != "away"_L1 || error.type() != QDBusError::ServiceUnknown) {
        m_state = u"none"_s;
        m_devices.clear();
        m_patience.stop();
    }
    picture();
}

void NgPointer::deviceAdded(const QString &)
{
    m_readSoon.start();
}

void NgPointer::deviceRemoved(const QString &sysName)
{
    ++m_reading; // (an answer on its way may still have it)
    m_devices.removeIf([&sysName](const Device &device) {
        return device.sysName == sysName;
    });
    m_writes.removeIf([&sysName](const auto &write) {
        return write.key().first == sysName;
    });
    picture();
    if (!m_question.isEmpty()) {
        const QVariantMap question = m_question;
        if (m_questionOf.removeAll(sysName) > 0) {
            m_questionLost = true;
        }
        if (m_questionOf.isEmpty()) {
            endQuestion();
            if (question.value(u"until"_s).toDouble() > 0) {
                setTrouble(question.value(u"kind"_s).toString(), question.value(u"property"_s).toString(), u"lost"_s);
            }
        } else if (leftWithout(sure(), m_questionOf) == Left::Nothing) {
            takeBack();
            setTrouble(question.value(u"kind"_s).toString(), question.value(u"property"_s).toString(), u"gone"_s);
        }
    }
    m_readSoon.start();
}

void NgPointer::propertiesChanged(const QDBusMessage &message)
{
    const QString sysName = message.path().section(u'/', -1);
    const auto news = qdbus_cast<QVariantMap>(message.arguments().value(1));
    for (Device &device : m_devices) {
        if (device.sysName == sysName) {
            device.properties.insert(news);
            picture();
        }
    }
}

const Device *NgPointer::device(const QString &sysName) const
{
    const auto found = std::find_if(m_devices.cbegin(), m_devices.cend(), [&sysName](const Device &device) {
        return device.sysName == sysName;
    });
    return found == m_devices.cend() ? nullptr : &*found;
}

QVariant NgPointer::value(const Device &device, const QString &property) const
{
    const auto asked = m_writes.constFind({device.sysName, property});
    return asked == m_writes.cend() ? device.properties.value(property) : asked->wanted;
}

QList<Device> NgPointer::sure() const
{
    QList<Device> devices = m_devices;
    for (Device &device : devices) {
        device.properties[u"enabled"_s] = device.enabled() && value(device, u"enabled"_s).toBool();
        const QString rests = u"disableEventsOnExternalMouse"_s;
        device.properties[rests] = device.properties.value(rests).toBool() || value(device, rests).toBool();
    }
    return devices;
}

QStringList NgPointer::targets(Kind kind) const
{
    const auto entries = entriesOf(m_devices, kind);
    const QString chosen = m_chosen.value(kinds().at(int(kind) - 1).second).id;
    QStringList all;
    for (const Entry &entry : entries) {
        if (entry.id == chosen) {
            return entry.sysNames;
        }
        all += entry.sysNames;
    }
    return all;
}

QVariantMap NgPointer::pictureOf(Kind kind) const
{
    const QStringList its = targets(kind);
    QStringList names;
    for (const Entry &entry : entriesOf(m_devices, kind)) {
        if (!entry.sysNames.isEmpty() && its.contains(entry.sysNames.constFirst())) {
            names.append(entry.name);
        }
    }
    QVariantMap can;
    QVariantMap values;
    QVariantMap standard;
    QVariantMap mixed;
    for (const QString &property : Known) {
        for (const QString &sysName : its) {
            const Device &one = *device(sysName);
            if (!one.supports(property)) {
                continue;
            }
            const QVariant now = value(one, property);
            if (!can.contains(property)) {
                can.insert(property, true);
                values.insert(property, now);
                standard.insert(property, property == "scrollFactor"_L1 ? QVariant(1.0) : one.properties.value(u"default"_s + property.at(0).toUpper() + property.mid(1)));
            } else if (!alike(values.value(property), now)) {
                // (the two halves of one mouse are not a choice to make)
                if (names.size() > 1) {
                    mixed.insert(property, true);
                }
                // (one that is on is enough to say that they are)
                if (property == "enabled"_L1) {
                    values.insert(property, true);
                }
            }
        }
    }
    // (a stick scrolls while a button is held)
    const bool held = std::any_of(its.cbegin(), its.cend(), [this](const QString &sysName) {
        return device(sysName)->properties.value(u"scrollOnButtonDown"_s).toBool();
    });
    return {{u"there"_s, !its.isEmpty()}, {u"which"_s, its.join(u' ')}, {u"held"_s, held}, {u"names"_s, names.join(u", "_s)}, {u"can"_s, can}, {u"values"_s, values}, {u"standard"_s, standard}, {u"mixed"_s, mixed}};
}

void NgPointer::picture()
{
    m_pictures.clear();
    QVariantMap several;
    for (const auto &[kind, name] : kinds()) {
        const auto entries = entriesOf(m_devices, kind);
        m_pictures.insert(name, pictureOf(kind));
        if (entries.size() > 1) {
            QVariantList list;
            for (const Entry &entry : entries) {
                list.append(QVariantMap{{u"id"_s, entry.id}, {u"name"_s, entry.name}});
            }
            several.insert(name, list);
        }
    }
    QList<Device> now = m_devices;
    for (Device &device : now) {
        for (const QString &property : {u"enabled"_s, u"disableEventsOnExternalMouse"_s}) {
            device.properties.insert(property, value(device, property));
        }
    }
    m_stranded = m_state == "here"_L1 && isStranded(now);
    Q_EMIT changed();
    if (several != m_several) {
        m_several = several;
        Q_EMIT severalChanged();
    }
}

// --- what one asks of it

void NgPointer::set(const QString &kind, const QString &property, const QVariant &asked)
{
    const Kind which = kindNamed(kind);
    if (which == Kind::None || !Known.contains(property) || m_state != "here"_L1) {
        Q_EMIT settle();
        return;
    }
    // (from QML a whole number comes as one)
    const bool number = property == "pointerAcceleration"_L1 || property == "scrollFactor"_L1;
    const QVariant value = number ? QVariant(asked.toDouble()) : QVariant(asked.toBool());
    setTrouble({}, {}, {});

    QStringList its = targets(which);
    its.removeIf([this, &property](const QString &sysName) {
        return !device(sysName)->supports(property);
    });
    if (its.isEmpty()) {
        return;
    }
    if (leavesWithout(property, value)) {
        // one at a time
        if (!m_question.isEmpty()) {
            Q_EMIT settle();
            return;
        }
        const bool acts = property == "enabled"_L1 || hasMouse(m_devices);
        const Left left = leftWithout(sure(), its);
        if (acts && left == Left::Nothing) {
            setTrouble(kind, property, u"alone"_s);
            Q_EMIT settle();
            return;
        }
        if (acts && left == Left::Outside) {
            // (one that is so already is not in question: it would be "given back" what it did not have)
            its.removeIf([this, &property, &value](const QString &sysName) {
                return alike(this->value(*device(sysName), property), value);
            });
            if (its.isEmpty()) {
                Q_EMIT settle();
            } else {
                ask(kind, property, value, its);
            }
            return;
        }
    } else if (!m_question.isEmpty() && m_question.value(u"kind"_s) == kind && m_question.value(u"property"_s) == property) {
        takeBack();
        return;
    }
    for (const QString &sysName : std::as_const(its)) {
        write(sysName, kind, property, value);
    }
}

void NgPointer::choose(const QString &kind, const QString &id)
{
    m_chosen.remove(kind);
    for (const Entry &entry : entriesOf(m_devices, kindNamed(kind))) {
        if (entry.id == id) {
            m_chosen.insert(kind, entry);
        }
    }
    setTrouble({}, {}, {});
    picture();
    Q_EMIT settle();
}

void NgPointer::write(const QString &sysName, const QString &kind, const QString &property, const QVariant &value)
{
    const Key key{sysName, property};
    Write &write = m_writes[key];
    write.wanted = value;
    write.kind = kind;
    if (!write.busy) {
        send(key);
    }
    picture();
}

void NgPointer::send(const Key &key)
{
    Write &write = m_writes[key];
    write.busy = true;
    write.sent = write.wanted;
    call(pathOf(key.first), u"Set"_s, {QString(Interface), key.second, QVariant::fromValue(QDBusVariant(write.wanted))}, [this, key](const QDBusMessage &reply) {
        if (!m_writes.contains(key)) {
            return;
        }
        if (reply.type() == QDBusMessage::ErrorMessage) {
            notWritten(key, QDBusError(reply));
            return;
        }
        QTimer::singleShot(Pace, this, [this, key] {
            const auto write = m_writes.constFind(key);
            if (write == m_writes.cend()) {
                return;
            }
            if (!alike(write->wanted, write->sent)) {
                send(key);
            } else {
                verify(key);
            }
        });
    });
}

// (KWin does not say when the device would not have it)
void NgPointer::verify(const Key &key)
{
    call(pathOf(key.first), u"Get"_s, {QString(Interface), key.second}, [this, key](const QDBusMessage &reply) {
        const auto write = m_writes.constFind(key);
        if (write == m_writes.cend()) {
            return;
        }
        if (reply.type() == QDBusMessage::ErrorMessage) {
            notWritten(key, QDBusError(reply));
        } else if (!alike(write->wanted, write->sent)) {
            send(key);
        } else {
            written(key, reply.arguments().value(0).value<QDBusVariant>().variant());
        }
    });
}

void NgPointer::written(const Key &key, const QVariant &now)
{
    const Write write = m_writes.take(key);
    for (Device &device : m_devices) {
        if (device.sysName == key.first) {
            device.properties.insert(key.second, now);
        }
    }
    const bool asked = m_question.value(u"property"_s) == key.second && m_questionOf.contains(key.first);
    if (!alike(now, write.wanted)) {
        setTrouble(write.kind, key.second, u"failed"_s);
        Q_EMIT settle();
        if (asked && alike(now, m_before)) {
            if (m_questionOf.size() == 1) {
                endQuestion();
            } else {
                // (the others may be off: all of them go back, with the guard behind it)
                takeBack();
            }
        }
    } else if (asked && m_question.contains(u"back"_s)) {
        // it is back, on all of them: the guard may go
        const bool all = std::all_of(m_questionOf.cbegin(), m_questionOf.cend(), [this, &key](const QString &sysName) {
            const Device *one = device(sysName);
            return !one || alike(one->properties.value(key.second), m_before);
        });
        if (all) {
            endQuestion();
        }
    } else if (m_late == key.second && m_trouble.isEmpty()) {
        // (nobody answered, and it is only now that it is back)
        setTrouble(write.kind, key.second, u"time"_s);
    }
    picture();
}

void NgPointer::notWritten(const Key &key, const QDBusError &error)
{
    const Write write = m_writes.take(key);
    picture();
    Q_EMIT settle();
    // (it was unplugged just then: nothing to complain about)
    if (error.type() == QDBusError::UnknownObject || error.type() == QDBusError::ServiceUnknown || error.type() == QDBusError::Disconnected) {
        refresh();
        return;
    }
    setTrouble(write.kind, key.second, u"failed"_s);
    if (m_question.value(u"property"_s) == key.second && m_questionOf.contains(key.first) && !m_question.contains(u"back"_s)) {
        if (m_questionOf.size() == 1 && !tooLate(error)) {
            // (refused outright: it is as it was)
            endQuestion();
        } else {
            // (whatever was turned off goes back on, with the guard behind it)
            takeBack();
        }
    }
    refresh();
}

void NgPointer::setTrouble(const QString &kind, const QString &property, const QString &why)
{
    const QVariantMap trouble = why.isEmpty() ? QVariantMap() : QVariantMap{{u"kind"_s, kind}, {u"property"_s, property}, {u"why"_s, why}};
    if (trouble != m_trouble) {
        m_trouble = trouble;
        Q_EMIT troubleChanged();
    }
}

// --- a pointer turned off with only a mouse (or the like) left: kept off if one says so, with that one, in time

void NgPointer::ask(const QString &kind, const QString &property, const QVariant &value, const QStringList &sysNames)
{
    // (first the guard, then the change: without the one there is not the other)
    const bool mouse = std::any_of(m_devices.cbegin(), m_devices.cend(), [&sysNames](const Device &device) {
        return device.kind == Kind::Mouse && device.enabled() && !device.isVirtual() && !sysNames.contains(device.sysName);
    });
    m_question = {{u"kind"_s, kind}, {u"property"_s, property}, {u"until"_s, 0.0}, {u"mouse"_s, mouse}};
    m_questionOf = sysNames;
    m_questionLost = false;
    m_late.clear();
    m_before = !value.toBool();
    QStringList arguments{property, m_before.toBool() ? u"true"_s : u"false"_s, QString::number(Seconds)};
    for (const QString &sysName : sysNames) {
        arguments << sysName << device(sysName)->name();
    }
    auto *guard = new QProcess(this);
    m_guard = guard;
    guard->setProcessChannelMode(QProcess::ForwardedErrorChannel);
    const auto noGuard = [this, guard, kind, property] {
        if (m_guard == guard) {
            endQuestion();
            setTrouble(kind, property, u"failed"_s);
            Q_EMIT settle();
        }
    };
    connect(guard, &QProcess::errorOccurred, this, [noGuard](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            noGuard();
        }
    });
    connect(guard, &QProcess::readyReadStandardOutput, this, [this, guard, kind, property, value, noGuard] {
        const QByteArray said = guard->readAllStandardOutput();
        if (m_guard != guard) {
            return;
        }
        if (said.contains("waiting")) {
            // (time is up, or the page let go: what is there is back, and the guard waits for what was unplugged)
            for (const QString &sysName : std::as_const(m_questionOf)) {
                m_writes.remove({sysName, property});
            }
            m_questionLost = true;
            endQuestion();
            setTrouble(kind, property, u"lost"_s);
            Q_EMIT settle();
            read();
            return;
        }
        if (m_question.value(u"until"_s).toDouble() > 0 || !said.startsWith("ready ")) {
            return;
        }
        const double until = said.mid(6).trimmed().toDouble();
        if (until <= QDateTime::currentMSecsSinceEpoch()) {
            // (this page stood still meanwhile, and nobody would turn it back on: it is not turned off, and there is
            // nothing for the guard to put back, now or later)
            noGuard();
            guard->kill();
            return;
        }
        m_question.insert(u"until"_s, until);
        Q_EMIT questionChanged();
        for (const QString &sysName : std::as_const(m_questionOf)) {
            write(sysName, kind, property, value);
        }
    });
    connect(guard, &QProcess::finished, this, [this, guard, kind, property, noGuard](int code, QProcess::ExitStatus status) {
        guard->deleteLater();
        if (m_guard != guard) {
            return;
        }
        if (m_question.value(u"until"_s).toDouble() == 0) {
            noGuard();
            return;
        }
        const bool gaveBack = status == QProcess::NormalExit && code == 0;
        if (gaveBack) {
            for (Device &device : m_devices) {
                if (m_questionOf.contains(device.sysName)) {
                    m_writes.remove({device.sysName, property});
                    device.properties.insert(property, m_before);
                }
            }
        }
        const QStringList its = m_questionOf;
        const QVariant before = m_before;
        m_guard = nullptr;
        endQuestion();
        if (!gaveBack) {
            for (const QString &sysName : its) {
                if (device(sysName)) {
                    write(sysName, kind, property, before);
                }
            }
        }
        // (written by this page then, it is said once it is seen to be so)
        m_late = gaveBack ? QString() : property;
        setTrouble(kind, property, gaveBack ? u"time"_s : QString());
        picture();
        Q_EMIT settle();
        read();
    });
    guard->start(guardProgram(), arguments);
    Q_EMIT questionChanged();
}

void NgPointer::keep()
{
    // (at the last moment it is too late: the guard is giving it back)
    const double until = m_question.value(u"until"_s).toDouble();
    if (until > 0 && QDateTime::currentMSecsSinceEpoch() < until && !m_question.contains(u"back"_s)) {
        endQuestion(true);
    }
}

void NgPointer::takeBack()
{
    if (m_question.isEmpty() || m_question.contains(u"back"_s)) {
        return;
    }
    if (m_question.value(u"until"_s).toDouble() == 0) {
        // (nothing has been turned off yet)
        endQuestion();
        Q_EMIT settle();
        return;
    }
    // (the guard stays until it is seen to be back)
    m_question.insert(u"back"_s, true);
    Q_EMIT questionChanged();
    for (const QString &sysName : std::as_const(m_questionOf)) {
        if (device(sysName)) {
            write(sysName, m_question.value(u"kind"_s).toString(), m_question.value(u"property"_s).toString(), m_before);
        }
    }
    Q_EMIT settle();
}

void NgPointer::endQuestion(bool kept)
{
    if (QProcess *guard = m_guard) {
        m_guard = nullptr;
        if (m_questionLost && !kept) {
            // (KWin remembers it as turned off: the guard goes on looking for it, and turns it back on when it returns)
            guard->closeWriteChannel();
            connect(guard, &QProcess::finished, this, [this](int code) {
                if (code == 0 && m_trouble.value(u"why"_s) == "lost"_L1) {
                    // (it is back, and on)
                    setTrouble({}, {}, {});
                }
                refresh();
            });
        } else {
            if (kept) {
                const QString kind = m_question.value(u"kind"_s).toString();
                const QString property = m_question.value(u"property"_s).toString();
                connect(guard, &QProcess::finished, this, [this, kind, property](int code) {
                    if (code == 0) {
                        // (it did not hear it in time)
                        setTrouble(kind, property, u"time"_s);
                        refresh();
                    }
                });
            }
            guard->write("keep\n");
            // (at once: the page may be closed the next moment)
            guard->waitForBytesWritten(300);
        }
    }
    m_questionLost = false;
    m_question.clear();
    m_questionOf.clear();
    Q_EMIT questionChanged();
}

void NgPointer::openPage(const QString &pluginId)
{
    // the program is unique: started again with a page, the window that is open shows it
    QProcess::startDetached(QCoreApplication::applicationFilePath(), {pluginId});
}

QString NgPointer::state() const
{
    return m_state;
}

QVariantMap NgPointer::touchpad() const
{
    return m_pictures.value(u"touchpad"_s).toMap();
}

QVariantMap NgPointer::mouse() const
{
    return m_pictures.value(u"mouse"_s).toMap();
}

QVariantMap NgPointer::stick() const
{
    return m_pictures.value(u"stick"_s).toMap();
}

QVariantMap NgPointer::several() const
{
    return m_several;
}

QVariantMap NgPointer::chosen() const
{
    QVariantMap result;
    const QVariantMap away = missing();
    for (const auto &[kind, name] : kinds()) {
        const Entry chosen = m_chosen.value(name);
        if (!chosen.id.isEmpty() && !away.contains(name)) {
            result.insert(name, chosen.id);
        }
    }
    return result;
}

QVariantMap NgPointer::missing() const
{
    QVariantMap result;
    for (const auto &[kind, name] : kinds()) {
        const Entry chosen = m_chosen.value(name);
        const auto entries = entriesOf(m_devices, kind);
        if (!chosen.id.isEmpty() && std::none_of(entries.cbegin(), entries.cend(), [&chosen](const Entry &entry) {
                return entry.id == chosen.id;
            })) {
            result.insert(name, chosen.name);
        }
    }
    return result;
}

bool NgPointer::mouseThere() const
{
    return hasMouse(m_devices, true);
}

bool NgPointer::stranded() const
{
    return m_stranded;
}

QVariantMap NgPointer::question() const
{
    return m_question;
}

QVariantMap NgPointer::trouble() const
{
    return m_trouble;
}

ComputerParts *NgPointer::parts() const
{
    return ComputerParts::self();
}

#include "moc_ngpointer.cpp"
#include "ngpointer.moc"
