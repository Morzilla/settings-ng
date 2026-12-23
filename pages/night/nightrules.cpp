/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "nightrules.h"

#include <KConfig>
#include <KConfigGroup>

#include <QDBusArgument>
#include <QDBusVariant>
#include <QLocale>
#include <QRegularExpression>
#include <QStandardPaths>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace NgNightRules
{
namespace
{
constexpr int Day = 24 * 60 * 60;
constexpr int Coldest = 6500;
constexpr int Warmest = 1000;
}

Settings read()
{
    Settings found;
    const auto note = [&found](const KConfigGroup &group, const char *key) {
        if (group.isEntryImmutable(key)) {
            found.locked.append(QString::fromLatin1(key));
        }
    };

    // (read from the disk each time: other programs write them too)
    const KConfig kwin(u"kwinrc"_s, KConfig::CascadeConfig);
    const KConfigGroup light = kwin.group(u"NightColor"_s);
    found.active = light.readEntry("Active", false);
    const QString mode = light.readEntry("Mode", QString());
    found.always = mode.compare("Constant"_L1, Qt::CaseInsensitive) == 0 || mode == "0"_L1;
    found.night = std::clamp(light.readEntry("NightTemperature", UsualNight), Warmest, Coldest);
    found.day = std::clamp(light.readEntry("DayTemperature", Neutral), Warmest, Coldest);
    for (const char *key : {"Active", "Mode", "NightTemperature"}) {
        note(light, key);
    }

    const KConfig time(u"knighttimerc"_s, KConfig::CascadeConfig);
    const QString source = time.group(u"General"_s).readEntry("Source", QString());
    found.ownHours = source.compare("Times"_L1, Qt::CaseInsensitive) == 0 || source == "1"_L1;
    const KConfigGroup place = time.group(u"Location"_s);
    found.findPlace = place.readEntry("Automatic", true);
    found.latitude = place.readEntry("Latitude", 0.0);
    found.longitude = place.readEntry("Longitude", 0.0);
    const KConfigGroup times = time.group(u"Times"_s);
    if (const QTime evening = times.readEntry("SunsetStart", QTime()); evening.isValid()) {
        found.evening = evening;
    }
    if (const QTime morning = times.readEntry("SunriseStart", QTime()); morning.isValid()) {
        found.morning = morning;
    }
    found.change = std::max(0, times.readEntry("TransitionDuration", 1800));
    note(time.group(u"General"_s), "Source");
    note(times, "SunsetStart");
    note(times, "SunriseStart");
    return found;
}

bool write(const QString &file, const QList<Entry> &entries)
{
    KConfig config(file, KConfig::CascadeConfig);
    if (std::any_of(entries.cbegin(), entries.cend(), [&config](const Entry &entry) {
            return config.group(entry.group).isEntryImmutable(entry.key);
        })) {
        return false;
    }
    for (const Entry &entry : entries) {
        KConfigGroup group = config.group(entry.group);
        if (entry.usual && !group.hasDefault(entry.key)) {
            group.revertToDefault(entry.key, KConfig::Notify);
        } else {
            group.writeEntry(entry.key, entry.value, KConfig::Notify);
        }
    }
    if (!config.sync()) {
        config.markAsClean(); // (or it would try again when it goes)
    }
    // (what is told as done is there)
    const KConfig written(file, KConfig::CascadeConfig);
    return std::all_of(entries.cbegin(), entries.cend(), [&written](const Entry &entry) {
        return written.group(entry.group).readEntry(entry.key, entry.usual ? entry.value : QString()) == entry.value;
    });
}

bool writeWhen(const Settings &now, const QString &when)
{
    const auto mode = [](bool always) {
        return write(u"kwinrc"_s, {{u"NightColor"_s, u"Mode"_s, always ? u"Constant"_s : u"DarkLight"_s, !always}});
    };
    if (when == "always"_L1) {
        // (the hours stay as they are: other things go by them)
        return now.always || mode(true);
    }
    const auto source = [](bool own) {
        return write(u"knighttimerc"_s, {{u"General"_s, u"Source"_s, own ? u"Times"_s : u"Location"_s, !own}});
    };
    // (the hours first: a night light that is always on does not look at them, should the second file not be written)
    const bool own = when == "own"_L1;
    if (own != now.ownHours && !source(own)) {
        return false;
    }
    if (now.always && !mode(false)) {
        if (own != now.ownHours) {
            source(now.ownHours);
        }
        return false;
    }
    return true;
}

bool writeWarmth(int kelvin)
{
    return write(u"kwinrc"_s, {{u"NightColor"_s, u"NightTemperature"_s, QString::number(kelvin), kelvin == UsualNight}});
}

std::optional<Place> placeFound()
{
    // (kdarklightstate.kcfg)
    const QString file = QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation) + u"/knighttimestaterc"_s;
    const KConfig state(file, KConfig::SimpleConfig);
    const KConfigGroup group = state.group(u"AutomaticLocation"_s);
    if (!group.readEntry("Available", false)) {
        return std::nullopt;
    }
    return Place{group.readEntry("Latitude", 0.0), group.readEntry("Longitude", 0.0)};
}

