/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "ngclock.h"

#include "zones.h"

#include <KDirWatch>
#include <KPluginFactory>

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusReply>
#include <QProcess>
#include <QQuickItem>
#include <QQuickRenderControl>
#include <QQuickWindow>

#include <algorithm>
#include <utility>

using namespace Qt::StringLiterals;

K_PLUGIN_CLASS_WITH_JSON(NgClockPage, "kcm_ngclock.json")

namespace
{
const QString Zone = u"zone"_s;
const QString Automatic = u"automatic"_s;
const QString Time = u"time"_s;
constexpr int Looks = 16; // (the program that sets the clock takes a moment to start or to stop)
constexpr int Pause = 600;

QString shortTime(QTime time)
{
    return QLocale().toString(time, QLocale::ShortFormat);
}
}

NgClockPage::NgClockPage(QObject *parent, const KPluginMetaData &data)
    : KQuickConfigModule(parent, data)
    , m_zone(QTimeZone::systemTimeZone())
{
    setButtons(NoAdditionalButton);
    m_second.setSingleShot(true);
    m_second.setTimerType(Qt::PreciseTimer);
    connect(&m_second, &QTimer::timeout, this, &NgClockPage::tick);
    m_soon.setSingleShot(true);
    m_soon.setInterval(150);
    connect(&m_soon, &QTimer::timeout, this, &NgClockPage::readWritten);
    m_settling.setSingleShot(true);
    m_settling.setInterval(Pause);
    connect(&m_settling, &QTimer::timeout, &m_service, &TimeService::confirm);

    connect(&m_service, &TimeService::changed, this, &NgClockPage::serviceChanged);
    connect(&m_service, &TimeService::done, this, &NgClockPage::ended);

    auto *files = new KDirWatch(this);
    files->addFile(NgWritten::panelFile());
    files->addFile(NgWritten::regionFile());
    connect(files, &KDirWatch::dirty, &m_soon, qOverload<>(&QTimer::start));
    connect(files, &KDirWatch::created, &m_soon, qOverload<>(&QTimer::start));
    connect(files, &KDirWatch::deleted, &m_soon, qOverload<>(&QTimer::start));

    readZone();
    readWritten();
    m_minute = QDateTime::currentSecsSinceEpoch() / 60;
}

NgClockPage::~NgClockPage()
{
    // (the page goes after this, and leaves its window while it does)
    if (m_page) {
        m_page->disconnect(this);
    }
    if (m_window) {
        m_window->removeEventFilter(this);
    }
}

// --- the clock

QTimeZone NgClockPage::zone() const
{
    return m_zone;
}

QLocale NgClockPage::words() const
{
    // (as NgPage::t: Italian or English. By its name: the system's locale has the days and months of LC_TIME, which may
    // be of another language)
    const QLocale own(QLocale().name());
    return own.language() == QLocale::Italian || own.language() == QLocale::English ? own : QLocale(QLocale::English);
}

void NgClockPage::watch(bool shown, QQuickItem *page)
{
    m_shown = shown;
    if (m_page != page) {
        m_page = page;
        connect(page, &QQuickItem::windowChanged, this, &NgClockPage::look);
    }
    look();
}

void NgClockPage::look()
{
    // (in the program the page is drawn into a widget: the window is the one the widget is in. A minimised one is only told
    // by not being exposed any more: on Wayland it has no other sign)
    QWindow *window = m_page ? m_page->window() : nullptr;
    if (window) {
        if (QWindow *around = QQuickRenderControl::renderWindowFor(static_cast<QQuickWindow *>(window))) {
            window = around;
        }
    }
    if (m_window != window) {
        if (m_window) {
            m_window->removeEventFilter(this);
        }
        m_window = window;
        m_exposed = false;
        if (window) {
            window->installEventFilter(this);
        }
    }
    const bool exposed = window && window->isExposed();
    m_exposed = m_exposed || exposed;
    // (the widget's window may not be there yet when the page is: until it is, the page goes on, and "tick" looks again)
    const bool seen = m_shown && (exposed || !m_exposed);
    if (m_seen == seen) {
        return;
    }
    m_seen = seen;
    m_service.watch(seen);
    if (seen) {
        askFollows();
        tick();
    } else {
        m_second.stop();
    }
}

