/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "reloader.h"
#include "powersettings.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMetaType>
#include <QDBusReply>
#include <QDBusServiceWatcher>
#include <QEventLoop>
#include <QPointer>

#include <algorithm>
#include <chrono>
#include <cmath>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace
{
// (the arrows of the keyboard run through a list: PowerDevil is told once)
constexpr auto Pause = 250ms;
// a hold is let go before the mode has really changed: a moment later one reads the mode that stays
constexpr auto AfterHold = 2s;
constexpr auto Every = 150ms;
// UPower did not say whether the lid is closed
constexpr auto LidAgain = 5s;
// PowerDevil answers before the mode has changed, which takes from a tenth of a second to a few
constexpr auto Limit = 6s;

const QString NoAnswer = u"service"_s;

const QString KeyboardPath = PowerSettings::Path + u"/Actions/KeyboardBrightnessControl"_s;
const QString KeyboardInterface = PowerSettings::Service + u".Actions.KeyboardBrightnessControl"_s;
const QString ScreenService = u"org.kde.ScreenBrightness"_s;
const QString ScreenPath = u"/org/kde/ScreenBrightness"_s;

QDBusMessage call(const QString &method)
{
    return QDBusMessage::createMethodCall(PowerSettings::Service, PowerSettings::Path, PowerSettings::Service, method);
}

QDBusMessage modeCall(const QString &method, const QVariantList &arguments = {})
{
    QDBusMessage message = QDBusMessage::createMethodCall(PowerSettings::Service, PowerSettings::ModePath, PowerSettings::ModeInterface, method);
    message.setArguments(arguments);
    return message;
}

QDBusMessage keyboardCall(const QString &method, const QVariantList &arguments = {})
{
    QDBusMessage message = QDBusMessage::createMethodCall(PowerSettings::Service, KeyboardPath, KeyboardInterface, method);
    message.setArguments(arguments);
    return message;
}

bool answered(const QDBusMessage &reply)
{
    return reply.type() == QDBusMessage::ReplyMessage;
}

QString text(const QDBusMessage &reply)
{
    const QDBusReply<QString> value(reply);
    return value.isValid() ? value.value() : QString();
}

QString number(const QDBusMessage &reply)
{
    const QDBusReply<int> value(reply);
    return value.isValid() ? QString::number(value.value()) : QString();
}

bool held(const QDBusMessage &reply)
{
    const QDBusReply<QList<QVariantMap>> holds(reply);
    return holds.isValid() && !holds.value().isEmpty();
}
}

Reloader *Reloader::self()
{
    static QPointer<Reloader> one;
    if (!one) {
        one = new Reloader(qApp);
    }
    return one;
}

Reloader::Reloader(QObject *parent)
    : QObject(parent)
{
    qDBusRegisterMetaType<QList<QVariantMap>>();
    m_start.setSingleShot(true);
    m_start.setInterval(Pause);
    connect(&m_start, &QTimer::timeout, this, &Reloader::begin);
    m_watch.setSingleShot(true);
    m_watch.setInterval(Every);
    connect(&m_watch, &QTimer::timeout, this, &Reloader::watch);

    m_askAgain.setSingleShot(true);
    m_askAgain.setInterval(LidAgain);
    connect(&m_askAgain, &QTimer::timeout, this, [this] {
        if (m_running && !m_waiting.isEmpty()) {
            m_askAgain.start(); // (busy with the other profile)
        } else {
            look();
        }
    });

    auto session = QDBusConnection::sessionBus();
    session.connect(PowerSettings::Service, PowerSettings::ModePath, PowerSettings::ModeInterface, u"profileHoldsChanged"_s, this, SLOT(look()));
    session.connect(PowerSettings::Service, PowerSettings::Path, PowerSettings::Service, u"profileChanged"_s, this, SLOT(profileLoaded()));
    QDBusConnection::systemBus().connect(u"org.freedesktop.UPower"_s, u"/org/freedesktop/UPower"_s, u"org.freedesktop.DBus.Properties"_s, u"PropertiesChanged"_s, this, SLOT(look()));
    // (it reads its settings when it starts)
    connect(new QDBusServiceWatcher(PowerSettings::Service, session, QDBusServiceWatcher::WatchForOwnerChange, this), &QDBusServiceWatcher::serviceOwnerChanged, this, &Reloader::profileLoaded);

    // the program is closed a moment after a choice: this is finished first
    connect(qApp, &QCoreApplication::aboutToQuit, this, [this] {
        if (m_running || (m_start.isActive() && m_waiting.isEmpty())) {
            QEventLoop loop;
            connect(this, &Reloader::idle, &loop, &QEventLoop::quit);
            QTimer::singleShot(Limit + 2s, &loop, &QEventLoop::quit);
            loop.exec();
        }
    });
}

