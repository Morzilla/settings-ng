/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QDBusMessage>
#include <QString>
#include <QVariantList>

// What the service of the history (history/) says, for the page "Check-up" and for the home: its entries in words, and how
// an undo went.
namespace NgChanges
{
extern const QString Service;
QDBusMessage call(const QString &method, const QVariantList &arguments = {});

// the answer to "Entries", newest first: "id", "time", "undoOf" (the entry this one took back; 0: none), "state" and
// "undoable" (see History::entries), "exact" (of an undo: taking it back sets again what the change it goes with had set.
// Not so if something else had been set in between), "changes" (see NgNames::describe: the one that says most first, none twice)
QVariantList entries(const QString &json);

// the answer to "Undo"
struct Answer {
    // as History::undo; "unanswered" when the service gave none
    QString result;
    // for "changed": the settings that are different now, in words (as a change from what is there to what would come
    // back), and the keys that would be taken ("key", "holder", "program")
    QVariantList what;
};
Answer answer(const QDBusMessage &reply);
}
