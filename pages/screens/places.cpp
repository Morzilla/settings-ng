/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "places.h"

#include <algorithm>
#include <cstdlib>
#include <limits>

namespace NgScreens
{
namespace
{
int right(const QRect &rect)
{
    return rect.x() + rect.width();
}

int foot(const QRect &rect)
{
    return rect.y() + rect.height();
}

struct Shared {
    int across;
    int down;
};

Shared shared(const QRect &one, const QRect &other)
{
    return {std::min(right(one), right(other)) - std::max(one.x(), other.x()), std::min(foot(one), foot(other)) - std::max(one.y(), other.y())};
}

bool isFree(const QRect &place, const QList<QRect> &others)
{
    return std::none_of(others.cbegin(), others.cend(), [&place](const QRect &other) {
        return overlap(place, other);
    });
}

bool isBeside(const QRect &place, const QList<QRect> &others)
{
    return std::any_of(others.cbegin(), others.cend(), [&place](const QRect &other) {
        return touch(place, other);
    });
}

// along the side of a neighbour: from where to where, and the lines to stop at
struct Side {
    bool upright; // the side is a vertical one: what changes along it is y
    int across; // the other coordinate
    int from;
    int to;
    QList<int> lines;
};

QList<Side> sidesOf(const QRect &other, const QSize &size, const QList<QRect> &all)
{
    // (as much of the side in common as the pointer needs to find the way)
    const int narrow = std::max(1, std::min(size.height(), other.height()) / 8);
    const int low = std::max(1, std::min(size.width(), other.width()) / 8);
    Side upright{true, 0, other.y() - size.height() + narrow, foot(other) - narrow, {}};
    Side level{false, 0, other.x() - size.width() + low, right(other) - low, {}};
    upright.lines = {other.y(), other.y() + (other.height() - size.height()) / 2, foot(other) - size.height()};
    level.lines = {other.x(), other.x() + (other.width() - size.width()) / 2, right(other) - size.width()};
    // (and up against a third one)
    for (const QRect &third : all) {
        if (third != other) {
            upright.lines << foot(third) << third.y() - size.height();
            level.lines << right(third) << third.x() - size.width();
        }
    }
    QList<Side> sides{upright, upright, level, level};
    sides[0].across = right(other);
    sides[1].across = other.x() - size.width();
    sides[2].across = foot(other);
    sides[3].across = other.y() - size.height();
    return sides;
}

QPoint onSide(const Side &side, int along)
{
    return side.upright ? QPoint(side.across, along) : QPoint(along, side.across);
}
}

bool touch(const QRect &one, const QRect &other)
{
    const auto [across, down] = shared(one, other);
    return across >= -1 && down >= -1 && (across > 1 || down > 1);
}

bool overlap(const QRect &one, const QRect &other)
{
    const auto [across, down] = shared(one, other);
    return across > 1 && down > 1;
}

bool inOrder(const QList<QRect> &screens)
{
    if (screens.isEmpty()) {
        return true;
    }
    QList<QRect> left = screens;
    QList<QRect> reached{left.takeFirst()};
    for (qsizetype i = 0; i < reached.size(); ++i) {
        for (auto it = left.begin(); it != left.end();) {
            if (overlap(reached.at(i), *it)) {
                return false;
            }
            if (touch(reached.at(i), *it)) {
                reached.append(*it);
                it = left.erase(it);
            } else {
                ++it;
            }
        }
    }
    // (those that were reached by another way)
    for (qsizetype i = 0; i < screens.size(); ++i) {
        for (qsizetype j = i + 1; j < screens.size(); ++j) {
            if (overlap(screens.at(i), screens.at(j))) {
                return false;
            }
        }
    }
    return left.isEmpty();
}

QPoint landing(const QSize &size, const QPoint &wanted, const QList<QRect> &others, int snap)
{
    if (others.isEmpty()) {
        return wanted;
    }
    QPoint best = wanted;
    qint64 shortest = std::numeric_limits<qint64>::max();
    for (const QRect &other : others) {
        const auto sides = sidesOf(other, size, others);
        for (const Side &side : sides) {
            const int asked = std::clamp(side.upright ? wanted.y() : wanted.x(), side.from, side.to);
            QList<int> tries{asked};
            int near = snap + 1;
            for (const int line : side.lines) {
                if (line < side.from || line > side.to) {
                    continue;
                }
                if (std::abs(line - asked) < near) {
                    near = std::abs(line - asked);
                    tries[0] = line;
                }
                tries.append(line);
            }
            for (const int along : std::as_const(tries)) {
                const QPoint place = onSide(side, along);
                if (!isFree(QRect(place, size), others)) {
                    continue;
                }
                // (on the line it was drawn to, it is no farther than where it was let go)
                const QPoint away = onSide(side, along == tries.constFirst() ? asked : along) - wanted;
                const qint64 distance = qint64(away.x()) * away.x() + qint64(away.y()) * away.y();
                if (distance < shortest) {
                    shortest = distance;
                    best = place;
                }
            }
        }
    }
    return best;
}

QPoint next(const QRect &screen, const QList<QRect> &others, const QPoint &way)
{
    QPoint best = screen.topLeft();
    qint64 cheapest = std::numeric_limits<qint64>::max();
    for (const QRect &other : others) {
        const auto sides = sidesOf(other, screen.size(), others);
        for (const Side &side : sides) {
            for (const int line : side.lines) {
                const QPoint place = onSide(side, line);
                const QPoint step = place - screen.topLeft();
                const int along = step.x() * way.x() + step.y() * way.y();
                const int aside = std::abs(way.x() ? step.y() : step.x());
                const QRect there(place, screen.size());
                if (line < side.from || line > side.to || along <= 1 || !isFree(there, others)) {
                    continue;
                }
                // (asked to go left it goes to the left of the other, and not above it because that is nearer)
                const qint64 cost = along + qint64(aside) * 4;
                if (cost < cheapest) {
                    cheapest = cost;
                    best = place;
                }
            }
        }
    }
    return best;
}

QList<QRect> tidied(QList<QRect> screens, qsizetype still)
{
    if (inOrder(screens)) {
        return screens;
    }
    still = std::clamp<qsizetype>(still, 0, screens.size() - 1);
    QList<QRect> placed{screens.at(still)};
    QList<qsizetype> left;
    for (qsizetype i = 0; i < screens.size(); ++i) {
        if (i != still) {
            left.append(i);
        }
    }
    const auto distance = [&](qsizetype i) {
        const QPoint away = screens.at(i).center() - screens.at(still).center();
        return qint64(away.x()) * away.x() + qint64(away.y()) * away.y();
    };
    std::stable_sort(left.begin(), left.end(), [&](qsizetype a, qsizetype b) {
        return distance(a) < distance(b);
    });
    while (!left.isEmpty()) {
        // first those that are well where they are
        const auto well = std::find_if(left.cbegin(), left.cend(), [&](qsizetype i) {
            return isFree(screens.at(i), placed) && isBeside(screens.at(i), placed);
        });
        const qsizetype i = well != left.cend() ? *well : left.constFirst();
        if (well == left.cend()) {
            screens[i].moveTopLeft(landing(screens.at(i).size(), screens.at(i).topLeft(), placed, 0));
        }
        placed.append(screens.at(i));
        left.removeOne(i);
    }
    return screens;
}
}
