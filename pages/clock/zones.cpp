/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "zones.h"

#include <KCountry>
#include <KCountrySubdivision>

#include <QFile>
#include <QHash>
#include <QRegularExpression>
#include <QSet>

#include <unicode/locid.h>
#include <unicode/timezone.h>
#include <unicode/tznames.h>

#include <algorithm>
#include <memory>
#include <optional>

using namespace Qt::StringLiterals;

namespace
{
QString fromIcu(const icu::UnicodeString &text)
{
    return text.isBogus() ? QString() : QStringView(text.getBuffer(), text.length()).toString();
}

icu::UnicodeString toIcu(const QByteArray &id)
{
    return icu::UnicodeString::fromUTF8(id.toStdString());
}

const icu::Locale &userLocale()
{
    static const icu::Locale locale(QLocale().name().toLatin1().constData());
    return locale;
}

const icu::TimeZoneNames *names(const icu::Locale &locale)
{
    UErrorCode error = U_ZERO_ERROR;
    icu::TimeZoneNames *made = icu::TimeZoneNames::createInstance(locale, error);
    return U_SUCCESS(error) ? made : nullptr;
}

const icu::TimeZoneNames *userNames()
{
    static const std::unique_ptr<const icu::TimeZoneNames> own(names(userLocale()));
    return own.get();
}

const icu::TimeZoneNames *englishNames()
{
    static const std::unique_ptr<const icu::TimeZoneNames> english(names(icu::Locale::getEnglish()));
    return english.get();
}

// (CLDR goes by the first name a zone ever had: "Asia/Calcutta")
icu::UnicodeString canonical(const QByteArray &id)
{
    icu::UnicodeString found;
    UErrorCode error = U_ZERO_ERROR;
    icu::TimeZone::getCanonicalID(toIcu(id), found, error);
    return U_SUCCESS(error) ? found : toIcu(id);
}

QString cityIn(const icu::TimeZoneNames *names, const QByteArray &id)
{
    icu::UnicodeString found;
    if (names) {
        names->getExemplarLocationName(canonical(id), found);
    }
    // (none in CLDR: the zone's own name says it)
    return found.isEmpty() || found.isBogus() ? QString::fromLatin1(id.mid(id.lastIndexOf('/') + 1)).replace(u'_', u' ') : fromIcu(found);
}

// what CLDR calls the hours that go by one name ("America_Eastern")
icu::UnicodeString hourId(const QByteArray &id)
{
    icu::UnicodeString found;
    if (englishNames()) {
        englishNames()->getMetaZoneID(canonical(id), double(QDateTime::currentMSecsSinceEpoch()), found);
    }
    return found;
}

QString hourIn(const icu::TimeZoneNames *names, const QByteArray &id)
{
    if (!names) {
        return {};
    }
    const UDate now = double(QDateTime::currentMSecsSinceEpoch());
    icu::UnicodeString zone;
    names->getMetaZoneID(canonical(id), now, zone);
    if (zone.isEmpty()) {
        return {};
    }
    icu::UnicodeString found;
    // (where the clocks never change CLDR has one name only, the standard one)
    for (const UTimeZoneNameType type : {UTZNM_LONG_GENERIC, UTZNM_LONG_STANDARD}) {
        names->getMetaZoneDisplayName(zone, type, found);
        if (!found.isEmpty() && !found.isBogus()) {
            return fromIcu(found);
        }
    }
    return {};
}

QString countryName(const QByteArray &code, const icu::Locale &in)
{
    icu::UnicodeString found;
    icu::Locale("", code.constData()).getDisplayCountry(in, found);
    return fromIcu(found);
}

// the zones named after a city, in the order of the time zone database: within a country the most people first
struct Table {
    QList<QByteArray> ids;
    QHash<QByteArray, QByteArray> country;
};
const Table &table()
{
    static const Table made = [] {
        Table table;
        QFile file(u"/usr/share/zoneinfo/zone.tab"_s);
        if (file.open(QFile::ReadOnly)) {
            while (!file.atEnd()) {
                const QByteArray line = file.readLine().trimmed();
                const QList<QByteArray> parts = line.split('\t');
                if (!line.startsWith('#') && parts.size() >= 3) {
                    table.ids.append(parts[2]);
                    table.country.insert(parts[2], parts[0]);
                }
            }
        }
        if (table.ids.isEmpty()) {
            const auto all = QTimeZone::availableTimeZoneIds();
            for (const QByteArray &id : all) {
                if (const QString code = QLocale::territoryToCode(QTimeZone(id).territory()); code.size() == 2) {
                    table.ids.append(id);
                    table.country.insert(id, code.toLatin1());
                }
            }
        }
        return table;
    }();
    return made;
}

QByteArray countryCode(const QByteArray &id)
{
    if (const auto known = table().country.constFind(id); known != table().country.constEnd()) {
        return *known;
    }
    // (an older name of a zone: "Asia/Calcutta", "Europe/Kiev")
    char code[8] = {};
    UErrorCode error = U_ZERO_ERROR;
    icu::TimeZone::getRegion(toIcu(id), code, sizeof code, error);
    const QByteArray found(code, qstrnlen(code, sizeof code));
    return U_FAILURE(error) || found == "001" ? QByteArray() : found;
}

// what a place is looked for by, in the order in which it counts
struct Entry {
    NgZones::Place place;
    QString name;
    QString country;
    QString rest;
    // the one city of its country that is told first for its hour
    bool first = false;
};

const QList<Entry> &cities()
{
    static const QList<Entry> made = [] {
        QList<Entry> all;
        // (a QString at once: the sum of two is only a promise that holds references)
        const auto joined = [](std::initializer_list<QString> texts) -> QString {
            return u' ' + NgZones::plain(QStringList(texts).join(u' ')) + u' ';
        };
        for (const QByteArray &id : table().ids) {
            const QByteArray code = table().country.value(id);
            const NgZones::Place place{id, NgZones::city(id), countryName(code, userLocale()), {}};
            all.append({place, joined({place.name, cityIn(englishNames(), id), QString::fromLatin1(id.mid(id.lastIndexOf('/') + 1))}), joined({place.country, countryName(code, icu::Locale::getEnglish())}), joined({hourIn(userNames(), id), hourIn(englishNames(), id)})});
        }
        // (the others that share the hour come after: of a country with several, what one looks for is which)
        QSet<QString> hours;
        for (Entry &entry : all) {
            const QString hour = QString::fromLatin1(table().country.value(entry.place.id)) + fromIcu(hourId(entry.place.id));
            entry.first = !hours.contains(hour);
            hours.insert(hour);
        }
        all.append({{"UTC", u"UTC"_s, {}, {}}, u" utc gmt "_s, {}, joined({hourIn(userNames(), "UTC"), hourIn(englishNames(), "UTC")})});
        return all;
    }();
    return made;
}

// Provinces, regions and states: most cities have no zone of their own ("Milano", "California")
const QList<Entry> &regions()
{
    static const QList<Entry> made = [] {
        QList<Entry> all;
        const auto add = [&all](const KCountrySubdivision &region, const QList<const char *> &ofCountry, const QString &country, const auto &self) -> void {
            const QList<const char *> own = region.timeZoneIds();
            const QList<const char *> &zones = own.isEmpty() ? ofCountry : own;
            // (more than one: none of them can be said to be the hour there)
            if (zones.size() == 1) {
                const QByteArray id(zones.first());
                all.append({{id, region.name(), country, NgZones::city(id)}, u' ' + NgZones::plain(region.name()) + u' ', {}, {}});
            }
            const auto inner = region.subdivisions();
            for (const KCountrySubdivision &one : inner) {
                self(one, zones, country, self);
            }
        };
        const auto countries = KCountry::allCountries();
        for (const KCountry &country : countries) {
            const QString name = countryName(country.alpha2().toLatin1(), userLocale());
            const auto inner = country.subdivisions();
            for (const KCountrySubdivision &one : inner) {
                add(one, country.timeZoneIds(), name, add);
            }
        }
        return all;
    }();
    return made;
}

// "UTC+5:30", "gmt-3", "+2": in seconds
std::optional<int> offsetIn(const QString &text)
{
    static const QRegularExpression form(u"^\\s*(?:utc|gmt)?\\s*([+\u2212-])\\s*(\\d{1,2})(?:[:.]?(\\d{2}))?\\s*$"_s, QRegularExpression::CaseInsensitiveOption);
    const auto match = form.match(text);
    if (!match.hasMatch()) {
        return {};
    }
    const int seconds = match.captured(2).toInt() * 3600 + match.captured(3).toInt() * 60;
    return match.captured(1) == u'+' ? seconds : -seconds;
}
}

