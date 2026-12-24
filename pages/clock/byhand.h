/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QDateTime>
#include <QLocale>
#include <QString>
#include <QTimeZone>

#include <optional>

// The date and the hour typed by hand, in the ways one writes them, and what they would change.
namespace NgByHand
{
// "unclear", "day" (that month has not so many), "year" (out of what a computer's clock is good for),
// "skipped" (on the day the clocks go forward that hour is not there)
struct Typed {
    QString problem;
    QDate date;
    QTime time;
};
// "23/12/2026" in the order of the locale, "23 12", "23.12.26", "2026-12-23", "23122026", "23 dicembre". "words": the locale
// of the page, whose months and days are understood too (LC_TIME may be of another language)
Typed date(const QString &text, const QDate &today, const QLocale &locale, const QLocale &words);
// "21:07", "21.07", "2107", "9", "9:07 pm"
Typed time(const QString &text, const QLocale &locale);

// with four digits for the year and two for the rest, in the order of the locale
QString shown(const QDate &date, const QLocale &locale);
QString shown(QTime time, const QLocale &locale);

// How far the clock goes, as one reads it on the wall, and in real time
struct Move {
    QString problem;
    // what the wall will show, as UTC
    QDateTime wall;
    qint64 wallSeconds = 0;
    qint64 milliseconds = 0;
};
// What is not given stays as it is: the hour goes on with its seconds, and one that is given begins its minute. An hour
// without a date is the one nearest to now: around midnight it may be yesterday's or tomorrow's.
Move move(const std::optional<QDate> &date, const std::optional<QTime> &time, const QDateTime &now, const QTimeZone &zone);
// more than a day of real time, however far the wall goes: it is asked about first
bool isFar(const Move &move);
// Whether a move is still the one that was asked about, so many milliseconds ago. Towards an hour that was typed ("fixed")
// there is less to go as time goes by.
bool isSame(const Move &asked, const Move &now, qint64 ago, bool fixed);
}
