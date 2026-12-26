/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QList>
#include <QString>
#include <QStringList>

// What the page reads and writes of KWin's settings (kwinrc) and of everybody's (kdeglobals): KDE's own keys, one at a
// time. A thing to set is called by its name in Settings. (KWin's effects are apart: see effects.h)
namespace NgWindows
{
struct Settings {
    bool oneClick = false;
    bool top = true; // a window taken to the top edge fills the screen
    bool side = true; // to a side, it takes half of it
    QString titleClick; // "Maximize", "Minimize", "Nothing"... as KWin writes them
    QString focus; // "ClickToFocus", "FocusFollowsMouse"...
    bool raise = false; // with the focus that follows the pointer: the window comes to the front too
    QString placement; // "Centered", "Smart", "UnderMouse"...
    int atEdges = 0; // at the edges one goes to the next desktop: 0 never, 1 with a window in hand, 2 always
    bool overFull = false; // corners and edges work over a window that fills the whole screen too
    QString layout; // of Alt+Tab
    bool layoutShown = true;
    int minimized = 0; // 0 with the others, 1 left out, 2 only them
    int otherDesktops = 1; // 0 every desktop, 1 the one in use, 2 only the others
    double animations = 1;
    QStringList locked; // the things an administrator has fixed; "desktops" too
};
Settings read();

struct Entry {
    QString file;
    QString group;
    QString key;
    QString value;
    bool usual = false; // it is KDE's own default: better not written
};
// the entries that make "what" be so; empty: it is not one of ours
QList<Entry> entriesFor(const QString &what, const QString &value);

// a key of the user's own file, as it was and as it is
struct Step {
    QString file;
    QString group;
    QString key;
    bool was = false;
    QString before;
    bool is = false;
    QString after;
};
using Steps = QList<Step>;
// All or nothing. It tells who follows the files; KWin wants to be told apart (see KWinLink::reload)
bool write(const QList<Entry> &entries, Steps &done);
bool undo(const Steps &steps);
// it is still as it was written here
bool stands(const Step &step);

bool isLocked(const QString &file, const QString &group, const QString &key);
bool isLocked(const QList<Entry> &entries);
QString word(bool on);

// all the keys to press for one of KWin's actions, now: {{"Meta", "Tab"}, {"Alt", "Tab"}}. "usual" as kglobalshortcutsrc has it
QList<QStringList> shortcutsOf(const QString &action, const QString &usual);
}