bool NgClockPage::eventFilter(QObject *object, QEvent *event)
{
    if (object == m_window && event->type() == QEvent::Expose) {
        look();
    }
    return KQuickConfigModule::eventFilter(object, event);
}

void NgClockPage::askAgain()
{
    m_service.refresh();
}

void NgClockPage::tick()
{
    if (m_seen && !m_exposed) {
        look();
    }
    const QDateTime now = QDateTime::currentDateTimeUtc();
    if (const int minute = now.toSecsSinceEpoch() / 60; minute != m_minute) {
        m_minute = minute;
        // (a new day, or the clocks have changed this very minute)
        if (now.toTimeZone(zone()).date() != m_day || (!m_change.isEmpty() && !m_changePast && m_change.value(u"when"_s).toInt() == 0)) {
            readZone();
        }
        Q_EMIT minuteChanged();
    }
    Q_EMIT ticked();
    if (m_seen) {
        m_second.start(1000 - now.time().msec() + 5);
    }
}

int NgClockPage::minute() const
{
    return m_minute;
}

QVariantMap NgClockPage::now() const
{
    const QTime time = QDateTime::currentDateTimeUtc().toTimeZone(zone()).time();
    const QLocale locale;
    QString text = shortTime(time);
    QString half;
    for (const QString &name : {locale.amText(), locale.pmText()}) {
        if (!name.isEmpty() && text.contains(name, Qt::CaseInsensitive)) {
            text.remove(name, Qt::CaseInsensitive);
            half = name;
        }
    }
    const QDate date = QDateTime::currentDateTimeUtc().toTimeZone(zone()).date();
    return {
        {u"time"_s, text.trimmed()},
        {u"seconds"_s, u"%1"_s.arg(time.second(), 2, 10, '0'_L1)},
        {u"half"_s, half},
        {u"date"_s, locale.toString(date, QLocale::LongFormat)},
        {u"hour"_s, time.hour()},
        {u"minute"_s, time.minute()},
        {u"second"_s, time.second()},
    };
}

// --- the city

void NgClockPage::readZone()
{
    const QByteArray id = m_service.state().zone.isEmpty() ? QTimeZone::systemTimeZoneId() : m_service.state().zone;
    const QTimeZone named(id);
    // (a name that Qt does not know: the hour is still the computer's)
    m_zone = named.isValid() ? named : QTimeZone::systemTimeZone();
    if (!m_zone.isValid()) {
        m_zone = QTimeZone::utc();
    }
    const QString city = NgZones::city(id);
    m_place = {
        {u"id"_s, QString::fromLatin1(id)},
        {u"city"_s, city},
        {u"country"_s, NgZones::country(id)},
        {u"hour"_s, NgZones::hourName(id)},
        {u"known"_s, named.isValid()},
    };

    const QDateTime now = QDateTime::currentDateTimeUtc();
    m_day = now.toTimeZone(m_zone).date();
    const NgZones::Change change = NgZones::changeNear(m_zone, now);
    m_changePast = change.past;
    m_change.clear();
    if (change.by != 0) {
        const QLocale locale = words();
        const QDate day = change.before.date();
        const bool italian = locale.language() == QLocale::Italian;
        const QString number = italian && day.day() == 1 ? u"1º"_s : QString::number(day.day());
        // (without the year, which nobody would say: it is the next one that comes)
        const bool monthFirst = !italian && locale.dateFormat(QLocale::ShortFormat).startsWith(u'M');
        const QString month = locale.standaloneMonthName(day.month());
        m_change = {
            {u"day"_s, locale.standaloneDayName(day.dayOfWeek())},
            {u"date"_s, (monthFirst ? QStringList{month, number} : QStringList{number, month}).join(u' ')},
            {u"when"_s, change.past ? -1 : std::min<qint64>(2, m_day.daysTo(day))},
            {u"minutes"_s, change.by / 60},
            {u"from"_s, shortTime(change.before.time())},
            {u"to"_s, shortTime(change.after.time())},
        };
    }
    Q_EMIT placeChanged();
}

