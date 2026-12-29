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
// The home, its guided path and the page "Screens" all ask here, so that a screen has the same name everywhere.
namespace NgScreenNames
{
struct Screen {
    QString plug = {}; // as KWin calls the output: "DP-2", "eDP-1"
    QString vendor = {};
    QString model = {};
    QSize millimetres = {};
    bool internal = false;
    bool operator==(const Screen &) const = default;
};

// the maker's name as it is on the box; empty: the screen does not say one that means anything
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
Plug plugOf(const QString &output);

struct Name {
    QString plain; // "Philips 24 pollici"
    QString apart; // what tells it from another with that name: "DisplayPort 2"; empty: there is no other
    QString whole() const;
};
// one name for each, no two alike
QList<Name> partsOf(const QList<Screen> &screens, bool italian);
QStringList namesOf(const QList<Screen> &screens, bool italian);

// which of the screens PowerDevil's label is about ("Dell Inc. U2720Q", as KWin makes it from the maker, the model and
// sometimes the serial number); -1: none, or it could be more than one
qsizetype labelled(const QString &label, const QList<Screen> &screens);
}
