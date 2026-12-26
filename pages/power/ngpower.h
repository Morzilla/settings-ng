/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include "computerparts.h"

#include <KQuickConfigModule>

#include <QHash>
#include <QMap>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include <memory>

#include "powersettings.h"

// Settings NG's page for the battery and the power: one picture of what UPower, PowerDevil and powerdevilrc say, made
// anew when one of them changes. Opening it only reads. What is chosen is written at once, a few keys at a time, and
// PowerDevil is told as KDE's own page does.
class NgPower : public KQuickConfigModule
{
    Q_OBJECT
    // what this computer has: a battery, a touchpad…
    Q_PROPERTY(ComputerParts *parts READ parts CONSTANT)
    // false until all have answered, or have not in time
    Q_PROPERTY(bool ready READ ready NOTIFY changed)
    // KDE's power service answers; without it the settings can be written but nobody applies them
    Q_PROPERTY(bool service READ service NOTIFY changed)
    // see Batteries
    Q_PROPERTY(QVariantMap battery READ battery NOTIFY changed)
    Q_PROPERTY(QVariantList batteries READ batteries NOTIFY changed)
    Q_PROPERTY(QVariantList accessories READ accessories NOTIFY changed)
    // see Batteries; "busy" (being changed), "refused" (the last change was not allowed) and "failed"
    Q_PROPERTY(QVariantMap limit READ limit NOTIFY changed)
    // "choices" ("power-saver", "balanced", "performance": those there are), "now", "asked" (being changed to), "failed",
    // "slowed" and "barred" (why performance is limited, or cannot be had), "holds" (the programs that keep a mode:
    // name, icon, reason, mode)
    Q_PROPERTY(QVariantMap modes READ modes NOTIFY changed)
    // "plugged", "battery" and "low" (the low battery): what is set for each, see PowerSettings::values; and "then", what
    // it does after the time for sleep, or would do if there were one
    Q_PROPERTY(QVariantMap settings READ settings NOTIFY changed)
    // what was written does not hold yet: "", "hold" or "lid", see Reloader
    Q_PROPERTY(QString waiting READ waiting NOTIFY changed)
    // UPower answers: without it nothing is known of the batteries and of the lid
    Q_PROPERTY(bool powerKnown READ powerKnown NOTIFY changed)
    // it has a battery; as it was last known, and yes where it never was (nothing is hidden by mistake)
    Q_PROPERTY(bool portable READ portable NOTIFY changed)
    // PowerDevil's profile in use: "AC", "Battery" or "LowBattery"; empty: not known
    Q_PROPERTY(QString profile READ profile NOTIFY changed)
    // the per cent under which PowerDevil uses the settings for a low battery
    Q_PROPERTY(int lowLevel READ lowLevel NOTIFY changed)
    // what this computer can do: "sleep", "hibernate", "lid", "screen"
    Q_PROPERTY(QVariantMap can READ can NOTIFY changed)
    // what keeps it awake now, see PowerSettings::inhibitions
    Q_PROPERTY(QVariantList awake READ awake NOTIFY changed)
    // "" or "write" (the settings could not be written), "service" (written, but PowerDevil did not answer) or
    // "back" (written, but the mode or a brightness of before could not be put back)
    Q_PROPERTY(QString error READ error NOTIFY changed)

public:
    NgPower(QObject *parent, const KPluginMetaData &data);

    bool ready() const;
    bool service() const;
    QVariantMap battery() const;
    QVariantList batteries() const;
    QVariantList accessories() const;
    QVariantMap limit() const;
    QVariantMap modes() const;
    QVariantMap settings() const;
    QString waiting() const;
    bool powerKnown() const;
    bool portable() const;
    QString profile() const;
    int lowLevel() const;
    QVariantMap can() const;
    QVariantList awake() const;
    QString error() const;

    // where: "plugged" or "battery"; what: "off", "sleep" (seconds; 0: never) or "lid" (an action)
    Q_INVOKABLE void set(const QString &where, const QString &what, int value);
    Q_INVOKABLE void setMode(const QString &mode);
    Q_INVOKABLE void setLimit(bool on);
    Q_INVOKABLE void dismissError();
    Q_INVOKABLE void openPage(const QString &pluginId);

public Q_SLOTS:
    void refresh();
    ComputerParts *parts() const;

Q_SIGNALS:
    void changed();

private Q_SLOTS:
    void later();
    void stopChanged();

private:
    // what has been read, one answer after the other; shown when it is whole
    struct Picture {
        bool service = false;
        bool powerKnown = false;
        bool portable = true;
        QVariantMap battery;
        QVariantList batteries;
        QVariantList accessories;
        QVariantMap limit;
        QMap<QString, bool> limited;
        QVariantMap modes;
        QVariantMap settings;
        QString profile;
        int lowLevel = 10;
        QVariantMap can;
        QVariantList awake;
        bool operator==(const Picture &) const = default;
    };
    struct Round;
    void listen();
    void ask(const std::shared_ptr<Round> &round, const QDBusMessage &message, bool system, const std::function<void(const QDBusMessage &)> &then, int patience = PowerSettings::Patience);
    void finish(const Round &round);
    void readSettings(Picture &picture);
    void limitGone(int stop);

    QTimer m_later;
    std::weak_ptr<Round> m_round;
    bool m_again = false;
    // how many times in a row a battery gave no answer
    int m_silences = 0;
    bool m_ready = false;
    Picture m_now;
    PowerSettings::Computer m_computer;

    QString m_modeAsked;
    int m_modeTurn = 0; // (the last one asked for: the answers to those before it no longer matter)
    bool m_modeFailed = false;
    // for each column, what it did after its time before "never" was chosen: who hibernated goes back to that
    QHash<QString, int> m_then;

    bool m_limitAsked = false;
    int m_limitWaits = 0;
    bool m_limitRefused = false;
    bool m_limitFailed = false;
    // a limit just taken away, that PowerDevil goes on telling until it has read it again
    int m_goneStop = -1;
    QTimer m_gone;

    QString m_error;
};
