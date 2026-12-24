/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <KQuickConfigModule>

#include <QElapsedTimer>
#include <QPointer>
#include <QTimeZone>
#include <QTimer>
#include <QVariantMap>
#include <QWindow>

#include <optional>

#include "byhand.h"
#include "timeservice.h"
#include "written.h"

// Settings NG, Date & time. One change at a time: each may ask for the password, and two questions one over the other
// would not say which is which.
class QQuickItem;
class NgClockPage : public KQuickConfigModule
{
    Q_OBJECT
    // the clock now: "time", "seconds", "half" (AM or PM, where they are used), "date", and "hour", "minute", "second" as numbers
    Q_PROPERTY(QVariantMap now READ now NOTIFY ticked)
    // another one each minute, for what is written beside the cities
    Q_PROPERTY(int minute READ minute NOTIFY minuteChanged)
    // the service for the clock: "asking", "slow", "here", "none"
    Q_PROPERTY(QString state READ state NOTIFY changed)
    // where the computer is: "id", "city", "country", "hour" (its name), "known" (a zone that Qt knows)
    Q_PROPERTY(QVariantMap place READ place NOTIFY placeChanged)
    // when its clocks change, empty if they do not within a year: "day", "date", "when" (-1 it has been, today; 0 today; 1
    // tomorrow; 2 later), "minutes" (below zero: back), "from" and "to" (what the clock shows)
    Q_PROPERTY(QVariantMap change READ change NOTIFY placeChanged)
    // "can", "on", "right" (the network has set it), "windows" (the inner clock goes by the local hour)
    Q_PROPERTY(QVariantMap automatic READ automatic NOTIFY changed)
    // what is being changed: "zone", "automatic", "time" or empty; and which zone, or "on" and "off"
    Q_PROPERTY(QString busy READ busy NOTIFY changed)
    Q_PROPERTY(QString wanted READ wanted NOTIFY changed)
    // the last change that did not come to be: "what" (as busy), "why" (see TimeService::done)
    Q_PROPERTY(QVariantMap trouble READ trouble NOTIFY changed)
    // the city there was before, empty if there is nothing to undo
    Q_PROPERTY(QString before READ before NOTIFY changed)
    // Plasma's service that changes the city by the network one is connected to is on
    Q_PROPERTY(bool follows READ follows NOTIFY writtenChanged)
    // "twelve", "time", "date", "week" (the day it begins with), "region", "later" (from the next login)
    Q_PROPERTY(QVariantMap written READ written NOTIFY writtenChanged)
    // "there", "cities" (ids), "hours" (12 or 24 if it has its own choice, else 0)
    Q_PROPERTY(QVariantMap panel READ panel NOTIFY writtenChanged)

public:
    NgClockPage(QObject *parent, const KPluginMetaData &data);
    ~NgClockPage() override;

    QVariantMap now() const;
    int minute() const;
    QString state() const;
    QVariantMap place() const;
    QVariantMap change() const;
    QVariantMap automatic() const;
    QString busy() const;
    QString wanted() const;
    QVariantMap trouble() const;
    QString before() const;
    bool follows() const;
    QVariantMap written() const;
    QVariantMap panel() const;

    // the clock ticks, and the service is asked, only while the page is in sight: shown, in a window that is on the screen
    Q_INVOKABLE void watch(bool shown, QQuickItem *page);
    Q_INVOKABLE void askAgain();
    Q_INVOKABLE void setAutomatic(bool on);
    Q_INVOKABLE void setZone(const QString &id);
    Q_INVOKABLE void undoZone();
    Q_INVOKABLE void dismiss();

    // cities, regions and countries: "id", "name", "country", "like"
    Q_INVOKABLE QVariantList find(const QString &text) const;
    // the hour in a zone: "time", "day" (-1 yesterday, 0, 1 tomorrow; two at the most), "minutes" (ahead of here; below zero: behind)
    Q_INVOKABLE QVariantMap hourIn(const QString &id) const;
    // the name of the city of a zone
    Q_INVOKABLE QString cityOf(const QString &id) const;

    // The date and the hour by hand, empty: as they are. "problem" (see NgByHand; with "field", "date" or "time"), or
    // "day" and "time" (what the clock will show), "date" (that day as the field writes it), "seconds" (how far it goes,
    // below zero: back), "far" (it is to be asked about first)
    Q_INVOKABLE QVariantMap weigh(const QString &date, const QString &time) const;
    // True if one must be asked first, and nothing has been done: a large step, unless one is "sure" of the last that was
    // asked about and this is still the same
    Q_INVOKABLE bool setTime(const QString &date, const QString &time, bool sure);
    // what the fields show when nothing has been typed
    Q_INVOKABLE QString dateText() const;
    Q_INVOKABLE QString timeText() const;
    // so many days or minutes away from what is typed, or from now
    Q_INVOKABLE QString dateMoved(const QString &text, int days) const;
    Q_INVOKABLE QString timeMoved(const QString &text, int minutes) const;
    // how many days one goes beyond with that: 0, or 1 and -1 across midnight
    Q_INVOKABLE int daysOver(const QString &text, int minutes) const;

    Q_INVOKABLE void openPage(const QString &pluginId);

Q_SIGNALS:
    void ticked();
    void minuteChanged();
    void changed();
    void placeChanged();
    void writtenChanged();
    // the clock has been set by hand
    void timeSet();
    // the city is the one asked for
    void zoneSet();
    // what has been asked for did not come to be: the controls show again how things are
    void settle();

private:
    bool eventFilter(QObject *object, QEvent *event) override;
    void look();
    void tick();
    void serviceChanged();
    void readZone();
    void readWritten();
    void askFollows();
    void begin(const QString &what, const QString &wanted = {});
    void ended(const QString &error);
    // what the last change asked for is how things are, whoever did it
    bool cameTrue(const QString &what) const;
    QTime typedOrNow(const QString &text) const;
    QTimeZone zone() const;
    // the locale the sentences of the page are written in
    QLocale words() const;

    TimeService m_service;
    QTimer m_second;
    QTimer m_soon;
    QTimer m_settling;
    int m_minute = 0;
    // of the city, for its change of the clocks to be found again
    QDate m_day;
    bool m_changePast = false;
    bool m_seen = false;
    bool m_shown = false;
    QPointer<QQuickItem> m_page;
    QPointer<QWindow> m_window;
    // it has been on the screen: from then on it is known when it is not
    bool m_exposed = false;

    QTimeZone m_zone;
    QVariantMap m_place;
    QVariantMap m_change;

    QString m_busy;
    QString m_wanted;
    bool m_wantedOn = false;
    QString m_wantedZone;
    int m_looks = 0;
    // the zone is being put back; the one there was when it was asked for, empty if somebody else has changed it since
    bool m_undoing = false;
    QString m_from;
    QVariantMap m_trouble;
    // the large step that is being asked about, and since when
    std::optional<NgByHand::Move> m_asked;
    QElapsedTimer m_askedSince;
    // the zones there were before each change made here, and the one that the last left
    QStringList m_before;
    QString m_left;

    NgWritten::Region m_region;
    NgWritten::PanelClock m_panel;
    bool m_follows = false;
};
