/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QDateTime>
#include <QList>
#include <QString>
#include <QStringList>

// What opens again at login and what is asked before leaving: ksmserverrc, as KDE's page writes it. On Wayland Plasma
// writes down which apps have a window open when one leaves (or when one saves the session), and starts them at login.
namespace NgSession
{
struct Rules {
    // "previous", "saved", "empty"
    QString mode;
    bool ask = true;
    QStringList never; // as they are written: "org.kde.konsole.desktop"
    bool modeLocked = false;
    bool askLocked = false;
    bool neverLocked = false;
};
Rules rules();

// a key of the user's own file, as it was and as it is
struct KeyStep {
    QString key;
    bool was = false;
    QString before;
    QString after;
};
// (all three tell who follows the file. False: it is not there)
bool setMode(const QString &mode, KeyStep &done);
bool setAsk(bool ask, KeyStep &done);
bool setNever(const QStringList &apps, KeyStep &done);
bool undo(const KeyStep &step);
bool stands(const KeyStep &step);

// what Plasma wrote down to open again: launchers. (It writes it when one leaves, or when one saves: the same list)
struct Saved {
    QStringList apps;
    QDateTime when;
};
Saved saved();
QString savedFile();
}
