/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "brightness.h"
#include "powersettings.h"

#include <QDBusConnection>
#include <QDBusReply>
#include <QDBusServiceWatcher>

using namespace Qt::StringLiterals;

namespace
{
const QString Service = u"org.kde.ScreenBrightness"_s;
const QString Path = u"/org/kde/ScreenBrightness"_s;
const QString Display = u"org.kde.ScreenBrightness.Display"_s;
constexpr uint Silent = 1; // (SuppressIndicator)

Brightness::Screen screenOf(const QString &id, const QVariantMap &properties)
{
    return {.id = id,
            .label = properties.value(u"Label"_s).toString().simplified(),
            .internal = properties.value(u"IsInternal"_s).toBool(),
            .now = properties.value(u"Brightness"_s, -1).toInt(),
            .most = properties.value(u"MaxBrightness"_s).toInt()};
}
}

int Brightness::Screen::percent() const
{
    const int value = wanted >= 0 ? wanted : now;
    return isUsable() ? std::clamp(qRound(100.0 * value / most), 0, 100) : 0;
}

int Brightness::Screen::valueOf(int percent) const
{
    return qRound(std::clamp(percent, 0, 100) / 100.0 * most);
}

bool Brightness::Screen::isUsable() const
{
    return most > 0 && now >= 0;
}

qsizetype Brightness::choose(const QList<Screen> &screens, const QString &wanted)
{
    qsizetype found = -1;
    for (qsizetype i = 0; i < screens.size(); ++i) {
        if (!screens[i].isUsable()) {
            continue;
        }
        if (screens[i].id == wanted) {
            return i;
        }
        if (found < 0 || (screens[i].internal && !screens[found].internal)) {
            found = i;
        }
    }
    return found;
}

Brightness::Brightness(QObject *parent)
    : QObject(parent)
{
    auto bus = QDBusConnection::sessionBus();
    // (the two after the value say who changed it: whoever it was, it is so)
    bus.connect(Service, Path, Service, u"BrightnessChanged"_s, this, SLOT(brightnessChanged(QString, int)));
    bus.connect(Service, Path, Service, u"BrightnessRangeChanged"_s, this, SLOT(rangeChanged(QString, int, int)));
    bus.connect(Service, Path, Service, u"DisplayAdded"_s, this, SLOT(refresh()));
    bus.connect(Service, Path, Service, u"DisplayRemoved"_s, this, SLOT(refresh()));
    connect(new QDBusServiceWatcher(Service, bus, QDBusServiceWatcher::WatchForOwnerChange, this), &QDBusServiceWatcher::serviceOwnerChanged, this, &Brightness::refresh);
    refresh();
}

void Brightness::refresh()
{
    const int mine = ++m_turn;
    PowerSettings::ask(this, PowerSettings::getAll(Service, Path, Service), false, [this, mine](const QDBusMessage &reply) {
        if (mine != m_turn) {
            return;
        }
        const QStringList ids = PowerSettings::mapOf(reply).value(u"DisplaysDBusNames"_s).toStringList();
        if (ids.isEmpty()) {
            put({});
            return;
        }
        const auto found = std::make_shared<QList<Screen>>(ids.size());
        m_coming = found;
        const auto waiting = std::make_shared<qsizetype>(ids.size());
        for (qsizetype i = 0; i < ids.size(); ++i) {
            PowerSettings::ask(this, PowerSettings::getAll(Service, Path + u'/' + ids[i], Display), false, [this, mine, found, waiting, i, id = ids[i]](const QDBusMessage &reply) {
                (*found)[i] = screenOf(id, PowerSettings::mapOf(reply));
                if (--*waiting == 0 && mine == m_turn) {
                    m_coming.reset();
                    put(*found);
                }
            });
        }
    });
}

void Brightness::put(QList<Screen> screens)
{
    for (Screen &screen : screens) {
        if (const Screen *before = find(screen.id)) {
            screen.wanted = before->wanted;
            screen.sending = before->sending;
        }
    }
    if (screens != m_screens) {
        const QString before = current();
        m_screens = screens;
        if (current() != before) {
            m_failed = false; // (it was about another one)
        }
        Q_EMIT changed();
    }
}

Brightness::Screen *Brightness::find(QList<Screen> &screens, const QString &id)
{
    const auto found = std::find_if(screens.begin(), screens.end(), [&id](const Screen &screen) {
        return screen.id == id;
    });
    return found == screens.end() ? nullptr : &*found;
}

Brightness::Screen *Brightness::find(const QString &id)
{
    return find(m_screens, id);
}

