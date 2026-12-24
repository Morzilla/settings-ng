/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "byhand.h"

#include <QRegularExpression>

#include <cstdlib>

using namespace Qt::StringLiterals;

namespace
{
constexpr int FirstYear = 2000;
constexpr int LastYear = 2099;
constexpr int HalfDay = 12 * 3600;
constexpr qint64 OneDay = 86400 * 1000;

// the order in which the locale writes the three: "dMy", "Mdy", "yMd"
QString orderOf(const QLocale &locale)
{
    QString order;
    const QString format = locale.dateFormat(QLocale::ShortFormat);
    for (const QChar c : format) {
        if ((c == u'd' || c == u'M' || c == u'y') && !order.contains(c)) {
            order.append(c);
        }
    }
    return order.size() == 3 ? order : u"dMy"_s;
}

int monthIn(const QString &word, const QLocale &locale)
{
    if (word.size() < 3) {
        return 0;
    }
    for (int month = 1; month <= 12; ++month) {
        if (locale.standaloneMonthName(month).startsWith(word, Qt::CaseInsensitive) || locale.monthName(month, QLocale::ShortFormat).startsWith(word, Qt::CaseInsensitive)) {
            return month;
        }
    }
    return 0;
}

// (one may write the day of the week too: the date is what counts)
bool isWeekday(const QString &word, const QLocale &locale)
{
    for (int day = 1; day <= 7; ++day) {
        if (word.size() >= 3 && locale.standaloneDayName(day).startsWith(word, Qt::CaseInsensitive)) {
            return true;
        }
    }
    return false;
}

bool twelve(const QLocale &locale)
{
    return locale.timeFormat(QLocale::ShortFormat).contains(u'a', Qt::CaseInsensitive);
}
}

NgByHand::Typed NgByHand::date(const QString &text, const QDate &today, const QLocale &locale, const QLocale &words)
{
    static const QRegularExpression parts(u"\\d+|\\p{L}+"_s);
    QStringList numbers;
    int named = 0;
    for (const auto &match : parts.globalMatch(text)) {
        const QString part = match.captured();
        if (part[0].isDigit()) {
            numbers.append(part);
            continue;
        }
        const int own = monthIn(part, locale);
        if (const int month = own > 0 ? own : monthIn(part, words); month > 0 && named == 0) {
            named = month;
        } else if (!isWeekday(part, locale) && !isWeekday(part, words)) {
            return {u"unclear"_s, {}, {}};
        }
    }
    QString order = orderOf(locale);
    // (all together, as on a number pad)
    if (named == 0 && numbers.size() == 1 && (numbers[0].size() == 8 || numbers[0].size() == 6)) {
        const QString all = numbers[0];
        const int year = all.size() - 4;
        numbers.clear();
        int at = 0;
        for (const QChar c : std::as_const(order)) {
            numbers.append(all.mid(at, c == u'y' ? year : 2));
            at += c == u'y' ? year : 2;
        }
    }
    if (named > 0) {
        order.remove(u'M');
    }
    if (!numbers.isEmpty() && numbers.first().size() == 4) {
        order.remove(u'y');
        order.prepend(u'y');
        if (named == 0) {
            order = u"yMd"_s;
        }
    } else if (numbers.size() < order.size()) {
        order.remove(u'y');
    } else if (!numbers.isEmpty() && order.startsWith(u'y') && numbers.last().size() == 4) {
        order = named > 0 ? u"dy"_s : u"dMy"_s;
    }
    if (numbers.size() != order.size()) {
        return {u"unclear"_s, {}, {}};
    }
    int day = 0;
    int month = named;
    int year = today.year();
    for (int i = 0; i < order.size(); ++i) {
        const int value = numbers[i].toInt();
        if (order[i] == u'd') {
            day = value;
        } else if (order[i] == u'M') {
            month = value;
        } else {
            year = numbers[i].size() <= 2 ? 2000 + value : value;
        }
    }
    if (month < 1 || month > 12 || day < 1 || day > 31) {
        return {u"unclear"_s, {}, {}};
    }
    if (year < FirstYear || year > LastYear) {
        return {u"year"_s, {}, {}};
    }
    const QDate date(year, month, day);
    return date.isValid() ? Typed{{}, date, {}} : Typed{u"day"_s, {}, {}};
}

