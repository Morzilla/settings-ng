/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "brightness.h"
#include "powersettings.h"

#include <KScreen/ConfigMonitor>
#include <KScreen/GetConfigOperation>
#include <KScreen/Output>

#include <QDBusConnection>
#include <QDBusReply>
#include <QDBusServiceWatcher>
#include <QGuiApplication>
#include <QLocale>
#include <QScreen>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace
{
const QString Service = u"org.kde.ScreenBrightness"_s;
const QString Path = u"/org/kde/ScreenBrightness"_s;
const QString DisplayInterface = u"org.kde.ScreenBrightness.Display"_s;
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
    // (the names are taken from them)
    connect(qGuiApp, &QGuiApplication::screenAdded, this, &Brightness::readPlugged);
    connect(qGuiApp, &QGuiApplication::screenRemoved, this, &Brightness::readPlugged);
    connect(KScreen::ConfigMonitor::instance(), &KScreen::ConfigMonitor::configurationChanged, this, &Brightness::changed);
    readPlugged();
    refresh();
}

Brightness::~Brightness()
{
    if (m_config) {
        KScreen::ConfigMonitor::instance()->removeConfig(m_config);
    }
}

// Also those that are off, which the program itself does not see: two of the same are told apart as on the page "Screens"
void Brightness::readPlugged()
{
    auto *operation = new KScreen::GetConfigOperation(KScreen::GetConfigOperation::NoEDID);
    connect(operation, &KScreen::GetConfigOperation::finished, this, [this](KScreen::ConfigOperation *done) {
        const auto config = done->hasError() ? KScreen::ConfigPtr() : qobject_cast<KScreen::GetConfigOperation *>(done)->config();
        if (m_config) {
            KScreen::ConfigMonitor::instance()->removeConfig(m_config);
        }
        m_config = config;
        if (config) {
            KScreen::ConfigMonitor::instance()->addConfig(config);
        }
        Q_EMIT changed();
    });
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
            PowerSettings::ask(this, PowerSettings::getAll(Service, Path + u'/' + ids[i], DisplayInterface), false, [this, mine, found, waiting, i, id = ids[i]](const QDBusMessage &reply) {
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
            screen.failed = before->failed;
        }
    }
    if (screens != m_screens) {
        const QStringList before = ids();
        m_screens = screens;
        tell(before);
    }
}

void Brightness::tell(const QStringList &before)
{
    if (ids() != before) {
        Q_EMIT idsChanged();
    }
    Q_EMIT changed();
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
    Screen *screen = find(id);
    const bool news = screen && screen->now != value;
    const QStringList before = ids();
    take(id, value);
    if (news) {
        // (changed elsewhere after a refusal: that is over)
        screen->failed = false;
        tell(before);
    }
}

void Brightness::rangeChanged(const QString &id, int most, int value)
{
    const QStringList before = ids();
    take(id, value, most);
    if (find(id)) {
        tell(before);
    }
}

void Brightness::set(int percent)
{
    setOf(current(), percent);
}

void Brightness::setOf(const QString &id, int percent)
{
    Screen *found = find(id);
    if (!found || !found->isUsable()) {
        return;
    }
    Screen &screen = *found;
    if (screen.wanted < 0 && percent == screen.percent()) {
        return; // (the slider only repeats what it was told)
    }
    screen.wanted = screen.valueOf(percent);
    screen.failed = false;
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
    QDBusMessage message = QDBusMessage::createMethodCall(Service, Path + u'/' + id, DisplayInterface, u"SetBrightness"_s);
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
            screen->failed = true;
            Q_EMIT changed();
            refresh();
        } else {
            readBack(id, value);
        }
    });
}

void Brightness::readBack(const QString &id, int asked)
{
    PowerSettings::ask(this, PowerSettings::getAll(Service, Path + u'/' + id, DisplayInterface), false, [this, id, asked](const QDBusMessage &reply) {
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
        const QStringList before = ids();
        if (read.isUsable()) {
            take(id, read.now, read.most);
        }
        // (some panels have fewer steps than what one can ask for)
        if (std::abs(screen->now - asked) * 10 > screen->most) {
            screen->failed = true;
        }
        screen->wanted = -1;
        tell(before);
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

QStringList Brightness::namesOf(const QList<Screen> &screens, const QList<NgScreenNames::Screen> &seen, bool italian)
{
    // (all that are seen, also one whose brightness cannot be set: two of the same are told apart here as on the page "Screens")
    QList<NgScreenNames::Screen> all = seen;
    for (NgScreenNames::Screen &one : all) {
        one.internal = one.internal || one.plug.startsWith("eDP"_L1) || one.plug.startsWith("LVDS"_L1) || one.plug.startsWith("DSI"_L1);
    }
    QList<qsizetype> places;
    for (const Screen &screen : screens) {
        qsizetype at = NgScreenNames::labelled(screen.label, seen);
        if (at < 0 || places.contains(at)) {
            // (not found: the label has the maker in front at least)
            at = all.size();
            all.append({.plug = {}, .vendor = screen.label, .model = {}, .millimetres = {}});
        }
        all[at].internal = screen.internal;
        places.append(at);
    }
    const QStringList names = NgScreenNames::namesOf(all, italian);
    QStringList found;
    for (const qsizetype at : std::as_const(places)) {
        found.append(names[at]);
    }
    return found;
}

QVariantList Brightness::screens() const
{
    QList<NgScreenNames::Screen> seen;
    const auto plugged = m_config ? m_config->connectedOutputs() : KScreen::OutputList();
    for (const auto &output : plugged) {
        seen.append({.plug = output->name(), .vendor = output->vendor(), .model = output->model(), .millimetres = output->sizeMm(), .internal = output->type() == KScreen::Output::Panel});
    }
    if (seen.isEmpty()) {
        // (not known yet, or nobody says it)
        const auto shown = QGuiApplication::screens();
        for (const QScreen *screen : shown) {
            seen.append({.plug = screen->name(), .vendor = screen->manufacturer(), .model = screen->model(), .millimetres = screen->physicalSize().toSize()});
        }
    }
    QList<Screen> usable;
    std::copy_if(m_screens.cbegin(), m_screens.cend(), std::back_inserter(usable), [](const Screen &screen) {
        return screen.isUsable();
    });
    const QStringList names = namesOf(usable, seen, QLocale().language() == QLocale::Italian);
    QVariantList list;
    for (qsizetype i = 0; i < usable.size(); ++i) {
        const Screen &screen = usable[i];
        list.append(QVariantMap{{u"id"_s, screen.id}, {u"label"_s, screen.label}, {u"name"_s, names[i]}, {u"internal"_s, screen.internal}, {u"percent"_s, screen.percent()}, {u"failed"_s, screen.failed}});
    }
    return list;
}

QStringList Brightness::ids() const
{
    QStringList ids;
    for (const Screen &screen : m_screens) {
        if (screen.isUsable()) {
            ids.append(screen.id);
        }
    }
    return ids;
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
        Q_EMIT changed();
    }
}

bool Brightness::failed() const
{
    const qsizetype at = choose(m_screens, m_current);
    return at >= 0 && m_screens[at].failed;
}

void Brightness::dismiss()
{
    bool any = false;
    for (Screen &screen : m_screens) {
        any = std::exchange(screen.failed, false) || any;
    }
    if (any) {
        Q_EMIT changed();
    }
}

#include "moc_brightness.cpp"
