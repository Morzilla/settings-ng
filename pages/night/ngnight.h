/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include "nightrules.h"
#include "trial.h"

#include <KQuickConfigModule>

#include <QTimer>
#include <QVariantMap>

// Settings NG's page for the night light: what KWin says it is doing, its settings, the hours of KDE's day and night
// service. Opening it only reads. What is chosen is written at once, a few keys at a time, as KDE's own pages write it.
class NgNight : public KQuickConfigModule
{
    Q_OBJECT
    // "asking", "here", "away" (KWin was there: it is starting again), "none" (nobody here can do it),
    // "unable" (KWin says that it cannot)
    Q_PROPERTY(QString state READ state NOTIFY changed)
    // what the night light is doing: "off", "paused", "always", "day", "warming", "night", "cooling"; empty: not known
    Q_PROPERTY(QString doing READ doing NOTIFY changed)
    // when that ends, as the user's clock writes it; empty: it does not, or it is not known
    Q_PROPERTY(QString until READ until NOTIFY changed)
    Q_PROPERTY(bool on READ on NOTIFY changed)
    // "sunset", "own" or "always"
    Q_PROPERTY(QString when READ when NOTIFY changed)
    // in kelvin; "warmth" is what is being tried, if anything is
    Q_PROPERTY(int warmth READ warmth NOTIFY changed)
    Q_PROPERTY(int dayWarmth READ dayWarmth NOTIFY changed)
    // the two hours one has set
    Q_PROPERTY(QString ownEvening READ ownEvening NOTIFY changed)
    Q_PROPERTY(QString ownMorning READ ownMorning NOTIFY changed)
    // the night of today: "evening" and "morning" as the clock writes them, and with their ends as parts of a day
    // ("from", "dark", "to", "light", and "now": 0 to 1, from midnight). Empty: it never comes, or it is not known
    Q_PROPERTY(QVariantMap night READ night NOTIFY changed)
    // the hours follow the sun: "sun"; or cannot: "nowhere" (the place is not known), "polar" (it does not set there)
    Q_PROPERTY(QString place READ place NOTIFY changed)
    // the service of the hours is needed, and does not answer
    Q_PROPERTY(bool hoursSilent READ hoursSilent NOTIFY changed)
    // how long the change takes, in minutes
    Q_PROPERTY(int change READ change NOTIFY changed)
    // the light and dark look goes by the same hours
    Q_PROPERTY(bool lookToo READ lookToo NOTIFY changed)
    // settings fixed by who manages the computer
    Q_PROPERTY(QStringList locked READ locked NOTIFY changed)
    // "" or "write" (it could not be written) or "unheard" (written, but KWin does something else)
    Q_PROPERTY(QString error READ error NOTIFY changed)

public:
    NgNight(QObject *parent, const KPluginMetaData &data);
    ~NgNight() override;

    QString state() const;
    QString doing() const;
    QString until() const;
    bool on() const;
    QString when() const;
    int warmth() const;
    int dayWarmth() const;
    QString ownEvening() const;
    QString ownMorning() const;
    QVariantMap night() const;
    QString place() const;
    bool hoursSilent() const;
    int change() const;
    bool lookToo() const;
    QStringList locked() const;
    QString error() const;

    // false: it could not be written
    Q_INVOKABLE bool turn(bool on);
    Q_INVOKABLE void setWhen(const QString &when);
    // "" (done), "unclear" (not a time), "close" (too close to the other one) or "write". "other": what is typed for the
    // other one and was too close until now, if anything: if the two go well together both are taken
    Q_INVOKABLE QString setHour(bool evening, const QString &typed, const QString &other);
    // what is typed is the hour that is set
    Q_INVOKABLE bool hourIs(bool evening, const QString &typed) const;
    // what is typed, some minutes later or earlier; as it is if it is not a time
    Q_INVOKABLE QString shifted(bool evening, const QString &typed, int minutes) const;
    // shows it on the screen, and writes it a moment later
    Q_INVOKABLE void tryWarmth(int warmth);
    Q_INVOKABLE void hold(bool held);
    // the page is no longer looked at: the screen goes back at once
    Q_INVOKABLE void letGo();
    Q_INVOKABLE void dismissError();
    Q_INVOKABLE void openPage(const QString &pluginId);

public Q_SLOTS:
    void refresh();

Q_SIGNALS:
    void changed();

private Q_SLOTS:
    void lightChanged(const QString &interface, const QVariantMap &values, const QStringList &gone);
    void hoursChanged(const QVariantMap &data);

private:
    void askLight();
    void askHours();
    void readFiles();
    bool wrote(bool done);
    // KWin does what the file says
    bool agrees() const;
    void look();
    bool hoursNeeded() const;
    bool working() const;

    // what is shown, made anew at every news
    struct Picture {
        QString doing;
        QString until;
        QVariantMap night;
        QString place;
    };

    Trial m_trial;
    QTimer m_soon;
    QTimer m_minute;
    QTimer m_patience;
    QTimer m_unheard;
    QTimer m_retryLight;
    QTimer m_retryHours;
    QString m_state;
    QVariantMap m_light;
    int m_asking = 0;
    bool m_lightAsked = false;
    NgNightRules::Settings m_settings;
    std::optional<NgNightRules::Place> m_found;
    bool m_lookToo = false;
    KDarkLightSchedule m_schedule;
    bool m_hoursThere = false;
    bool m_hoursAsked = false;
    int m_askingHours = 0;
    bool m_hoursSilent = false;
    Picture m_picture;
    QString m_error;
};