QString NgZones::plain(const QString &text)
{
    QString out;
    const QString apart = text.normalized(QString::NormalizationForm_KD).toCaseFolded();
    for (const QChar c : apart) {
        if (c.isLetterOrNumber()) {
            out.append(c);
        } else if (!c.isMark() && !out.endsWith(u' ')) {
            out.append(u' ');
        }
    }
    return out.trimmed();
}

QString NgZones::city(const QByteArray &id)
{
    return countryCode(id).isEmpty() ? QString() : cityIn(userNames(), id);
}

QString NgZones::country(const QByteArray &id)
{
    const QByteArray code = countryCode(id);
    return code.isEmpty() ? QString() : countryName(code, userLocale());
}

QString NgZones::offsetName(int seconds)
{
    if (seconds == 0) {
        return u"UTC"_s;
    }
    const int minutes = std::abs(seconds) / 60;
    const QString rest = minutes % 60 ? u":%1"_s.arg(minutes % 60, 2, 10, '0'_L1) : QString();
    return u"UTC%1%2%3"_s.arg(seconds < 0 ? u'\u2212' : u'+').arg(minutes / 60).arg(rest);
}

QString NgZones::hourName(const QByteArray &id)
{
    QString name = hourIn(userNames(), id);
    if (name.isEmpty()) {
        const QTimeZone zone(id);
        return zone.isValid() ? offsetName(zone.offsetFromUtc(QDateTime::currentDateTimeUtc())) : QString();
    }
    // (it goes after a name; English and German write it with a capital there too)
    if (QLocale().language() == QLocale::Italian && name.startsWith("Ora "_L1)) {
        name[0] = u'o';
    }
    return name;
}