QTime timeFrom(const QString &typed, bool twelve, bool evening)
{
    QString text = typed.toLower();
    text.replace(QChar(0x202f), u' ').replace(QChar(0x00a0), u' ');
    text = text.simplified();
    static const QRegularExpression form(u"^(\\d{1,2})(?:(?: ?[:.,h] ?| )(\\d{1,2}))?(?:[:.](\\d{1,2}))? ?h?(?: ?(am?|pm?|a\\.m\\.|p\\.m\\.))?$"_s);
    static const QRegularExpression block(u"^(\\d{1,2})(\\d{2}) ?(am?|pm?)?$"_s);
    int hour = -1;
    int minute = 0;
    QString half;
    if (const auto match = form.match(text); match.hasMatch()) {
        hour = match.captured(1).toInt();
        minute = match.captured(2).toInt();
        half = match.captured(4);
    } else if (const auto match = block.match(text); match.hasMatch()) {
        hour = match.captured(1).toInt();
        minute = match.captured(2).toInt();
        half = match.captured(3);
    } else {
        // (a language that writes them in its own way)
        return QLocale().toTime(typed.trimmed(), QLocale::ShortFormat);
    }
    if (!half.isEmpty()) {
        if (hour < 1 || hour > 12) {
            return QTime();
        }
        hour = hour % 12 + (half.startsWith(u'p') ? 12 : 0);
    } else if (twelve && evening && hour >= 1 && hour <= 12 && !text.startsWith(u'0')) {
        hour = hour == 12 ? 0 : hour + 12;
    } else if (hour == 24 && minute == 0) {
        hour = 0;
    }
    return QTime(hour, minute); // (not valid if there is no such time)
}

bool tooClose(const QTime &evening, const QTime &morning, int change)
{
    const int night = (evening.secsTo(morning) + Day) % Day;
    return std::min(night, Day - night) <= std::max(change, 60);
}

std::optional<std::pair<QTime, QTime>> hoursWith(const Settings &now, bool evening, const QTime &time, const QTime &other)
{
    // (the seconds that another program may have set stay)
    const auto kept = [](const QTime &typed, const QTime &before) {
        return typed.hour() == before.hour() && typed.minute() == before.minute() ? before : typed;
    };
    const QTime mine = kept(time, evening ? now.evening : now.morning);
    const QTime saved = evening ? now.morning : now.evening;
    for (const QTime &another : {other.isValid() ? kept(other, saved) : saved, saved}) {
        const auto hours = evening ? std::pair(mine, another) : std::pair(another, mine);
        // (one that is as it was is never refused, whatever another program has set)
        if (!tooClose(hours.first, hours.second, now.change) || hours == std::pair(now.evening, now.morning)) {
            return hours;
        }
    }
    return std::nullopt;
}

bool writeHours(const Settings &now, const QTime &evening, const QTime &morning)
{
    QList<Entry> entries;
    if (evening != now.evening) {
        entries.append({u"Times"_s, u"SunsetStart"_s, evening.toString(u"HH:mm:ss"_s), evening == Settings().evening});
    }
    if (morning != now.morning) {
        entries.append({u"Times"_s, u"SunriseStart"_s, morning.toString(u"HH:mm:ss"_s), morning == Settings().morning});
    }
    return entries.isEmpty() || write(u"knighttimerc"_s, entries);
}