QString Reloader::waiting() const
{
    return m_waiting;
}

QString Reloader::modeToShow(const QString &read) const
{
    return m_running && m_mode && m_mode->pending() && read == m_mode->set ? m_mode->before : read;
}

void Reloader::written(const QString &profile)
{
    if (!m_written.contains(profile)) {
        m_written.append(profile);
    }
    m_start.start(Pause);
}

void Reloader::look()
{
    if (!m_waiting.isEmpty() && !m_running) {
        if (!m_written.contains(m_waitingProfile)) {
            m_written.append(m_waitingProfile);
        }
        m_start.start(m_waiting == "hold"_L1 ? AfterHold : Pause);
    }
}

void Reloader::profileLoaded()
{
    if (!m_waiting.isEmpty()) {
        m_waiting.clear();
        Q_EMIT told({});
    }
}

void Reloader::begin()
{
    if (m_running || m_written.isEmpty()) {
        return; // (end() starts again if there is more)
    }
    m_running = true;
    const QStringList written = std::exchange(m_written, {});
    m_mode.reset();
    m_lights.clear();
    PowerSettings::ask(this, call(u"currentProfile"_s), false, [this, written](const QDBusMessage &reply) {
        if (!answered(reply)) {
            const QString error = reply.errorName();
            m_waiting.clear();
            end(error.endsWith(".ServiceUnknown"_L1) || error.endsWith(".NameHasNoOwner"_L1) ? QString() : NoAnswer);
            return;
        }
        const QString profile = text(reply);
        if (!written.contains(profile)) {
            // (not in use: it is read when the plug is moved, and nothing else happens. It asks for no more than that)
            PowerSettings::ask(this, call(u"reparseConfiguration"_s), false, [this](const QDBusMessage &reply) {
                end(answered(reply) ? QString() : NoAnswer);
            });
            return;
        }
        PowerSettings::ask(this, modeCall(u"profileHolds"_s), false, [this, profile](const QDBusMessage &reply) {
            const auto config = PowerSettings::config();
            if (held(reply) && !PowerSettings::group(config, profile, u"Performance"_s).readEntry("PowerProfile", QString()).isEmpty()) {
                waitFor(u"hold"_s, profile);
                return;
            }
            const QVariantMap values = PowerSettings::values(config, profile, {.canSuspend = true});
            if (!values.value(u"lidAlways"_s).toBool() || values.value(u"lid"_s).toInt() == PowerSettings::Nothing) {
                remember(profile);
                return;
            }
            PowerSettings::ask(this, PowerSettings::getAll(u"org.freedesktop.UPower"_s, u"/org/freedesktop/UPower"_s, u"org.freedesktop.UPower"_s), true, [this, profile](const QDBusMessage &reply) {
                if (!answered(reply)) {
                    waitFor(u"unread"_s, profile);
                } else if (PowerSettings::mapOf(reply).value(u"LidIsClosed"_s).toBool()) {
                    waitFor(u"lid"_s, profile);
                } else {
                    remember(profile);
                }
            });
        });
    });
}

void Reloader::waitFor(const QString &why, const QString &profile)
{
    PowerSettings::ask(this, call(u"reparseConfiguration"_s), false, [this, why, profile](const QDBusMessage &reply) {
        m_waiting = why;
        m_waitingProfile = profile;
        if (why == "unread"_L1) {
            m_askAgain.start();
        }
        end(answered(reply) ? QString() : NoAnswer);
    });
}

