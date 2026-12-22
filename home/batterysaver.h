/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <KSharedConfig>

#include <QDBusMessage>
#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include <functional>

// The guided path "Make the battery last longer": what is using it, and what KDE does when the computer runs on
// battery (PowerDevil's own settings, the "Battery" ones), with an undo. PowerDevil does not put the profile and the
// brightness back when it is plugged in again, unless they are set for that too: the page says so.
class BatterySaver : public QObject
{
    Q_OBJECT
    // false until UPower has answered, or has not in time
    Q_PROPERTY(bool ready READ ready NOTIFY changed)
    Q_PROPERTY(bool hasBattery READ hasBattery NOTIFY changed)
    // what is known now; what is not known is not in the map: "percent", "onBattery", "watts", "seconds" (left)
    Q_PROPERTY(QVariantMap facts READ facts NOTIFY changed)
    // the programs that keep the processor busy: name, icon, share (of the whole processor, 0-1), the busiest first
    Q_PROPERTY(QVariantList programs READ programs NOTIFY programsChanged)
    // whether they have been watched long enough to say so
    Q_PROPERTY(bool programsKnown READ programsKnown NOTIFY programsChanged)
    // the programs that keep the screen from dimming and the computer from sleeping
    Q_PROPERTY(QStringList awake READ awake NOTIFY changed)
    // KDE's power service answers; without it the settings can be written but nobody applies them
    Q_PROPERTY(bool service READ service NOTIFY changed)
    // the profiles this computer has ("power-saver", "balanced", "performance"), and the one in use
    Q_PROPERTY(QStringList profiles READ profiles NOTIFY changed)
    Q_PROPERTY(QString currentProfile READ currentProfile NOTIFY changed)
    // the brightness of the computer's own screen now, in per cent; -1: there is none that can be changed
    Q_PROPERTY(int brightness READ brightness NOTIFY changed)
    // what is set for when it runs on battery: "profile" (empty: none), "brightness" (-1: none), "dim" and "off"
    // (seconds; 0: never), "locked" (by who manages the computer); and for when it is plugged in "pluggedProfile" and
    // "pluggedBrightness", only to say what happens then
    Q_PROPERTY(QVariantMap settings READ settings NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY changed)
    // "" or "write" (the settings could not be written) or "service" (written, but the power service did not answer)
    Q_PROPERTY(QString error READ error NOTIFY changed)

public:
    explicit BatterySaver(QObject *parent = nullptr);

    bool ready() const;
    bool hasBattery() const;
    QVariantMap facts() const;
    QVariantList programs() const;
    bool programsKnown() const;
    QStringList awake() const;
    bool service() const;
    QStringList profiles() const;
    QString currentProfile() const;
    int brightness() const;
    QVariantMap settings() const;
    bool busy() const;
    bool canUndo() const;
    QString error() const;

    // the page is open: everything is read, and again every few seconds
    Q_INVOKABLE void start();
    Q_INVOKABLE void stop();
    // sets what is in the map and nothing else (the names are those of "settings")
    Q_INVOKABLE void apply(const QVariantMap &wanted);
    Q_INVOKABLE void undo();

    // the program a systemd unit of the session belongs to ("app-org.kde.kate-1234.scope": "org.kde.kate")
    static QString programOf(const QString &unit);
    // the processor's time used by each program so far, in microseconds
    static QHash<QString, quint64> processorTimes(const QString &folder);
    static QString sessionFolder();

Q_SIGNALS:
    void changed();
    void programsChanged();

private:
    void read();
    void readPrograms();
    void ask(const QDBusMessage &message, bool system, const std::function<void(const QDBusMessage &)> &then);
    void readScreen();
    void setBusy(bool busy);
    void putBackNow(const QString &profile, int brightness);

    struct Entry {
        QString group;
        QString key;
        QString before;
        bool own; // written in the user's own file, not only a default
    };
    bool write(const QList<std::pair<std::pair<QString, QString>, QString>> &entries);
    bool putBack(const KSharedConfig::Ptr &config);
    void tellService(const std::function<void()> &then);

    QTimer m_timer;
    bool m_ready = false;
    bool m_hasBattery = false;
    QVariantMap m_facts;
    QStringList m_awake;
    bool m_service = false;
    QStringList m_profiles;
    QString m_currentProfile;
    QString m_display;
    int m_brightnessNow = -1;
    int m_brightnessMost = 0;

    QHash<QString, quint64> m_times;
    QElapsedTimer m_sinceTimes;
    QVariantList m_programs;
    bool m_programsKnown = false;

    QList<Entry> m_before;
    QVariantMap m_applied;
    QString m_profileBefore;
    int m_brightnessBefore = -1; // (in the screen's own steps)
    bool m_canUndo = false;
    bool m_busy = false;
    QString m_error;
};