NgZones::Change NgZones::changeNear(const QTimeZone &zone, const QDateTime &now)
{
    Change change;
    if (!zone.isValid()) {
        return change;
    }
    const auto told = [&zone](const QTimeZone::OffsetData &at, bool past) {
        const int before = zone.offsetFromUtc(at.atUtc.addSecs(-1));
        const auto wall = [&at](int offset) {
            const QDateTime there = at.atUtc.addSecs(offset);
            return QDateTime(there.date(), there.time(), QTimeZone::UTC);
        };
        return Change{at.offsetFromUtc - before, past, wall(before), wall(at.offsetFromUtc)};
    };
    const QDate today = now.toTimeZone(zone).date();
    if (const auto last = zone.previousTransition(now.addMSecs(1)); last.atUtc.isValid()) {
        change = told(last, true);
        if (change.by != 0 && change.after.date() == today) {
            return change;
        }
    }
    // (not every line of the table moves the clocks: some only change a name)
    const QDateTime end = now.addDays(370);
    for (auto next = zone.nextTransition(now); next.atUtc.isValid() && next.atUtc < end; next = zone.nextTransition(next.atUtc)) {
        change = told(next, false);
        if (change.by != 0) {
            return change;
        }
    }
    return {};
}

QList<NgZones::Place> NgZones::find(const QString &text)
{
    QList<std::pair<int, Place>> found;
    if (const auto offset = offsetIn(text)) {
        const QDateTime now = QDateTime::currentDateTimeUtc();
        for (const Entry &entry : cities()) {
            if (const QTimeZone zone(entry.place.id); zone.isValid() && zone.offsetFromUtc(now) == *offset) {
                found.append({0, entry.place});
            }
        }
    } else {
        const QString wanted = plain(text);
        const QStringList words = wanted.split(u' ', Qt::SkipEmptyParts);
        if (words.isEmpty()) {
            return {};
        }
        // every word at the beginning of one of its own
        const auto all = [&words](const QString &in) {
            return std::ranges::all_of(words, [&in](const QString &word) {
                return in.contains(u' ' + word);
            });
        };
        QSet<QString> names;
        for (const Entry &entry : cities()) {
            const int rank = entry.name.startsWith(u' ' + wanted + u' ') ? 0
                : entry.name.startsWith(u' ' + wanted)                   ? 1
                // (before a word inside the name of a city: "stati" is also the beginning of "McMurdo Station". One of its two names, and not "Isole minori degli Stati Uniti")
                : entry.country.startsWith(u' ' + wanted + u' ') || entry.country.endsWith(u' ' + wanted + u' ') ? 2
                : all(entry.name)                                        ? 3
                : all(entry.country)                                     ? 4
                : all(entry.name + entry.country)                        ? 5
                : all(entry.name + entry.country + entry.rest)           ? 8
                                                                         : -1;
            if (rank >= 0) {
                // (found by its country: one city for each hour, then the rest)
                const bool byCountry = rank == 2 || rank == 4;
                found.append({rank * 2 + (byCountry && !entry.first ? 1 : 0), entry.place});
                names.insert(entry.place.name + entry.place.country);
            }
        }
        // (two letters are the beginning of half of the world)
        if (wanted.size() >= 3) {
            const QString start = u' ' + wanted;
            for (const Entry &entry : regions()) {
                const int rank = entry.name == start + u' ' ? 0 : entry.name.startsWith(start) ? 6 : all(entry.name) ? 7 : all(entry.name + u' ' + plain(entry.place.country) + u' ') ? 7 : -1;
                if (rank >= 0 && !names.contains(entry.place.name + entry.place.country)) {
                    names.insert(entry.place.name + entry.place.country);
                    found.append({rank * 2, entry.place});
                }
            }
        }
    }
    // (what is alike stays in the order of the table)
    std::ranges::stable_sort(found, {}, &std::pair<int, Place>::first);
    QList<Place> places;
    for (const auto &[rank, place] : std::as_const(found)) {
        places.append(place);
    }
    return places;
}