void Reloader::part(const QDBusMessage &message, const std::function<void(const QDBusMessage &)> &then)
{
    ++m_parts;
    PowerSettings::ask(this, message, false, [this, then](const QDBusMessage &reply) {
        then(reply);
        if (--m_parts == 0) {
            std::exchange(m_whole, {})();
        }
    });
}

void Reloader::remember(const QString &profile)
{
    m_waiting.clear();
    const auto config = PowerSettings::config();
    const KConfigGroup screen = PowerSettings::group(config, profile, u"Display"_s);
    const KConfigGroup keyboard = PowerSettings::group(config, profile, u"Keyboard"_s);
    const QString mode = PowerSettings::group(config, profile, u"Performance"_s).readEntry("PowerProfile", QString());

    m_whole = [this] {
        reload();
    };
    // (always asked: with nothing to remember it goes on all the same)
    part(modeCall(u"currentProfile"_s), [this, mode](const QDBusMessage &reply) {
        if (!mode.isEmpty()) {
            m_mode = Kept{.before = text(reply), .set = mode, .read = modeCall(u"currentProfile"_s), .value = text, .put = [](const QString &mode) {
                              return modeCall(u"setProfile"_s, {mode});
                          }};
        }
    });
    if (screen.readEntry("UseProfileSpecificDisplayBrightness", false)) {
        rememberScreen(std::clamp(screen.readEntry("DisplayBrightness", 70), 0, 100));
    }
    if (keyboard.readEntry("UseProfileSpecificKeyboardBrightness", false)) {
        rememberKeyboard(keyboard.readEntry("KeyboardBrightness", 0));
    }
}

void Reloader::rememberScreen(int percent)
{
    part(PowerSettings::getAll(ScreenService, ScreenPath, ScreenService), [this, percent](const QDBusMessage &reply) {
        const QStringList screens = PowerSettings::mapOf(reply).value(u"DisplaysDBusNames"_s).toStringList();
        for (const QString &name : screens) {
            const QString path = ScreenPath + u'/' + name;
            const QDBusMessage read = PowerSettings::getAll(ScreenService, path, ScreenService + u".Display"_s);
            part(read, [this, percent, path, read](const QDBusMessage &reply) {
                const QVariantMap display = PowerSettings::mapOf(reply);
                const auto value = [](const QDBusMessage &reply) {
                    const QVariant now = PowerSettings::mapOf(reply).value(u"Brightness"_s);
                    return now.isValid() ? QString::number(now.toInt()) : QString();
                };
                // (PowerDevil sets that of the computer's own screens only)
                if (display.value(u"IsInternal"_s).toBool()) {
                    m_lights.append({.before = value(reply),
                                     .set = QString::number(int(std::round(percent / 100.0 * display.value(u"MaxBrightness"_s).toInt()))),
                                     .read = read,
                                     .value = value,
                                     .put = [path](const QString &brightness) {
                                         auto message = QDBusMessage::createMethodCall(ScreenService, path, ScreenService + u".Display"_s, u"SetBrightness"_s);
                                         message.setArguments({brightness.toInt(), 1u}); // (without the notice on the screen)
                                         return message;
                                     }});
                }
            });
        }
    });
}

void Reloader::rememberKeyboard(int percent)
{
    part(keyboardCall(u"keyboardBrightnessMax"_s), [this, percent](const QDBusMessage &reply) {
        const int most = number(reply).toInt();
        if (most <= 0) {
            return;
        }
        part(keyboardCall(u"keyboardBrightness"_s), [this, percent, most](const QDBusMessage &reply) {
            m_lights.append({.before = number(reply), .set = QString::number(qRound(percent / 100.0 * most)), .read = keyboardCall(u"keyboardBrightness"_s), .value = number, .put = [](const QString &light) {
                                 return keyboardCall(u"setKeyboardBrightnessSilent"_s, {light.toInt()});
                             }});
        });
    });
}

