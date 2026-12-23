/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QList>
#include <QLocale>
#include <QString>
#include <QTimeZone>

// The cities of the time zones, in words: their names and their countries' in the user's language (CLDR), the hour they
// go by, when their clocks change, and how to find one.
namespace NgZones
{
// the city a zone is named after; empty if it is named after none ("UTC", "Etc/GMT+3", "CET")
QString city(const QByteArray &id);
QString country(const QByteArray &id);
// "ora dell'Europa centrale", to go after the name of the city; "UTC+1" if it has no name
QString hourName(const QByteArray &id);
// "UTC+5:30"
QString offsetName(int seconds);

// When the clocks go forward or back: today's change, also when it has been already, or the next one within a year.
// "by" is in seconds (0: they do not change), "before" and "after" what the clock shows at that moment.
struct Change {
    int by = 0;
    bool past = false;
    QDateTime before;
    QDateTime after;
};
Change changeNear(const QTimeZone &zone, const QDateTime &now);

struct Place {
    QByteArray id;
    // what was found: the city of the zone, or a place in it
    QString name;
    QString country;
    // a place that is not the zone's own city: the city whose hour it has
    QString like;
};
// By city, country, region, name of the hour or "UTC+3", in the user's language or in English: the best first.
QList<Place> find(const QString &text);

// without accents, capitals and signs: as words to look for
QString plain(const QString &text);
}
