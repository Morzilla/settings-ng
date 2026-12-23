/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QList>
#include <QString>

class KConfig;

// Who can send notifications: the same ones that KDE's page lists (kcms/notifications/sourcesmodel.cpp)
struct Sender {
    QString id; // "app/desktop entry" or "service/notifyrc"
    QString name;
    QString icon;
    // its kinds of event can be chosen one by one: the name of its notifyrc
    QString events;
    bool system = false; // no app one opens
    bool other = false; // stands for those that do not say who they are
};

namespace Senders
{
inline const QString Other = QStringLiteral("app/@other");
// in the order of their names
QList<Sender> all(const KConfig &config);
}
