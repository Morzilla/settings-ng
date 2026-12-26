/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QList>
#include <QString>

// The lists of windows that Alt+Tab can show, as they are installed
namespace NgWindows
{
struct Layout {
    QString id;
    QString name;
    QString file; // what draws it
};
// KDE's own first, from the plainest; then the others by name
QList<Layout> layouts();
// the one KWin shows if this is chosen: what is not installed becomes the usual one
QString shownLayout(const QString &chosen, const QList<Layout> &all);
}
