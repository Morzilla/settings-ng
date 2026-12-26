/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QList>
#include <QPoint>
#include <QRect>

// Where a screen can stand among the others: always beside one of them, never over one, never with a hole between
namespace NgScreens
{
// the pointer goes from one to the other: they share more than a corner (a dot is lost in rounding a size)
bool touch(const QRect &one, const QRect &other);
bool overlap(const QRect &one, const QRect &other);
// from any of them one reaches all the others, and none covers another
bool inOrder(const QList<QRect> &screens);

// the place nearest to the wanted one; closer than "snap" to a line of a neighbour (its top, its middle, its foot) it goes
// on it
QPoint landing(const QSize &size, const QPoint &wanted, const QList<QRect> &others, int snap);
// the next place on a line of the others, that way ("way": one step to the left, right, up or down); the same: there is none
QPoint next(const QRect &screen, const QList<QRect> &others, const QPoint &way);
// the same screens, put in order around the one that stays where it is ("still": its number)
QList<QRect> tidied(QList<QRect> screens, qsizetype still);
}
