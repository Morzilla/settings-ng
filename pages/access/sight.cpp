/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "sight.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusError>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusServiceWatcher>

#include <cmath>

using namespace Qt::StringLiterals;

namespace NgAccess
{
namespace
{
const QString Service = u"org.kde.KWin"_s;
const QString Path = u"/Effects"_s;
const QString Interface = u"org.kde.kwin.Effects"_s;

const QString Zoom = u"zoom"_s;
const QString Lens = u"magnifier"_s;
const QString Invert = u"invert"_s;
const QString Colours = u"colorblindnesscorrection"_s;
const QString Shake = u"shakecursor"_s;
const QString Bell = u"systembell"_s;
// (off before on: the zoom and the lens take the same keys, and must never both be there)
const QStringList All{Zoom, Lens, Invert, Colours, Shake, Bell};

const QString ActualSize = u"view_actual_size"_s;

bool nobody(const QDBusError &error)
{
    // (the second is what the bus says when it is not to start the service; the third, that the bus itself is gone)
    return error.type() == QDBusError::ServiceUnknown || error.type() == QDBusError::Disconnected || error.name() == "org.freedesktop.DBus.Error.NameHasNoOwner"_L1;
}
}

QString effectOf(const QString &what)
{
    static const QHash<QString, QString> names{{u"zoom"_s, Zoom}, {u"lens"_s, Lens}, {u"invert"_s, Invert}, {u"colours"_s, Colours}, {u"shake"_s, Shake}, {u"flash"_s, Bell}};
    return names.value(what);
}

Want wantFor(const QString &what, bool on)
{
    if (what == "zoom"_L1) {
        return on ? Want{{{Zoom, true}, {Lens, false}}, {{Zoom, true}}} : Want{{}, {{Zoom, false}}};
    }
    if (what == "lens"_L1) {
        return on ? Want{{{Lens, true}, {Zoom, false}}, {{Lens, true}}} : Want{{{Lens, false}, {Zoom, true}}, {{Zoom, false}}};
    }
    if (what == "invert"_L1) {
        return on ? Want{{{Invert, true}}, {{Invert, true}}} : Want{{{Invert, false}}, {}};
    }
    if (what == "flash"_L1) {
        // (it is also what makes the sound: never taken away)
        return on ? Want{{{Bell, true}}, {}} : Want{};
    }
    const QString effect = effectOf(what);
    return effect.isEmpty() ? Want{} : Want{{{effect, on}}, {}};
}

Want asNow(const QString &what, const View &view)
{
    Want now;
    const QStringList its = what == "zoom"_L1 || what == "lens"_L1 ? QStringList{Zoom, Lens} : QStringList{effectOf(what)};
    for (const QString &effect : its) {
        now.loaded.insert(effect, view.loaded.contains(effect));
        // (the others are at work as long as they are there)
        if (effect == Zoom || effect == Lens || effect == Invert) {
            now.active.insert(effect, view.active.contains(effect));
        }
    }
    return now;
}

double sizeIn(const QString &information)
{
    const QString name = u"targetZoom: "_s;
    const QStringList lines = information.split(u'\n');
    for (const QString &line : lines) {
        if (line.startsWith(name)) {
            return QStringView(line).mid(name.size()).toDouble();
        }
    }
    return 0;
}

int pressesFor(double from, double to, double zoomStep)
{
    return from >= 1 && to >= 1 && zoomStep > 1.01 ? qBound(-60, qRound(std::log(to / from) / std::log(zoomStep)), 60) : 0;
}

Step nextStep(const Want &want, const View &view, double zoomStep, bool deaf)
{
    const auto loaded = [&](const QString &effect) {
        return view.loaded.contains(effect);
    };
    const auto active = [&](const QString &effect) {
        return loaded(effect) && view.active.contains(effect);
    };
    const auto toLoad = [&](const QString &effect) {
        return want.loaded.value(effect, loaded(effect));
    };
    for (const QString &effect : All) {
        if (active(effect) && !(want.active.value(effect, true) && toLoad(effect))) {
            // (KWin keeps how large they were for the next time: they go back to normal first. The inverted colours are
            // turned over by their key, and may be of some windows only: without the effect none is)
            if (effect == Invert) {
                return {Step::Unload, effect};
            }
            if ((effect == Zoom || effect == Lens) && (toLoad(effect) || !deaf)) {
                return {Step::Press, ActualSize};
            }
        }
        if (loaded(effect) && !toLoad(effect)) {
            return {Step::Unload, effect};
        }
    }
    for (const QString &effect : All) {
        if (!loaded(effect) && toLoad(effect)) {
            return {Step::Load, effect};
        }
    }
    for (const QString &effect : All) {
        if (want.active.value(effect, false) && !active(effect)) {
            if (const double size = want.sizes.value(effect); size > 1) {
                return {Step::Press, u"view_zoom_in"_s, qMax(1, pressesFor(1, size, zoomStep))};
            }
            if (effect == Zoom) {
                // (enough to see it: about once and a half)
                const int times = zoomStep > 1.01 ? qBound(1, int(std::ceil(std::log(1.5) / std::log(zoomStep))), 12) : 1;
                return {Step::Press, u"view_zoom_in"_s, times};
            }
            // (for the lens the key of the normal size is the one that takes it out, at twice the size)
            return {Step::Press, effect == Lens ? ActualSize : u"Invert"_s};
        }
    }
    return {};
}

Sight::Sight(QObject *parent)
    : QObject(parent)
    , m_state(u"asking"_s)
{
    m_again.setSingleShot(true);
    m_again.setInterval(1500);
    connect(&m_again, &QTimer::timeout, this, &Sight::refresh);
    m_patience.setSingleShot(true);
    m_patience.setInterval(12000);
    connect(&m_patience, &QTimer::timeout, this, [this] {
        m_state = u"none"_s;
        Q_EMIT changed();
    });
    m_next.setSingleShot(true);
    connect(&m_next, &QTimer::timeout, this, &Sight::refresh);
    m_deadline.setSingleShot(true);
    connect(&m_deadline, &QTimer::timeout, this, [this] {
        finish(false);
    });

    auto *watcher = new QDBusServiceWatcher(Service, QDBusConnection::sessionBus(), QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(watcher, &QDBusServiceWatcher::serviceOwnerChanged, this, [this](const QString &, const QString &, const QString &owner) {
        ++m_asking;
        m_unsupported.clear();
        if (owner.isEmpty()) {
            m_view = {};
            if (m_state != "none"_L1) {
                m_state = u"away"_s;
                m_patience.start();
            }
            Q_EMIT changed();
        } else {
            askSupport();
            refresh();
        }
    });
    askSupport();
}

QString Sight::state() const
{
    return m_state;
}

const View &Sight::view() const
{
    return m_view;
}

bool Sight::supports(const QString &effect) const
{
    return m_state != "here"_L1 || (m_view.known.contains(effect) && !m_unsupported.contains(effect));
}

void Sight::ask(const QString &path, const QString &interface, const QString &method, const QVariantList &arguments, const std::function<void(const QDBusMessage &)> &then)
{
    QDBusMessage message = QDBusMessage::createMethodCall(path.startsWith("/component"_L1) ? u"org.kde.kglobalaccel"_s : Service, path, interface, method);
    message.setArguments(arguments);
    message.setAutoStartService(false);
    if (!then) {
        QDBusConnection::sessionBus().send(message);
        return;
    }
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message, 4000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [watcher, then] {
        watcher->deleteLater();
        then(watcher->reply());
    });
}

void Sight::askSupport()
{
    ask(Path, Interface, u"areEffectsSupported"_s, {All}, [this](const QDBusMessage &reply) {
        const auto each = reply.type() == QDBusMessage::ReplyMessage ? qdbus_cast<QList<bool>>(reply.arguments().value(0)) : QList<bool>();
        if (each.size() == All.size()) {
            m_unsupported.clear();
            for (int i = 0; i < All.size(); ++i) {
                if (!each[i]) {
                    m_unsupported.append(All[i]);
                }
            }
            Q_EMIT changed();
        }
    });
}

void Sight::refresh()
{
    const int mine = ++m_asking;
    ask(Path, u"org.freedesktop.DBus.Properties"_s, u"GetAll"_s, {Interface}, [this, mine](const QDBusMessage &reply) {
        if (mine != m_asking) {
            return;
        }
        if (reply.type() == QDBusMessage::ReplyMessage) {
            const auto values = qdbus_cast<QVariantMap>(reply.arguments().value(0));
            m_view = {values.value(u"listOfEffects"_s).toStringList(), values.value(u"loadedEffects"_s).toStringList(), values.value(u"activeEffects"_s).toStringList()};
            m_state = u"here"_s;
            m_patience.stop();
        } else if (const QDBusError error(reply); nobody(error) || error.type() == QDBusError::UnknownObject || error.type() == QDBusError::UnknownInterface) {
            // (KWin takes its name before its effects are there)
            if (m_state == "asking"_L1 && nobody(error)) {
                m_state = u"none"_s;
            } else if (m_state != "none"_L1) {
                m_state = u"away"_s;
                m_view = {};
                if (!m_patience.isActive()) {
                    m_patience.start();
                }
            }
            if (!nobody(error)) {
                m_again.start();
            }
        } else {
            m_again.start(); // (only slow: what was known stays)
        }
        Q_EMIT changed();
        if (m_reaching) {
            go();
        }
    });
}

Want Sight::now(const QString &what) const
{
    Want now = asNow(what, m_view);
    for (const QString &effect : {Zoom, Lens}) {
        if (now.active.value(effect)) {
            QDBusMessage message = QDBusMessage::createMethodCall(Service, Path, Interface, u"supportInformation"_s);
            message.setArguments({effect});
            message.setAutoStartService(false);
            const QDBusMessage reply = QDBusConnection::sessionBus().call(message, QDBus::Block, 1000);
            if (const double size = sizeIn(reply.arguments().value(0).toString()); reply.type() == QDBusMessage::ReplyMessage && size > 1) {
                now.sizes.insert(effect, size);
            }
        }
    }
    return now;
}

void Sight::reach(const Want &want, double zoomStep, int patience)
{
    m_want.loaded.insert(want.loaded);
    m_want.active.insert(want.active);
    m_want.sizes.insert(want.sizes);
    m_zoomStep = zoomStep;
    m_until.setRemainingTime(patience);
    m_deadline.start(patience);
    m_last = {};
    m_resets = 0;
    m_measures = 0;
    m_reaching = true;
    refresh();
}

void Sight::stop()
{
    m_reaching = false;
    m_want = {};
    m_next.stop();
    m_deadline.stop();
}

bool Sight::reaching() const
{
    return m_reaching;
}

void Sight::settle()
{
    // (it takes what it is sent in turn: once this is answered, it has heard of the files too)
    QDBusMessage message = QDBusMessage::createMethodCall(Service, Path, u"org.freedesktop.DBus.Properties"_s, u"GetAll"_s);
    message.setArguments({Interface});
    message.setAutoStartService(false);
    QDBusConnection::sessionBus().call(message, QDBus::Block, 1000);
}

void Sight::finish(bool done)
{
    stop();
    Q_EMIT reached(done);
}

void Sight::go()
{
    if (m_state != "here"_L1) {
        // (one that starts again may take its time)
        m_until.hasExpired() ? finish(false) : m_next.start(400);
        return;
    }
    const Step step = nextStep(m_want, m_view, m_zoomStep, m_resets >= 2);
    if (step.kind == Step::None) {
        m_want.sizes.isEmpty() ? finish(true) : measure();
        return;
    }
    if (m_until.hasExpired()) {
        finish(false);
        return;
    }
    if (step == m_last && !m_lastUntil.hasExpired()) {
        m_next.start(80); // (it takes a moment: the zoom goes little by little)
        return;
    }
    m_last = step;
    m_lastUntil.setRemainingTime(1200);
    if (step.kind == Step::Press) {
        if (step.name == ActualSize) {
            ++m_resets;
        }
        press(step.name, step.times);
        m_next.start(80);
        return;
    }
    ask(Path, Interface, step.kind == Step::Load ? u"loadEffect"_s : u"unloadEffect"_s, {step.name}, [this, step](const QDBusMessage &reply) {
        if (!m_reaching) {
            return;
        }
        if (step.kind == Step::Load) {
            if (reply.type() == QDBusMessage::ReplyMessage && !reply.arguments().value(0).toBool()) {
                // (KWin will not: no use in asking again)
                m_until.setRemainingTime(0);
            } else if (step.name == Colours) {
                // (it starts with what KWin had read before)
                reconfigure(Colours);
            }
        }
        refresh();
    });
}

// (KWin has one size for the zoom and the lens: it gives to one that of the other, even if changed meanwhile)
void Sight::measure()
{
    const QString effect = m_want.sizes.firstKey();
    ask(Path, Interface, u"supportInformation"_s, {effect}, [this, effect](const QDBusMessage &reply) {
        if (!m_reaching) {
            return;
        }
        const double size = reply.type() == QDBusMessage::ReplyMessage ? sizeIn(reply.arguments().value(0).toString()) : 0;
        const int presses = pressesFor(size, m_want.sizes.value(effect), m_zoomStep);
        if (presses == 0 || ++m_measures > 3) {
            finish(presses == 0);
            return;
        }
        press(presses > 0 ? u"view_zoom_in"_s : u"view_zoom_out"_s, qAbs(presses));
        m_next.start(80);
    });
}

void Sight::press(const QString &shortcut, int times)
{
    for (int i = 0; i < times; ++i) {
        ask(u"/component/kwin"_s, u"org.kde.kglobalaccel.Component"_s, u"invokeShortcut"_s, {shortcut});
    }
}

void Sight::reconfigure(const QString &effect)
{
    ask(Path, Interface, u"reconfigureEffect"_s, {effect});
}

void Sight::ring()
{
    ask(u"/org/kde/KWin/Effect/SystemBell1"_s, u"org.kde.KWin.Effect.SystemBell1"_s, u"triggerWindow"_s, {});
}
}

#include "moc_sight.cpp"
