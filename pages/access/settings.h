/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QList>
#include <QString>
#include <QStringList>

// What the page "Accessibility" reads and writes: KDE's own keys in kwinrc, kaccessrc and kdeglobals, as KDE's page has
// them. A thing to turn on is called "zoom", "lens", "invert", "colours", "shake", "flash", "sticky", "slow", "bounce" or
// "mouse"; "reader" is not in a file (see reader.h).
namespace NgAccess
{
struct Settings {
    bool zoom = true; // its keys work: not that the screen is enlarged now
    bool lens = false;
    bool invert = false;
    bool colours = false;
    int kind = 0; // of the colour correction, as KWin counts them
    double strength = 1;
    bool shake = true;
    bool flash = false;
    bool sticky = false;
    bool holds = true; // of the sticky keys: one pressed twice stays held ("holds" among the locked ones)
    bool slow = false;
    int slowDelay = 500;
    bool bounce = false;
    int bounceDelay = 500;
    bool mouse = false;
    double animations = 1;
    double zoomStep = 1.2;
    int pointerSize = 24;
    bool repeats = true; // a key held down goes on writing
    QStringList locked; // the things an administrator has fixed; "kind", "animations"... too
};
Settings read();

struct Entry {
    QString file;
    QString group;
    QString key;
    QString value;
    bool usual = false; // it is KDE's own default: better not written
};
// tells whoever follows the files (KWin does, for the keys and the bell). False: it is not all there
bool write(const QList<Entry> &entries);

QList<Entry> entriesFor(const QString &what, bool on);
// turns the sticky keys off so that KWin also lets go of a key that was being held: "holds" is to be put back later
QList<Entry> stickyOff();
QList<Entry> holdsOff();
QList<Entry> kindEntry(int kind);
QList<Entry> delayEntry(const QString &what, int milliseconds);
QList<Entry> animationsEntry(double factor);

// the user's own keys of a thing (and what it brings along: the kind of the correction, how large the zoom starts), as they are in the files, to put them back exactly so
struct Kept {
    QString file;
    QString group;
    QString key;
    bool there = false;
    QString value;
    QList<Entry> tried; // what is written over it here
    bool byKWin = false; // KWin writes it by itself: it goes with the others
};
QList<Kept> keep(const QString &what);
Kept keepHolds();
// this kind is on trial too
void tryKind(QList<Kept> &kept, int kind);
// only what still says what was written here: anything else is the newer choice of someone else
bool putBack(const QList<Kept> &kept);

// A note in the file, written with what is on trial and gone with it: the history of the settings (history/) tells by it
// that what went back had never been kept. To be forgotten once it is
Entry trialNote(const QString &what);
void forgetTrial();

// The keys to press for one of KWin's actions: {"Meta", "+"}; empty: none. "group" as kglobalshortcutsrc has it
QStringList keysOf(const QStringList &group, const QString &action, const QString &usual);
QStringList caps(const QString &shortcut);
}
