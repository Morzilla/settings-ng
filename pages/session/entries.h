/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include "shapes.h"

#include <QList>
#include <QString>
#include <QStringList>

// What starts by itself at login: the launchers in ~/.config/autostart and in the system's folders (/etc/xdg/autostart),
// where a file of the user's holds in place of the system's one with the same name. Who starts them is systemd, or Plasma
// itself: the rules are theirs.
namespace NgSession
{
struct Entry {
    QString id; // the name of the file, without ".desktop"
    QString path; // the file that holds
    QString base; // the system's, under the user's or alone; empty: the user has added it
    QString name;
    QString line;
    QString icon;
    QString exec; // as it would be without a wait
    QString app; // the app whose program it starts, as the menus know it ("org.kde.kate"); empty: none
    bool isApp = false; // it is that app, and not a command of its own for the same program
    QString flatpak;
    // why it does not start though it is on: "gone": the program is not there; "elsewhere": only in other desktops;
    // "nothing": it names no program; "permission": the script may not be run; "condition": a setting of its own says no;
    // "terminal": it needs one, and nobody opens it
    QString problem;
    QString detail; // the program, the desktops or the script it is about
    bool on = false;
    bool changed = false; // a system one whose file the user has changed (not only turned off)
    bool onlyOff = false; // a system one, and the user's file in its place does nothing but turn it off
    bool locked = false;
    bool script = false;
    bool waits = false; // a wait can be set
    int wait = 0;
    QString loss; // the desktop needs it: what is lost without it

    bool own() const
    {
        return base.isEmpty();
    }
};

QString folder();
// started by systemd (as Plasma does if it is not told otherwise), or by Plasma
bool withSystemd();

// The user's own first, then the system's; those of the system that would not start anyway are left out, and so are those
// that Plasma starts by other ways (X-systemd-skip): turning them off here does nothing
QList<Entry> entries();
// the names of the files in the folder, whatever is in them (Plasma does not open them a second time)
QStringList names();

// Scripts that run at other moments: before the desktop, when one leaves, and those in the folder of older versions
struct Scripts {
    int before = 0;
    int after = 0;
    int old = 0;
};
Scripts scripts();

// one file before and after a change
struct Step {
    QString path;
    Shape before;
    Shape after;
};
using Steps = QList<Step>;

// False: nothing has changed
bool turn(const Entry &entry, bool on, Steps &done);
bool setWait(const Entry &entry, int seconds, Steps &done);
bool remove(const Entry &entry, Steps &done);
// the system's own again
bool restore(const Entry &entry, Steps &done);
// (of a link, the file it leads to)
bool allow(const QString &script, Steps &done);
// the launcher of an app, copied as it is. "id": the name it got
bool addLauncher(const QString &launcher, QString &id, Steps &done);
bool addCommand(const QString &name, const QString &exec, const QString &script, QString &id, Steps &done);
// all of them, or none
bool undo(const Steps &steps);
// the file is as the change left it
bool stands(const Step &step);
}