void Reloader::reload()
{
    PowerSettings::ask(this, call(u"refreshStatus"_s), false, [this](const QDBusMessage &reply) {
        if (!answered(reply)) {
            end(NoAnswer);
            return;
        }
        m_limit.setRemainingTime(Limit);
        watch();
    });
}

void Reloader::watch()
{
    const bool mode = m_mode && m_mode->pending();
    const bool light = std::any_of(m_lights.cbegin(), m_lights.cend(), std::mem_fn(&Kept::pending));
    if ((m_limit.hasExpired() && m_choosing == 0) || (!mode && !light)) {
        // (one that is still as PowerDevil set it, since nobody let it be put back; or it cannot be told how it is)
        const auto left = [](const Kept &kept) {
            return kept.pending() && (kept.refused || kept.unread);
        };
        const bool failed = (m_mode && left(*m_mode)) || std::any_of(m_lights.cbegin(), m_lights.cend(), left);
        end(failed ? u"back"_s : QString());
        return;
    }
    m_whole = [this] {
        m_watch.start();
    };
    if (mode && m_choosing == 0) {
        part(m_mode->read, [this](const QDBusMessage &reply) {
            const auto changed = [this](const QDBusMessage &reply) {
                m_mode->unread = !answered(reply);
                if (answered(reply) && m_mode->value(reply) != m_mode->set) {
                    m_mode->refused = false; // (changed since)
                }
            };
            changed(reply);
            // (not over a mode that is being asked for, nor over a program that has just asked for one)
            if (m_choosing == 0 && m_mode->pending() && m_mode->value(reply) == m_mode->set) {
                part(modeCall(u"profileHolds"_s), [this, changed](const QDBusMessage &reply) {
                    if (m_choosing > 0 || !m_mode->pending()) {
                        return;
                    }
                    if (held(reply)) {
                        m_mode->done = true;
                        return;
                    }
                    // (read once more: somebody else may have chosen another while the holds were asked for)
                    part(m_mode->read, [this, changed](const QDBusMessage &reply) {
                        changed(reply);
                        if (m_choosing > 0 || !m_mode->pending() || m_mode->value(reply) != m_mode->set) {
                            return;
                        }
                        // (refused: it is tried again, as long as there is time)
                        part(m_mode->put(m_mode->before), [this](const QDBusMessage &reply) {
                            m_mode->done = answered(reply);
                            m_mode->refused = !m_mode->done;
                        });
                    });
                });
            }
        });
    }
    for (qsizetype i = 0; i < m_lights.size(); ++i) {
        if (m_lights[i].pending()) {
            part(m_lights[i].read, [this, i](const QDBusMessage &reply) {
                Kept &light = m_lights[i];
                light.unread = !answered(reply);
                if (light.value(reply) == light.set) {
                    part(light.put(light.before), [this, i](const QDBusMessage &reply) {
                        m_lights[i].done = answered(reply);
                        m_lights[i].refused = !m_lights[i].done;
                    });
                } else if (answered(reply)) {
                    light.refused = false; // (changed since)
                }
            });
        }
    }
    if (m_parts == 0) {
        m_whole = {};
        m_watch.start();
    }
}

void Reloader::end(const QString &error)
{
    m_running = false;
    Q_EMIT told(error);
    if (!m_written.isEmpty()) {
        m_start.start(Pause);
    } else {
        Q_EMIT idle();
    }
}

void Reloader::chooseMode(const QString &mode, QObject *context, const std::function<void(bool)> &then)
{
    ++m_choosing;
    // (the system may ask for a password)
    PowerSettings::ask(this, modeCall(u"setProfile"_s, {mode}), false, [this, mode, context = QPointer(context), then](const QDBusMessage &reply) {
        --m_choosing;
        if (m_mode && answered(reply)) {
            // chosen while PowerDevil reloads: this is the one to keep
            m_mode->before = mode;
        }
        if (m_running && m_limit.remainingTime() >= 0) {
            m_limit.setRemainingTime(Limit);
        }
        if (context) {
            then(answered(reply));
        }
    }, 60000);
}

#include "moc_reloader.cpp"
