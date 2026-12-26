/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include "computerparts.h"

#include <KQuickConfigModule>

#include <QDBusConnection>
#include <QDBusError>
#include <QDBusMessage>
#include <QHash>
#include <QMap>
#include <QSet>
#include <QTimer>
#include <QVariantMap>

#include <functional>

#include "devices.h"
#include "pairingagent.h"

// Settings NG's Bluetooth page: what BlueZ says on D-Bus, as one picture made anew at every change, and what one can ask
// of it. The calls are made here, and not through BluezQt's QML module, to wait as long as pairing takes, to know why it
// failed, and because the agent that answers for a pairing must be on the connection that began it.
class NgBluetooth : public KQuickConfigModule
{
    Q_OBJECT
    // what this computer has: a battery, a touchpad…
    Q_PROPERTY(ComputerParts *parts READ parts CONSTANT)
    // whether it is known how things are, and whether BlueZ is there
    Q_PROPERTY(bool ready READ ready NOTIFY changed)
    Q_PROPERTY(bool running READ running NOTIFY changed)
    // what is being waited for: BlueZ's first "answer", its "start", its answer after it has let one down ("silent"), or ""
    Q_PROPERTY(QString waiting READ waiting NOTIFY changed)
    Q_PROPERTY(int adapters READ adapters NOTIFY changed)
    Q_PROPERTY(bool on READ on NOTIFY changed)
    // kept off by a switch or a key of the computer
    Q_PROPERTY(bool blocked READ blocked NOTIFY changed)
    // "on" or "off" while it is being turned; turnFailed: the one that it did not come to
    Q_PROPERTY(QString turning READ turning NOTIFY turningChanged)
    Q_PROPERTY(QString turnFailed READ turnFailed NOTIFY turningChanged)
    // this computer, as the others see it; visibleUntil: in milliseconds, 0 if it is not known
    Q_PROPERTY(QString computerName READ computerName NOTIFY changed)
    Q_PROPERTY(bool visible READ visible NOTIFY changed)
    Q_PROPERTY(double visibleUntil READ visibleUntil NOTIFY changed)
    // the devices known to this computer; the ones near that are not
    Q_PROPERTY(Devices *known READ known CONSTANT)
    Q_PROPERTY(Devices *nearby READ nearby CONSTANT)
    Q_PROPERTY(int connectedCount READ connectedCount NOTIFY changed)
    // the known ones of this moment, also while their list is held: path, and whether it is connected
    Q_PROPERTY(QVariantMap knownNow READ knownNow NOTIFY changed)
    // near, but without a name
    Q_PROPERTY(int nameless READ nameless NOTIFY changed)
    Q_PROPERTY(bool showNameless READ showNameless WRITE setShowNameless NOTIFY changed)
    // the names of the mice and keyboards connected by Bluetooth
    Q_PROPERTY(QStringList inputsInUse READ inputsInUse NOTIFY changed)
    Q_PROPERTY(bool searching READ searching NOTIFY searchingChanged)
    // how the last search ended: "" (not yet), "done", "failed"
    Q_PROPERTY(QString searchEnd READ searchEnd NOTIFY searchingChanged)
    // path, name, stage ("begin", "connect", or a question of the agent's), code, entered; empty: no pairing
    Q_PROPERTY(QVariantMap pairing READ pairing NOTIFY pairingChanged)
    // the one just paired, that stays among the near ones too until one has read it: path, outcome ("", "half" or
    // "later", as in paired()); empty: none
    Q_PROPERTY(QVariantMap added READ added NOTIFY changed)

public:
    NgBluetooth(QObject *parent, const KPluginMetaData &data);
    ~NgBluetooth() override;

    bool ready() const;
    bool running() const;
    QString waiting() const;
    int adapters() const;
    bool on() const;
    bool blocked() const;
    QString turning() const;
    QString turnFailed() const;
    QString computerName() const;
    bool visible() const;
    double visibleUntil() const;
    Devices *known();
    Devices *nearby();
    int connectedCount() const;
    QVariantMap knownNow() const;
    int nameless() const;
    bool showNameless() const;
    void setShowNameless(bool show);
    QStringList inputsInUse() const;
    bool searching() const;
    QString searchEnd() const;
    QVariantMap pairing() const;
    QVariantMap added() const;

