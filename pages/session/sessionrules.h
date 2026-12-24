/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QDateTime>
#include <QList>
#include <QString>
#include <QStringList>

#include <functional>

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
// Two read that list when one leaves: one looks for the launcher ("org.kde.kate.desktop"), the other for the program
// ("kate"). Both are written, and either is enough for the app to be in it
using ProgramOf = std::function<QString(const QString &app)>;
bool isNever(const QStringList &list, const QString &app, const ProgramOf &programOf);
QStringList withNever(QStringList list, const QString &app, const ProgramOf &programOf);
QStringList withoutNever(QStringList list, const QString &app, const ProgramOf &programOf);
// without the programs of the apps that are in it
QStringList appsIn(const QStringList &list, const ProgramOf &programOf);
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
