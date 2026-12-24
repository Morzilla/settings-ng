/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QString>
#include <QStringList>

#include <optional>

// The "Exec" line of a launcher: read as systemd reads it when it starts what is in ~/.config/autostart, and written so
// that it, Plasma and the other desktops take it for the same command.
namespace NgSession
{
// (the line without KConfig's escapes, as NgHistory::unescaped gives it)
QStringList wordsOf(const QString &exec);
// one word of a line, in quotes if it needs them. Nothing: it has a "$" or a "`", which systemd's generator spoils (it
// writes "\$", which its units do not know: the program would get the backslash too)
std::optional<QString> quoted(const QString &word);
// the line as one reads it: without the places for files (%U)
QString shown(const QString &exec);

struct Program {
    QString name; // as it is called: a path or a name to look for; empty: there is none
    QString flatpak; // the app it starts, if it is one from Flatpak
};
Program programOf(const QString &exec);
// "exec" starts what the launcher's own line starts, with nothing more said to it ("konsole -e ..." is not Konsole)
bool sameAs(const QString &exec, const QString &launcher);
// is there such a program here? (one from Flatpak is asked of its folders)
bool isThere(const Program &program);

// What a file would do if it were started
enum class Runs {
    Yes,
    NotAllowed, // it is a program or a script, without the permission to run
    WithShell, // a list of commands that does not say who reads them: "sh" does
    No,
};
Runs runs(const QString &path);

// it is told what its launcher says (its name, its icon, its file): Plasma puts them in, systemd leaves them out
bool saysOfItself(const QString &exec);
// The same command some seconds later. Nothing: it cannot be said in a line that all read alike
std::optional<QString> delayed(const QString &exec, int seconds);

// What one has typed, or the path of a script, as a line of a launcher
struct Typed {
    // "": all right; "empty"; "quotes": one is not closed; "missing": there is no such program; "dollar": see quoted();
    // "not": the file is not one that can be started; "permission": all right, once "file" may be run
    QString problem;
    QString exec;
    QString program; // for its name; for "missing", what was not found
    QString file; // the script, if it is one
    bool shell = false; // the shell makes sense of it: only its first word has been looked at
};
Typed fromTyped(const QString &command);

// the text of a value as KConfig writes it
QString escaped(const QString &text);
}
