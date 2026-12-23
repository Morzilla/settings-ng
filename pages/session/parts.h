/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QString>

// What the parts of the system that start by themselves are, in plain words: their own names are for who made them
namespace NgSession
{
struct Part {
    const char *id; // the name of the file, without ".desktop"
    const char *en; // the name; null: its own
    const char *it;
    const char *lineEn;
    const char *lineIt;
    // what is lost without it, if the desktop needs it
    const char *lossEn = nullptr;
    const char *lossIt = nullptr;
};
const Part *partOf(const QString &id);
// it starts, sees that this is not a computer it is for, and ends: the helpers of virtual machines on a real computer, the
// installer on one that is installed. False too when it cannot be told. "root": where the system is, for the tests
bool idleHere(const QString &id, const QString &root = {});
}
