/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include "ngcategories.h"

#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QVariantMap>

#include <functional>

class QDBusConnection;
class QDBusMessage;

// What this computer has, among the things a page or a name may speak of: a battery of its own, a touchpad, a screen to be
// touched, a Wi-Fi card, Bluetooth. A desktop computer is not told of a battery it does not have; and a thing plugged in
// later is spoken of from then on.
//
// The first answer is read at once from the kernel and udev, so that no name changes under the eyes; then who knows each
// thing (UPower, KWin, NetworkManager, BlueZ) is asked, from the first time somebody wants to know, and followed. What
// nobody can say is taken to be there: nothing is hidden by mistake.
class ComputerParts : public QObject
{
    Q_OBJECT
    // the computer's own: not a mouse's, nor that of a UPS
    Q_PROPERTY(bool battery READ battery NOTIFY changed)
    Q_PROPERTY(bool touchpad READ touchpad NOTIFY changed)
    Q_PROPERTY(bool touchscreen READ touchscreen NOTIFY changed)
    // (also turned off)
    Q_PROPERTY(bool wifi READ wifi NOTIFY changed)
    Q_PROPERTY(bool bluetooth READ bluetooth NOTIFY changed)

public:
    // root: the folder that holds "sys" and "run" ("" for this computer)
    explicit ComputerParts(const QString &root = QString(), QObject *parent = nullptr);
    // the one of this program (or of this page: each has its own)
    static ComputerParts *self();

    bool battery() const;
    bool touchpad() const;
    bool touchscreen() const;
    bool wifi() const;
    bool bluetooth() const;
    NgCategories::Has has() const;

    struct Pointers {
        bool touchpad = true;
        bool touchscreen = true;
        bool operator==(const Pointers &) const = default;
    };
    // as the kernel and udev list them
    static bool batteryIn(const QString &root);
    static Pointers pointersIn(const QString &root);
    static bool wifiIn(const QString &root);
    static bool bluetoothIn(const QString &root);
    // one of UPower's devices, by its properties
    static bool isOwnBattery(const QVariantMap &device);
    // KWin's devices, by their properties
    static Pointers pointersOf(const QList<QVariantMap> &devices);

Q_SIGNALS:
    void changed();

private Q_SLOTS:
    void later();
    // (UPower tells of every per cent: only what makes it a battery of this computer, or not, counts)
    void batteryNews(const QString &interface, const QVariantMap &changed, const QStringList &unsaid);
    // (BlueZ tells of every device it hears: only an adapter counts)
    void bluetoothNews(const QDBusMessage &message);
    // (NetworkManager tells of every step of a connection: only a device it takes or leaves counts)
    void networkNews(uint now, uint before);

private:
    enum Part {
        Battery = 1,
        Pointing = 2,
        Wifi = 4,
        Bluetooth = 8,
    };
    // from now on it is asked and followed
    void follow(Part part) const;
    void askAgain();
    void askBattery();
    void askPointers();
    void askWifi();
    void askBluetooth();
    void ask(const QDBusConnection &bus, const QDBusMessage &message, const std::function<void(const QDBusMessage &)> &then);
    // the properties of each of them; then: once they have all answered, those that did, and whether one gave no answer (it is
    // there, and nobody knows what it is)
    void askEach(const QDBusConnection &bus, const QString &service, const QStringList &paths, const QString &interface, const std::function<void(const QList<QVariantMap> &, bool)> &then);
    template<typename T>
    void take(T &mine, const T &now);

    const QString m_root;
    QTimer m_soon;
    mutable int m_followed = 0;
    QHash<int, int> m_turns; // (by part: an answer to an older question is not listened to)
    bool m_battery = true;
    Pointers m_pointers;
    bool m_wifi = true;
    bool m_bluetooth = true;
};
