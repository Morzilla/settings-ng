/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QList>
#include <QSize>
#include <QString>
#include <QStringList>

// The screens in the words one would use for them: "Philips 24 pollici", "Schermo da 16 pollici". What a screen says of
// itself is for machines ("Invalid Vendor Codename - RTK"), and is told only where nothing else sets two of them apart.
// (The page "Screens" has the same rules.)
namespace NgScreenNames
{
struct Screen {
    QString plug; // as KWin calls the output: "DP-2", "eDP-1"
    QString vendor;
    QString model;
    QSize millimetres;
    bool internal = false;
    bool operator==(const Screen &) const = default;
};

// the maker's name as it is on the box; empty: the screen does not say one that means anything
QString brandOf(const QString &vendor);
// across the corner, 0 when it is not told, or cannot be true
int inchesOf(const QSize &millimetres);
// "HDMI 1", "DisplayPort 2"; empty: it is not one that has a plug
QString plugOf(const QString &output);

// one name for each, no two alike
QStringList namesOf(const QList<Screen> &screens, bool italian);

// which of the screens PowerDevil's label is about ("Dell Inc. U2720Q", as KWin makes it from the maker, the model and
// sometimes the serial number); -1: none, or it could be more than one
qsizetype labelled(const QString &label, const QList<Screen> &screens);
}