QVariantMap NgClockPage::place() const
{
    return m_place;
}

QVariantMap NgClockPage::change() const
{
    return m_change;
}

QString NgClockPage::cityOf(const QString &id) const
{
    const QString city = NgZones::city(id.toLatin1());
    return city.isEmpty() ? id : city;
}

QVariantList NgClockPage::find(const QString &text) const
{
    QVariantList list;
    const auto places = NgZones::find(text);
    for (const NgZones::Place &place : places) {
        list.append(QVariantMap{{u"id"_s, QString::fromLatin1(place.id)}, {u"name"_s, place.name}, {u"country"_s, place.country}, {u"like"_s, place.like}});
    }
    return list;
}

QVariantMap NgClockPage::hourIn(const QString &id) const
{
    const QTimeZone there(id.toLatin1());
    if (!there.isValid()) {
        return {};
    }
    const QDateTime now = QDateTime::currentDateTimeUtc();
    const QDateTime here = now.toTimeZone(zone());
    const QDateTime away = now.toTimeZone(there);
    return {
        {u"time"_s, shortTime(away.time())},
        {u"day"_s, here.date().daysTo(away.date())},
        {u"minutes"_s, (away.offsetFromUtc() - here.offsetFromUtc()) / 60},
    };
}

// --- the service

QString NgClockPage::state() const
{
    return m_service.reach();
}

QVariantMap NgClockPage::automatic() const
{
    const TimeService::State &state = m_service.state();
    return {{u"can"_s, state.canNtp}, {u"on"_s, state.ntp}, {u"right"_s, state.synchronized}, {u"windows"_s, state.localRtc}};
}

QString NgClockPage::busy() const
{
    return m_busy;
}

QString NgClockPage::wanted() const
{
    return m_wanted;
}

QVariantMap NgClockPage::trouble() const
{
    return m_trouble;
}

QString NgClockPage::before() const
{
    return m_before.isEmpty() ? QString() : cityOf(m_before.last());
}

void NgClockPage::serviceChanged()
{
    const QString id = QString::fromLatin1(m_service.state().zone);
    if (!id.isEmpty() && id != m_place.value(u"id"_s).toString()) {
        // (somebody else has changed it: what there was before that is not for this page to put back)
        if (id != (m_busy == Zone ? m_wanted : m_left)) {
            m_before.clear();
            m_from.clear();
        }
        readZone();
        Q_EMIT minuteChanged();
        Q_EMIT ticked();
    }
    // (it came late, or was done elsewhere: that it did not work is not true any more)
    if (!m_trouble.isEmpty() && cameTrue(m_trouble.value(u"what"_s).toString())) {
        m_trouble.clear();
    }
    Q_EMIT changed();
}

bool NgClockPage::cameTrue(const QString &what) const
{
    return (what == Automatic && m_service.state().ntp == m_wantedOn) || (what == Zone && QString::fromLatin1(m_service.state().zone) == m_wantedZone);
}

void NgClockPage::begin(const QString &what, const QString &wanted)
{
    m_busy = what;
    m_wanted = wanted;
    if (what == Zone) {
        m_wantedZone = wanted;
    }
    m_looks = Looks;
    m_trouble.clear();
    Q_EMIT changed();
}

void NgClockPage::setAutomatic(bool on)
{
    if (!m_busy.isEmpty() || on == m_service.state().ntp) {
        return;
    }
    m_wantedOn = on;
    begin(Automatic, on ? u"on"_s : u"off"_s);
    m_service.setNtp(on);
}

