/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <KConfig>

#include <QString>
#include <QStringList>
#include <QVariantMap>

// What is set now on some of KDE's pages, read from the files they write: for the pages the home keeps at hand. Empty where
// it is not known: nothing is guessed.
namespace PageValues
{
// "font": "name" and "size" (points)
QVariantMap font();
// "shortcuts": "count", those that are not what their program had proposed
QVariantMap shortcuts(const KConfig &config);
// "browser": "name", the app that opens web addresses. The lists of the associations, those that decide first; the folders
// of the launchers
QVariantMap browser(const QStringList &lists, const QStringList &folders);
QVariantMap browser();
// "theme": "name"
QVariantMap icons();
QVariantMap colours();
}
