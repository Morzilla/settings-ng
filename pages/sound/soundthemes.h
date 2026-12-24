/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QList>
#include <QString>

// The sounds that go with what happens on the desktop: kdeglobals, as KDE's page writes it, and the themes that are installed
namespace NgSounds
{
struct Theme {
    QString id;
    QString name;
    QString example; // the sound it asks to be heard by
};
// by name; the plain one all others fall back on is the last
QList<Theme> themes();

struct Rules {
    bool on = true;
    QString theme;
    bool onLocked = false;
    bool themeLocked = false;
};
Rules rules();
// (who follows the file is told. False: it is not there)
bool setOn(bool on);
bool setTheme(const QString &id);
}