void NgClockPage::setZone(const QString &id)
{
    if (!m_busy.isEmpty() || id == m_place.value(u"id"_s).toString()) {
        return;
    }
    m_undoing = false;
    m_from = m_place.value(u"id"_s).toString();
    begin(Zone, id);
    m_service.setZone(id.toLatin1());
}

void NgClockPage::undoZone()
{
    if (m_busy.isEmpty() && !m_before.isEmpty()) {
        m_undoing = true;
        m_from = m_place.value(u"id"_s).toString();
        begin(Zone, m_before.last());
        m_service.setZone(m_before.last().toLatin1());
    }
}

void NgClockPage::ended(const QString &error)
{
    if (error.isEmpty() && m_busy == Automatic && m_service.state().ntp != m_wantedOn && --m_looks > 0) {
        m_settling.start();
        return;
    }
    const QString what = std::exchange(m_busy, {});
    const QString wanted = std::exchange(m_wanted, {});
    QString why = error;
    if (error.isEmpty()) {
        if (what == Automatic && !cameTrue(what)) {
            why = u"failed"_s;
        } else if (what == Zone) {
            if (m_undoing) {
                if (!m_before.isEmpty()) {
                    m_before.removeLast();
                }
            } else if (QTimeZone(m_from.toLatin1()).isValid()) {
                m_before.append(m_from);
            }
            m_left = wanted;
        }
    }
    if (!why.isEmpty()) {
        // (changed by somebody else while the password was being asked for)
        if (what == Zone && m_place.value(u"id"_s).toString() != m_from) {
            m_before.clear();
        }
        if (!cameTrue(what)) {
            m_trouble = {{u"what"_s, what}, {u"why"_s, why}};
        }
        Q_EMIT settle();
    } else if (what == Time) {
        tick();
        Q_EMIT timeSet();
    }
    Q_EMIT changed();
    // (or somebody else has changed it once more already)
    if (what == Zone && why.isEmpty() && cameTrue(what)) {
        Q_EMIT zoneSet();
    }
}

void NgClockPage::dismiss()
{
    m_trouble.clear();
    Q_EMIT changed();
}

// --- by hand

QString NgClockPage::dateText() const
{
    return NgByHand::shown(QDateTime::currentDateTimeUtc().toTimeZone(zone()).date(), QLocale());
}

QString NgClockPage::timeText() const
{
    return NgByHand::shown(QDateTime::currentDateTimeUtc().toTimeZone(zone()).time(), QLocale());
}

QString NgClockPage::dateMoved(const QString &text, int days) const
{
    const QDate today = QDateTime::currentDateTimeUtc().toTimeZone(zone()).date();
    const auto typed = NgByHand::date(text, today, QLocale(), words());
    return NgByHand::shown((typed.date.isValid() ? typed.date : today).addDays(days), QLocale());
}

QTime NgClockPage::typedOrNow(const QString &text) const
{
    const auto typed = NgByHand::time(text, QLocale());
    return typed.time.isValid() ? typed.time : QDateTime::currentDateTimeUtc().toTimeZone(zone()).time();
}

QString NgClockPage::timeMoved(const QString &text, int minutes) const
{
    return NgByHand::shown(typedOrNow(text).addSecs(minutes * 60), QLocale());
}

int NgClockPage::daysOver(const QString &text, int minutes) const
{
    const QTime from = typedOrNow(text);
    const QTime to = from.addSecs(minutes * 60);
    return minutes > 0 && to < from ? 1 : minutes < 0 && to > from ? -1 : 0;
}

