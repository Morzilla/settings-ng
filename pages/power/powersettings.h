/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <KConfigGroup>
#include <KSharedConfig>

#include <QDBusMessage>
#include <QObject>
#include <QVariantList>
#include <QVariantMap>

#include <functional>

// PowerDevil's settings (powerdevilrc) and its services, for the page "Power & battery" and for the guided path "Make the
// battery last longer": what is set, writing a few keys and nothing else, asking without waiting.
namespace PowerSettings
{
constexpr int Patience = 3000; // (milliseconds: a service that does not answer is one that cannot be read)

inline const QString Service = QStringLiteral("org.kde.Solid.PowerManagement");
inline const QString Path = QStringLiteral("/org/kde/Solid/PowerManagement");
inline const QString ModePath = QStringLiteral("/org/kde/Solid/PowerManagement/Actions/PowerProfile");
inline const QString ModeInterface = QStringLiteral("org.kde.Solid.PowerManagement.Actions.PowerProfile");

// asks and goes on; "then" is called with the answer, or with an error. A service that is not running is not started.
void ask(QObject *context, const QDBusMessage &message, bool system, const std::function<void(const QDBusMessage &)> &then, int patience = Patience);
QDBusMessage getAll(const QString &service, const QString &path, const QString &interface);
QVariantMap mapOf(const QDBusMessage &message);

// powerdevilrc as it is on the disk now
KSharedConfig::Ptr config();
// profile: "AC", "Battery" or "LowBattery"; name: "Display", "SuspendAndShutdown", "Performance"
KConfigGroup group(const KSharedConfig::Ptr &config, const QString &profile, const QString &name);

// what PowerDevil's defaults depend on
struct Computer {
    bool tablet = false;
    bool virtualMachine = false;
    bool canSuspend = false;
};

// what a computer that is left alone does (as PowerDevil's PowerButtonAction)
enum Action : int {
    Nothing = 0,
    Sleep = 1,
    Hibernate = 2,
    ShutDown = 8,
    LockScreen = 32,
    ScreenOff = 64,
};

// What holds in a profile, PowerDevil's defaults included: "off" and "sleep" (seconds; 0: never), "action" (what it does
// after that time), "lid", "lidAlways" (also with another screen connected), "mode" (the one it goes to by itself; empty:
// none), "locked" (the names of those that who manages the computer has fixed)
QVariantMap values(const KSharedConfig::Ptr &config, const QString &profile, const Computer &computer);

struct Entry {
    QString profile;
    QString group;
    QString key;
    QString value;
};
// what to write for one of the above; "value" is seconds or an action
QList<Entry> entriesFor(const QString &profile, const QString &what, int value, int action);

// Writes some keys of the user's file, all or none, and can put them back
class Writer
{
public:
    bool write(const QList<Entry> &entries);
    bool putBack();
    void forget();

private:
    struct Before {
        QString profile;
        QString group;
        QString key;
        QString value;
        bool own; // written in the user's own file, not only a default
    };
    QList<Before> m_before;
};

// what keeps the computer awake, from the policy agent's "ActiveInhibitions": name (the program's), icon, reason,
// screen (the screen stays on too); a program once
// (a program that is not in the menu: "org.kde.kdenlive" is "Kdenlive")
QString programName(const QString &id);
QVariantList inhibitions(const QVariant &active);
}
