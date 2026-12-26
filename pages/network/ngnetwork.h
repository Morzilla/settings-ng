/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include "computerparts.h"

#include <KQuickConfigModule>

#include <NetworkManagerQt/Device>
#include <NetworkManagerQt/GenericTypes>
#include <NetworkManagerQt/VpnConnection>

#include <QDBusPendingCall>
#include <QElapsedTimer>
#include <QSet>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include <functional>

#include "nearby.h"

// Settings NG's network page: the state of the network as one picture, made anew at every change of NetworkManager's.
// Connecting to a new network, scanning and the hotspot are done by Plasma's own module, from QML; here is what it does
// not have: one row per network, why an attempt failed, and changing one thing of a saved network.
class NgNetwork : public KQuickConfigModule
{
    Q_OBJECT
    // what this computer has: a battery, a touchpad…
    Q_PROPERTY(ComputerParts *parts READ parts CONSTANT)
    // whether NetworkManager is there
    Q_PROPERTY(bool running READ running NOTIFY changed)
    // whether there is a Wi-Fi card, it is on, and a switch or key of the computer keeps it off
    Q_PROPERTY(bool wifiCard READ wifiCard NOTIFY changed)
    Q_PROPERTY(bool wifiOn READ wifiOn NOTIFY changed)
    Q_PROPERTY(bool wifiBlocked READ wifiBlocked NOTIFY changed)
    // "full", "none", "limited", "portal" (a page to sign in) or "unknown"
    Q_PROPERTY(QString internet READ internet NOTIFY changed)
    Q_PROPERTY(QString signInPage READ signInPage NOTIFY changed)
    // what one is connected to, or connecting to: name, kind, state, step, since, bars, facts…
    Q_PROPERTY(QVariantList links READ links NOTIFY changed)
    // the ports for a cable
    Q_PROPERTY(QVariantList ports READ ports NOTIFY changed)
    Q_PROPERTY(QVariantList vpns READ vpns NOTIFY changed)
    // can (a card is able), on, starting, name, path, busyWith (the network that keeps the card)
    Q_PROPERTY(QVariantMap hotspot READ hotspot NOTIFY changed)
    Q_PROPERTY(Nearby *nearby READ nearby CONSTANT)
    // the network that one asked for here and that is being tried
    Q_PROPERTY(QString trying READ trying NOTIFY tryingChanged)

public:
    NgNetwork(QObject *parent, const KPluginMetaData &data);
    ~NgNetwork() override;

    bool running() const;
    bool wifiCard() const;
    bool wifiOn() const;
    bool wifiBlocked() const;
    QString internet() const;
    QString signInPage() const;
    QVariantList links() const;
    QVariantList ports() const;
    QVariantList vpns() const;
    QVariantMap hotspot() const;
    Nearby *nearby();
    QString trying() const;

    // follows the attempt that Plasma's module is about to make with a new network, and says how it ends: joined() or
    // joinFailed()
    Q_INVOKABLE void follow(const QString &name, const QString &device);
    // the same for a saved one, tried from here; with a new password, if there is one: it stays only if it is right
    Q_INVOKABLE void joinSaved(const QString &name, const QString &connection, const QString &device, const QString &accessPoint, const QString &password = {});
    Q_INVOKABLE void giveUp();

