/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <KQuickConfigModule>

#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include <memory>

#include "locksettings.h"
#include "powersettings.h"

class QDBusMessage;

// Settings NG's page for the screen lock: what kscreenlockerrc says, the keys, the picture, and what the power settings
// add to it. Opening it only reads. What is chosen is written at once, and who locks the screen is told as KDE's own page
// does.
class NgLock : public KQuickConfigModule
{
    Q_OBJECT
    // false until all have answered, or have not in time
    Q_PROPERTY(bool ready READ ready NOTIFY changed)
    // what locks the screen answers in this session
    Q_PROPERTY(bool service READ service NOTIFY changed)
    // who manages the computer lets one lock it by hand
    Q_PROPERTY(bool allowed READ allowed CONSTANT)
    // "after" (seconds; 0: never), "password", "grace" (seconds; -1: it never asks after it has locked by itself),
    // "resume", "start", "locked": see LockSettings::Values
    Q_PROPERTY(QVariantMap settings READ settings NOTIFY changed)
    // what comes of them, see LockSettings::outcome
    Q_PROPERTY(QVariantMap outcome READ outcome NOTIFY changed)
    // "known", "rests" (it goes to sleep by itself, or with the lid), "sleeps" (it can, also if asked to), "where" ("plugged" or "battery", if the
    // lock is not the same in the two), "elsewhere" (then: the outcome in the other one) and "whereOff" ("where" for when
    // the screen goes off)
    Q_PROPERTY(QVariantMap power READ power NOTIFY changed)
    // see LockFacts; "known": the shortcuts could be read
    Q_PROPERTY(QVariantMap keys READ keys NOTIFY changed)
    Q_PROPERTY(QVariantMap picture READ picture NOTIFY changed)
    // turned on, it goes into this session by itself
    Q_PROPERTY(bool entersAlone READ entersAlone NOTIFY changed)
    // the user has no password: none can be asked
    Q_PROPERTY(bool noPassword READ noPassword NOTIFY changed)
    // "" or "write" (not saved), "service" (saved, but who locks the screen did not take it)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    // asked to lock now, it did not
    Q_PROPERTY(bool lockFailed READ lockFailed NOTIFY changed)

public:
    NgLock(QObject *parent, const KPluginMetaData &data);

    bool ready() const;
    bool service() const;
    bool allowed() const;
    QVariantMap settings() const;
    QVariantMap outcome() const;
    QVariantMap power() const;
    QVariantMap keys() const;
    QVariantMap picture() const;
    bool entersAlone() const;
    bool noPassword() const;
    QString error() const;
    bool lockFailed() const;

    // what: see LockSettings::write
    Q_INVOKABLE void set(const QString &what, double value);
    Q_INVOKABLE void lockNow();
    // asks who locks the screen to read its settings again
    Q_INVOKABLE void tellAgain();
    // the one shown by "error"
    Q_INVOKABLE void dismissError();
    Q_INVOKABLE void dismissLockFailed();
    Q_INVOKABLE void openPage(const QString &pluginId);

public Q_SLOTS:
    void refresh();

Q_SIGNALS:
    void changed();

private Q_SLOTS:
    void later();

private:
    // what has been read, one answer after the other; shown when it is whole
    struct Picture {
        LockSettings::Values values;
        LockSettings::Power power;
        bool rests = false;
        QString where;
        QVariantMap elsewhere;
        QString whereOff;
        bool battery = false;
        bool service = false;
        QVariantMap keys;
        QVariantMap picture;
        bool entersAlone = false;
        bool noPassword = false;
    };
    // what the outcome is worked out from, besides the settings
    struct Facts {
        bool powerService = false;
        QString profile;
        bool lid = true; // (as long as nobody says that there is none)
        // (PowerDevil says so of both: a virtual machine, often)
        bool noSleep = false;
        bool noHibernation = false;
        PowerSettings::Computer computer;
    };
    struct Round;
    void listen();
    void finish(Round &round);
    static void readPower(Picture &picture, const Facts &facts);

    KSharedConfig::Ptr m_config;
    QTimer m_later;
    std::weak_ptr<Round> m_round;
    bool m_again = false;
    bool m_ready = false;
    Picture m_now;
    Facts m_facts;
    bool m_untold = false; // (written while nobody was there to be told)
    QVariantMap m_shown;
    // (each stays until it is mended or put away, whatever happens to the others)
    bool m_unsaved = false;
    bool m_stale = false;
    bool m_lockFailed = false;
};