NgByHand::Typed NgByHand::time(const QString &text, const QLocale &locale)
{
    static const QRegularExpression form(u"^(\\d{1,2}?)(?:\\s*[:.,h ]\\s*(\\d{1,2})|(\\d{2}))?(?!\\d)\\s*(\\S.*)?$"_s, QRegularExpression::CaseInsensitiveOption);
    const auto match = form.match(text.simplified());
    const Typed unclear{u"unclear"_s, {}, {}};
    if (!match.hasMatch()) {
        return unclear;
    }
    int hour = match.captured(1).toInt();
    const int minute = match.captured(2).isEmpty() ? match.captured(3).toInt() : match.captured(2).toInt();
    if (QString half = match.captured(4).remove(u'.').remove(u' '); !half.isEmpty()) {
        const auto is = [&half](const QString &name, const QString &letters) {
            return half.compare(QString(name).remove(u'.').remove(u' '), Qt::CaseInsensitive) == 0 || letters.startsWith(half, Qt::CaseInsensitive);
        };
        const bool after = is(locale.pmText(), u"pm"_s);
        if ((!after && !is(locale.amText(), u"am"_s)) || hour < 1 || hour > 12) {
            return unclear;
        }
        hour = hour % 12 + (after ? 12 : 0);
    }
    const QTime time(hour, minute);
    return time.isValid() ? Typed{{}, {}, time} : unclear;
}

QString NgByHand::shown(const QDate &date, const QLocale &locale)
{
    const QString order = orderOf(locale);
    const QString format = order == "yMd"_L1 ? u"yyyy-MM-dd"_s : order == "Mdy"_L1 ? u"MM/dd/yyyy"_s : u"dd/MM/yyyy"_s;
    return QLocale::c().toString(date, format);
}

QString NgByHand::shown(QTime time, const QLocale &locale)
{
    // (an ordinary space: the locale's own is one that nobody can type)
    return twelve(locale) ? QLocale::c().toString(time, u"h:mm AP"_s) : QLocale::c().toString(time, u"HH:mm"_s);
}

NgByHand::Move NgByHand::move(const std::optional<QDate> &date, const std::optional<QTime> &time, const QDateTime &now, const QTimeZone &zone)
{
    const QDateTime here = now.toTimeZone(zone);
    const QTime hour = time.value_or(here.time());
    QDate day = date.value_or(here.date());
    if (!date) {
        const int away = here.time().secsTo(hour);
        day = day.addDays(away > HalfDay ? -1 : away < -HalfDay ? 1 : 0);
    }
    // (when the clocks go back an hour comes twice: the one that is nearer to now)
    const QDateTime one(day, hour, zone, QDateTime::TransitionResolution::PreferBefore);
    const QDateTime other(day, hour, zone, QDateTime::TransitionResolution::PreferAfter);
    if (!one.isValid() || one.time() != hour || one.date() != day) {
        return {u"skipped"_s, {}, 0, 0};
    }
    const qint64 first = now.msecsTo(one);
    const qint64 second = now.msecsTo(other);
    Move move;
    move.milliseconds = std::abs(second) < std::abs(first) ? second : first;
    move.wall = QDateTime(day, hour, QTimeZone::UTC);
    move.wallSeconds = QDateTime(here.date(), here.time(), QTimeZone::UTC).msecsTo(move.wall) / 1000;
    return move;
}

bool NgByHand::isFar(const Move &move)
{
    return std::abs(move.milliseconds) > OneDay;
}

bool NgByHand::isSame(const Move &asked, const Move &now, qint64 ago, bool fixed)
{
    constexpr qint64 slack = 2000;
    return std::abs(asked.milliseconds - (fixed ? ago : 0) - now.milliseconds) <= slack;
}