    // reads the computer's switch again (nothing says when it moves)
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void startService();
    Q_INVOKABLE void turn(bool on);
    Q_INVOKABLE void search();
    Q_INVOKABLE void stopSearch();
    Q_INVOKABLE void connectDevice(const QString &path);
    // also the way out of an attempt to connect
    Q_INVOKABLE void disconnectDevice(const QString &path);
    Q_INVOKABLE void clearFailure(const QString &path);
    Q_INVOKABLE void setTrusted(const QString &path, bool trusted);
    // an empty name: the one the device gives itself
    Q_INVOKABLE void rename(const QString &path, const QString &name);
    Q_INVOKABLE void forget(const QString &path);
    Q_INVOKABLE void pair(const QString &path);
    // to the question of the pairing
    Q_INVOKABLE void answer(bool yes);
    Q_INVOKABLE void answerCode(const QString &code);
    // (paired already: it stays one of the known devices, not connected)
    Q_INVOKABLE void cancelPairing();
    Q_INVOKABLE void clearAdded();
    // the page is no longer looked at: what it was doing ends, what it was telling is old
    Q_INVOKABLE void leave();
    Q_INVOKABLE void setComputerName(const QString &name);
    Q_INVOKABLE void setVisible(bool visible);
    Q_INVOKABLE void openWizard();
    Q_INVOKABLE void openPage(const QString &pluginId);
    Q_INVOKABLE void copy(const QString &text);
    ComputerParts *parts() const;

Q_SIGNALS:
    void changed();
    void turningChanged();
    void searchingChanged();
    void pairingChanged();
    // failure: "" (paired and, if it is a thing to connect, connected), "half" (paired, not connected: its row says why),
    // "later" (paired, one did not want to wait for it to connect), "unpaired" (no, and there was no code in it), or one of BluetoothDevice::reasonOf's
    void paired(const QString &path, const QString &name, const QString &failure);
    // what BlueZ did not let one change: "trusted", "name", "forget", "computer", "visible", "service"
    void refused(const QString &what);

private Q_SLOTS:
    void interfacesAdded(const QDBusMessage &message);
    void interfacesRemoved(const QDBusMessage &message);
    void propertiesChanged(const QDBusMessage &message);

private:
    using Interfaces = QMap<QString, QVariantMap>;
    using Done = std::function<void(const QDBusError &error)>;

    void read();
    void lost();
    void later();
    void picture();
    void chooseAdapter();
    QStringList adaptersOn() const;
    QStringList adaptersToTurn() const;
    QVariant value(const QString &path, QLatin1StringView interface, QLatin1StringView property) const;
    QString nameOf(const QString &path) const;
    void call(const QString &path, QLatin1StringView interface, const QString &method, const QVariantList &arguments, int timeout, const Done &done = {});
    void set(const QString &path, QLatin1StringView interface, const QString &property, const QVariant &value, const Done &done = {});
    void power(int tries);
    void endSearch(const QString &how);
    void setPairing(const QString &stage, const QString &code = {}, int entered = 0);
    void joinPaired(const QString &path);
    void endPairing(const QString &failure);

    Devices m_known;
    Devices m_nearby;
    PairingAgent m_agent;
    QTimer m_later;
    QTimer m_turnPatience;
    QTimer m_searchTime;
    QMap<QString, Interfaces> m_objects; // (by path, as BlueZ gives them)
    bool m_ready = false;
    bool m_running = false;
    bool m_silent = false; // (on the bus, but it does not answer)
    bool m_starting = false;
    int m_reading = 0;
    QString m_main; // (the adapter shown)
    QStringList m_wereOn; // (the adapters that were on when all were turned off: the ones to turn on again)
    bool m_on = false;
    bool m_blocked = false;
    int m_adapters = 0;
    int m_connected = 0;
    QVariantMap m_knownNow;
    int m_nameless = 0;
    bool m_showNameless = false;
    QStringList m_inputs;
    QString m_turning;
    QString m_turnFailed;
    bool m_visible = false;
    double m_visibleUntil = 0;
    bool m_searching = false;
    bool m_searched = false; // (what is near is shown once one has asked for it)
    QString m_searchAdapter;
    QString m_searchEnd;
    QStringList m_arrivals; // (the order in which the ones near were heard)
    struct Attempt {
        int number = 0;
        QString action;
    };
    QHash<QString, Attempt> m_attempts;
    QHash<QString, QString> m_failures;
    int m_number = 0;
    QVariantMap m_pairing;
    int m_pairNumber = 0;
    bool m_codeAsked = false; // (in this pairing there was a code to compare or to write)
    QVariantMap m_added;
    QSet<QString> m_tried; // (one tried to pair them here: connected or not, they are not yet known)
};