KDarkLightSchedule scheduleFrom(const QVariant &sent)
{
    if (!sent.canConvert<QDBusArgument>()) {
        return {};
    }
    const auto structure = sent.value<QDBusArgument>();
    if (structure.currentType() != QDBusArgument::StructureType) {
        return {};
    }
    QString name;
    QDBusVariant data;
    structure.beginStructure();
    structure >> name >> data;
    structure.endStructure();
    if (name != "dynamic"_L1 || !data.variant().canConvert<QDBusArgument>()) {
        return {};
    }
    const auto list = data.variant().value<QDBusArgument>();
    if (list.currentType() != QDBusArgument::ArrayType) {
        return {};
    }
    QList<KDarkLightCycle> cycles;
    list.beginArray();
    while (!list.atEnd()) {
        qint64 noon = 0;
        qint64 morning = 0;
        qint64 morningEnd = 0;
        qint64 evening = 0;
        qint64 eveningEnd = 0;
        list.beginStructure();
        list >> noon >> morning >> morningEnd >> evening >> eveningEnd;
        list.endStructure();
        const auto time = [](qint64 ms) {
            return QDateTime::fromMSecsSinceEpoch(ms);
        };
        cycles.append(KDarkLightCycle(time(noon), KDarkLightTransition(KDarkLightTransition::Morning, time(morning), time(morningEnd)),
                                      KDarkLightTransition(KDarkLightTransition::Evening, time(evening), time(eveningEnd))));
    }
    list.endArray();
    return KDarkLightSchedule(cycles);
}

std::optional<KDarkLightSchedule> scheduleFor(const Settings &settings, const std::optional<Place> &found, const QDateTime &now)
{
    const auto fixed = [&settings, &now] {
        return KDarkLightSchedule::forecast(now, settings.morning, settings.evening, std::chrono::seconds(settings.change));
    };
    if (settings.ownHours) {
        return fixed();
    }
    if (settings.findPlace && !found) {
        return std::nullopt;
    }
    const Place place = settings.findPlace ? *found : Place{settings.latitude, settings.longitude};
    if (const auto schedule = KDarkLightSchedule::forecast(now, place.latitude, place.longitude)) {
        return schedule;
    }
    return KDarkLightSchedule::forecast(now); // (where the sun does not set, the service goes by these)
}

bool isFixed(const KDarkLightSchedule &schedule, const Settings &settings, const QDateTime &now)
{
    const auto night = nightAt(schedule, now);
    if (!night) {
        return true; // (the sun never makes it)
    }
    const QTime evening = night->evening.toLocalTime().time();
    const QTime morning = night->morning.toLocalTime().time();
    return (evening == settings.evening && morning == settings.morning) || (evening == QTime(18, 0) && morning == QTime(6, 0));
}

std::optional<Night> nightAt(const KDarkLightSchedule &schedule, const QDateTime &now)
{
    const auto next = schedule.nextTransition(now);
    if (!next) {
        return std::nullopt;
    }
    const auto night = [](const KDarkLightTransition &evening, const KDarkLightTransition &morning) -> std::optional<Night> {
        if (evening.type() != KDarkLightTransition::Evening || morning.type() != KDarkLightTransition::Morning || evening.startDateTime() >= morning.startDateTime()) {
            return std::nullopt;
        }
        return Night{evening.startDateTime(), evening.endDateTime(), morning.startDateTime(), morning.endDateTime()};
    };
    const auto previous = schedule.previousTransition(now);
    if (next->type() == KDarkLightTransition::Morning) {
        return previous ? night(*previous, *next) : std::nullopt;
    }
    // (while it goes away it is still this one)
    if (previous && previous->type() == KDarkLightTransition::Morning && now < previous->endDateTime()) {
        // (well before: a transition counts as begun a minute early)
        if (const auto evening = schedule.previousTransition(previous->startDateTime().addSecs(-120))) {
            if (const auto current = night(*evening, *previous)) {
                return current;
            }
        }
    }
    const auto morning = schedule.nextTransition(next->startDateTime());
    return morning ? night(*next, *morning) : std::nullopt;
}
}
