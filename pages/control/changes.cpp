/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "changes.h"
#include "computerparts.h"
#include "history.h"
#include "names.h"
#include "policy.h"

#include <QDateTime>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace
{
bool isExact(const NgHistory::Entry &undo, const QHash<qint64, NgHistory::Entry> &all)
{
    // (an undo of an undo goes with the first change)
    NgHistory::Entry first = undo;
    for (qsizetype steps = all.size(); steps > 0 && first.undoOf > 0 && all.contains(first.undoOf); --steps) {
        first = all.value(first.undoOf);
    }
    return first.id == undo.id || std::all_of(first.changes.cbegin(), first.changes.cend(), [&undo](const NgHistory::Change &change) {
        return change.companion || std::any_of(undo.changes.cbegin(), undo.changes.cend(), [&change](const NgHistory::Change &back) {
            return back.file == change.file && back.group == change.group && back.key == change.key && NgHistory::Policy::isSame(change.file, change.group, back.before, change.after);
        });
    });
}
}

namespace NgChanges
{
const QString Service = u"org.ng.settings.history"_s;

QDBusMessage call(const QString &method, const QVariantList &arguments)
{
    QDBusMessage message = QDBusMessage::createMethodCall(Service, u"/History"_s, Service, method);
    message.setArguments(arguments);
    return message;
}

QVariantList entries(const QString &json)
{
    QVariantList entries;
    const QJsonArray list = QJsonDocument::fromJson(json.toUtf8()).array();
    QHash<qint64, NgHistory::Entry> kept;
    for (const QJsonValue &json : list) {
        const NgHistory::Entry entry = NgHistory::entryFromJson(json.toObject());
        kept.insert(entry.id, entry);
    }
    for (const QJsonValue &json : list) {
        const NgHistory::Entry entry = kept.value(json["id"_L1].toInteger());
        // the one that says most first; the same thing twice (the theme's files and the user's own) once
        QList<QVariantMap> all;
        for (const NgHistory::Change &change : entry.changes) {
            if (!change.companion) {
                all.append(NgNames::describe(change, ComputerParts::self()->battery()));
            }
        }
        std::stable_sort(all.begin(), all.end(), [](const QVariantMap &a, const QVariantMap &b) {
            return a.value(u"rank"_s).toInt() < b.value(u"rank"_s).toInt();
        });
        QVariantList shown;
        QSet<QString> seen;
        for (const QVariantMap &words : std::as_const(all)) {
            const QString title = words.value(u"title"_s).toString();
            const QString whole = title + u'\n' + words.value(u"to"_s).toString() + u'\n' + words.value(u"from"_s).toString();
            if (seen.contains(words.value(u"many"_s).toBool() ? title : whole)) {
                continue;
            }
            seen << title << whole;
            shown.append(words);
        }
        entries.append(QVariantMap{
            {u"id"_s, entry.id},
            {u"time"_s, QDateTime::fromMSecsSinceEpoch(entry.time)},
            {u"undoOf"_s, entry.undoOf},
            {u"state"_s, json["state"_L1].toString()},
            {u"undoable"_s, json["undoable"_L1].toBool()},
            {u"exact"_s, isExact(entry, kept)},
            {u"changes"_s, shown},
        });
    }
    return entries;
}

Answer answer(const QDBusMessage &reply)
{
    const QJsonObject answer = reply.type() == QDBusMessage::ReplyMessage ? QJsonDocument::fromJson(reply.arguments().value(0).toString().toUtf8()).object() : QJsonObject();
    QVariantList what;
    const QJsonArray taken = answer["taken"_L1].toArray();
    for (const QJsonValue &json : taken) {
        what.append(QVariantMap{{u"key"_s, json["key"_L1].toString()}, {u"holder"_s, json["action"_L1].toString()}, {u"program"_s, json["program"_L1].toString()}});
    }
    const QJsonArray changed = answer["changed"_L1].toArray();
    for (const QJsonValue &json : changed) {
        // (in words, as a change from what is there now to what would come back)
        QJsonObject back = json.toObject();
        back.insert(u"after"_s, json["before"_L1]);
        back.insert(u"before"_s, json["now"_L1]);
        const NgHistory::Entry entry = NgHistory::entryFromJson({{u"id"_s, 1}, {u"changes"_s, QJsonArray{back}}});
        what.append(NgNames::describe(entry.changes.constFirst(), ComputerParts::self()->battery()));
    }
    const QString result = answer["result"_L1].toString();
    return {result.isEmpty() ? u"unanswered"_s : result, what};
}
}
