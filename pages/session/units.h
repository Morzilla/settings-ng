/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QList>
#include <QString>
#include <QStringList>

// The programs that are open, as the user's systemd knows them: each has a unit named for its app
// ("app-slack@autostart.service", "app-flatpak-org.telegram.desktop-1234.scope").
namespace NgSession
{
struct Unit {
    QString name;
    QString state; // "active", "failed"...

    bool operator==(const Unit &other) const = default;
};
// the parts of its name, without what systemd puts in place of some letters
QStringList partsOf(const QString &unit);
QString autostartUnit(const QString &id);
bool isOpen(const QList<Unit> &units, const QStringList &ids);
// what was started at login is still running
bool isRunning(const QList<Unit> &units, const QString &id);
// it was started at login and ended with an error
bool hasFailed(const QList<Unit> &units, const QString &id);
}