    // "autoconnect" or "metered" of a saved network, leaving the rest and the passwords as they are
    Q_INVOKABLE void setOption(const QString &connection, const QString &option, bool on);
    Q_INVOKABLE void connectPort(const QString &device);
    Q_INVOKABLE void disconnectLink(const QString &active);
    Q_INVOKABLE void vpnAsked(const QString &uuid);
    Q_INVOKABLE void checkInternet();
    Q_INVOKABLE void copy(const QString &text);
    // a password: it does not stay in the clipboard's history
    Q_INVOKABLE void copySecret(const QString &text);
    Q_INVOKABLE void openPage(const QString &pluginId, const QString &uuid = {});
    ComputerParts *parts() const;

Q_SIGNALS:
    void changed();
    void tryingChanged();
    void joined(const QString &name);
    // reason: "password", "timeout", "address", "gone", "start" or "other"
    void joinFailed(const QString &name, const QString &reason);
    // something of a failed or cancelled attempt is still there: NetworkManager did not let it be taken away
    void notUndone(const QString &name);
    // the old password of a failed or cancelled attempt could not be read, and so not put back
    void notPutBack(const QString &name);
    void optionFailed();
    // NetworkManager did not let a port be connected (its device) or something be turned off (its active connection)
    void refused(const QString &what);

private Q_SLOTS:
    void later();
    void savedAdded(const QString &path);
    void deviceState(NetworkManager::Device::State now, NetworkManager::Device::State before, NetworkManager::Device::StateChangeReason reason);
    void vpnState(NetworkManager::VpnConnection::State state, NetworkManager::VpnConnection::StateChangeReason reason);

private:
    // changes the settings, given the secrets of before if they were asked for; false: leave them as they are
    using Change = std::function<bool(NMVariantMapMap &, const QVariantMap &)>;
    // what a change does to the password
    enum class Secrets { Kept, Replaced, PutBack };

    void read();
    void readWifi();
    void listen();
    struct Attempt {
        quint64 id = 0; // (the name alone does not tell an attempt from the next)
        QString name{};
        QString device{};
        bool isNew = false;
        bool begun = false; // (NetworkManager has started on it)
        bool newPassword = false; // (of a known network)
        bool asked = false; // (NetworkManager has been asked to connect to it)
        QString connection{};
        QString uuid{};
        QString active{};
        QVariantMap previous{}; // (its password of before)
        QStringList tries{}; // (and those written in its place)
        int awaited = 0; // (new connections that Plasma's module has asked for and that have not appeared yet)
        QElapsedTimer since{}; // (when it was given up)
    };
    void begin(Attempt attempt);
    bool isAttempt(const NetworkManager::Device *device);
    void activate(const QString &accessPoint);
    void endAttempt(const QString &reason);
    void undo(const Attempt &attempt, bool remove);
    void forget(const QString &connection, const QString &name);
    void leave(const QString &active, const QString &name);
    void putBack(const QString &connection, const QString &name);
    void tidyLeftovers();
    // the page goes: what is to be put back, or may be, is left to Unproven
    void handOver();
    // reads the saved connection, changes it and writes it back; done(false) if it could not
    void amend(const QString &connection, const Change &change, Secrets secrets, const std::function<void(bool)> &done);
    void amendNow(const QString &connection, const Change &change, Secrets secrets, const std::function<void(bool)> &done);
    void whenAnswered(const QDBusPendingCall &call, const std::function<void(const QDBusPendingCall &)> &then);
    void whenRefused(const QDBusPendingCall &call, const std::function<void()> &then);

    Nearby m_nearby;
    QTimer m_later;
    QTimer m_patience;
    QTimer m_vpnPatience;
    Attempt m_attempt;
    quint64 m_attempts = 0;
    QList<Attempt> m_dropped; // (given up before their connection had appeared)
    QHash<QString, Attempt> m_leftovers; // (by uuid; NetworkManager went away in the middle of them)
    QHash<QString, Attempt> m_previous; // (by connection: whose password is to be put back, unless the new one proves right)
    QSet<QString> m_unread; // (by uuid: whose saved password is not proved, and the one before could not be read)
    bool m_leaving = false;
    QSet<QString> m_removed; // (the connections of failed attempts, that NetworkManager takes a moment to delete)
    QHash<QString, QList<std::function<void()>>> m_amends; // (by connection; the first is being done)
    bool m_running = false;
    bool m_wifiCard = false;
    QVariantList m_links;
    QVariantList m_ports;
    QVariantList m_vpns;
    QVariantMap m_hotspot;
    QVariantList m_shown; // (the rest of the picture, to see whether it changed)
    QHash<QString, qint64> m_since; // (when each connection being made was first seen)
    QHash<QString, QString> m_vpnErrors; // (by uuid)
    QString m_vpnAsked;
};