void Brightness::take(const QString &id, int now, int most)
{
    // (while the others are still being asked, what this one had answered is old)
    for (Screen *screen : {find(id), m_coming ? find(*m_coming, id) : nullptr}) {
        if (screen) {
            screen->now = now;
            screen->most = most < 0 ? screen->most : most;
        }
    }
}

void Brightness::brightnessChanged(const QString &id, int value)
{
    const Screen *screen = find(id);
    const bool news = screen && screen->now != value;
    take(id, value);
    if (news) {
        // (changed elsewhere after a refusal: that is over)
        if (id == current()) {
            m_failed = false;
        }
        Q_EMIT changed();
    }
}

void Brightness::rangeChanged(const QString &id, int most, int value)
{
    take(id, value, most);
    if (find(id)) {
        Q_EMIT changed();
    }
}

void Brightness::set(int percent)
{
    const qsizetype at = choose(m_screens, m_current);
    if (at < 0) {
        return;
    }
    Screen &screen = m_screens[at];
    if (screen.wanted < 0 && percent == screen.percent()) {
        return; // (the slider only repeats what it was told)
    }
    screen.wanted = screen.valueOf(percent);
    m_failed = false;
    if (!screen.sending) {
        send(screen.id);
    }
    Q_EMIT changed();
}

void Brightness::send(const QString &id)
{
    Screen *screen = find(id);
    if (screen->wanted < 0) { // (gone and back while the answer was coming: nobody has asked anything of it)
        screen->sending = false;
        return;
    }
    screen->sending = true;
    const int value = screen->wanted;
    QDBusMessage message = QDBusMessage::createMethodCall(Service, Path + u'/' + id, Display, u"SetBrightness"_s);
    message.setArguments({value, Silent});
    PowerSettings::ask(this, message, false, [this, id, value](const QDBusMessage &reply) {
        Screen *screen = find(id);
        if (!screen) {
            return; // (unplugged meanwhile)
        }
        if (screen->wanted != value) {
            send(id); // (moved again meanwhile: whatever came of this one)
        } else if (reply.type() != QDBusMessage::ReplyMessage) {
            screen->sending = false;
            screen->wanted = -1;
            m_failed = true;
            Q_EMIT changed();
            refresh();
        } else {
            readBack(id, value);
        }
    });
}

void Brightness::readBack(const QString &id, int asked)
{
    PowerSettings::ask(this, PowerSettings::getAll(Service, Path + u'/' + id, Display), false, [this, id, asked](const QDBusMessage &reply) {
        Screen *screen = find(id);
        if (!screen) {
            return;
        }
        if (screen->wanted != asked) {
            send(id); // (moved again meanwhile)
            return;
        }
        const Screen read = screenOf(id, PowerSettings::mapOf(reply));
        screen->sending = false;
        if (read.isUsable()) {
            take(id, read.now, read.most);
        }
        // (some panels have fewer steps than what one can ask for)
        if (std::abs(screen->now - asked) * 10 > screen->most) {
            m_failed = true;
        }
        screen->wanted = -1;
        Q_EMIT changed();
    });
}

bool Brightness::available() const
{
    return choose(m_screens, m_current) >= 0;
}

int Brightness::percent() const
{
    const qsizetype at = choose(m_screens, m_current);
    return at < 0 ? 0 : m_screens[at].percent();
}

QString Brightness::label() const
{
    const qsizetype at = choose(m_screens, m_current);
    return at < 0 ? QString() : m_screens[at].label;
}

bool Brightness::internal() const
{
    const qsizetype at = choose(m_screens, m_current);
    return at >= 0 && m_screens[at].internal;
}

QVariantList Brightness::screens() const
{
    QVariantList list;
    for (const Screen &screen : m_screens) {
        if (screen.isUsable()) {
            list.append(QVariantMap{{u"id"_s, screen.id}, {u"label"_s, screen.label}, {u"internal"_s, screen.internal}, {u"percent"_s, screen.percent()}});
        }
    }
    return list;
}

QString Brightness::current() const
{
    const qsizetype at = choose(m_screens, m_current);
    return at < 0 ? QString() : m_screens[at].id;
}

void Brightness::setCurrent(const QString &id)
{
    if (id != current()) {
        m_current = id;
        m_failed = false;
        Q_EMIT changed();
    }
}

bool Brightness::failed() const
{
    return m_failed;
}

void Brightness::dismiss()
{
    if (m_failed) {
        m_failed = false;
        Q_EMIT changed();
    }
}

#include "moc_brightness.cpp"