namespace
{
struct Weighed {
    QString field;
    NgByHand::Move move;
};
Weighed weighed(const QString &date, const QString &time, const QTimeZone &zone, const QLocale &words)
{
    const QDateTime now = QDateTime::currentDateTimeUtc();
    std::optional<QDate> day;
    std::optional<QTime> hour;
    if (!date.isEmpty()) {
        const auto typed = NgByHand::date(date, now.toTimeZone(zone).date(), QLocale(), words);
        if (!typed.problem.isEmpty()) {
            return {u"date"_s, {typed.problem, {}, 0, 0}};
        }
        day = typed.date;
    }
    if (!time.isEmpty()) {
        const auto typed = NgByHand::time(time, QLocale());
        if (!typed.problem.isEmpty()) {
            return {u"time"_s, {typed.problem, {}, 0, 0}};
        }
        hour = typed.time;
    }
    return {u"time"_s, NgByHand::move(day, hour, now, zone)};
}
}

QVariantMap NgClockPage::weigh(const QString &date, const QString &time) const
{
    const Weighed it = weighed(date, time, zone(), words());
    if (!it.move.problem.isEmpty()) {
        return {{u"problem"_s, it.move.problem}, {u"field"_s, it.field}};
    }
    return {
        {u"day"_s, QLocale().toString(it.move.wall.date(), QLocale::LongFormat)},
        {u"time"_s, shortTime(it.move.wall.time())},
        {u"date"_s, NgByHand::shown(it.move.wall.date(), QLocale())},
        {u"seconds"_s, it.move.wallSeconds},
        {u"far"_s, NgByHand::isFar(it.move)},
    };
}

bool NgClockPage::setTime(const QString &date, const QString &time, bool sure)
{
    const Weighed it = weighed(date, time, zone(), words());
    if (!m_busy.isEmpty() || !it.move.problem.isEmpty()) {
        return false;
    }
    // (what is asked about is the very step that is sent: the clock or the city may have changed since)
    const auto asked = std::exchange(m_asked, {});
    if (NgByHand::isFar(it.move) && !(sure && asked && NgByHand::isSame(*asked, it.move, m_askedSince.elapsed(), !time.isEmpty()))) {
        m_asked = it.move;
        m_askedSince.start();
        return true;
    }
    begin(Time);
    m_service.moveClock(it.move.milliseconds);
    return false;
}

// --- what is written elsewhere

void NgClockPage::readWritten()
{
    m_region = NgWritten::region();
    m_panel = NgWritten::panelClock();
    Q_EMIT writtenChanged();
}

void NgClockPage::askFollows()
{
    QDBusMessage message = QDBusMessage::createMethodCall(u"org.kde.kded6"_s, u"/kded"_s, u"org.kde.kded6"_s, u"loadedModules"_s);
    message.setAutoStartService(false);
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message, 3000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        watcher->deleteLater();
        const QDBusReply<QStringList> reply = watcher->reply();
        if (const bool on = reply.isValid() && reply.value().contains("geotimezoned"_L1); on != m_follows) {
            m_follows = on;
            Q_EMIT writtenChanged();
        }
    });
}

bool NgClockPage::follows() const
{
    return m_follows;
}

QVariantMap NgClockPage::written() const
{
    const QLocale locale;
    return {
        {u"twelve"_s, locale.timeFormat(QLocale::ShortFormat).contains(u'a', Qt::CaseInsensitive)},
        {u"week"_s, words().standaloneDayName(locale.firstDayOfWeek())},
        {u"region"_s, NgWritten::regionName(m_region.now)},
        {u"later"_s, m_region.later.isEmpty() ? QString() : NgWritten::regionName(m_region.later)},
    };
}

QVariantMap NgClockPage::panel() const
{
    QStringList cities;
    for (const QByteArray &id : m_panel.cities) {
        if (QTimeZone(id).isValid()) {
            cities.append(QString::fromLatin1(id));
        }
    }
    return {{u"there"_s, m_panel.there}, {u"cities"_s, cities}, {u"hours"_s, m_panel.hours}};
}

void NgClockPage::openPage(const QString &pluginId)
{
    // the program is unique: started again with a page, the window that is open shows it
    QProcess::startDetached(QCoreApplication::applicationFilePath(), {pluginId});
}

#include "moc_ngclock.cpp"
#include "ngclock.moc"
