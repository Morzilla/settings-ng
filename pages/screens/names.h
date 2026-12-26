/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QSize>
#include <QString>

// A screen in the words one would use for it: "Dell", 27 inches
namespace NgScreens
{
// the maker's name as it is on the box; empty: the screen does not say it
QString brandOf(const QString &vendor);
// across the corner, 0 when it is not told, or cannot be true
int inchesOf(const QSize &millimetres);
// the model without the maker's name in front
QString modelOf(const QString &model, const QString &vendor);

// "16:9"; empty: none that has a name
QString shapeOf(const QSize &size);

struct Plug {
    QString kind; // as it is written beside it: "HDMI", "DisplayPort"...
    int number = 0;
};
// of "HDMI-A-1", "DP-3"; no kind: it is not one that has a plug
Plug plugOf(const QString &name);
}
