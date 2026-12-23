/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "recentchanges.h"
#include "changes.h"
#include "powersettings.h"

#include <QDBusConnection>
#include <QDBusReply>
#include <QDBusServiceWatcher>
#include <QHash>
#include <QSet>

using namespace Qt::StringLiterals;

namespace
{
constexpr int Asked = 40; // (entries: some are undos, and some the same setting again)
constexpr int Shown = 2;
constexpr int Rest = 600; // (longer than a double click: its second half would do again what the first has undone)
constexpr int UndoPatience = 25000; // (it waits for the files, and for who holds the shortcuts)
}

RecentChanges::RecentChanges(QObject *parent)
    : QObject(parent)
{
    m_rest.setSingleShot(true);
    m_rest.setInterval(Rest);
    connect(&m_rest, &QTimer::timeout, this, [this] {
        m_working = 0;
        Q_EMIT changed();
    });
    auto bus = QDBusConnection::sessionBus();
    bus.connect(NgChanges::Service, u"/History"_s, NgChanges::Service, u"Changed"_s, this, SLOT(refresh()));
    connect(new QDBusServiceWatcher(NgChanges::Service, bus, QDBusServiceWatcher::WatchForOwnerChange, this), &QDBusServiceWatcher::serviceOwnerChanged, this, &RecentChanges::refresh);
    refresh();
}

void RecentChanges::refresh()
{
    PowerSettings::ask(this, NgChanges::call(u"Entries"_s, {Asked}), false, [this, mine = ++m_turn](const QDBusMessage &message) {
        if (mine != m_turn) {
            return;
        }
        const QDBusReply<QString> reply(message);
        if (reply.isValid()) {
            m_items = pick(NgChanges::entries(reply.value()), Shown);
            m_state = m_items.isEmpty() ? u"empty"_s : u"ready"_s;
        } else {
            const bool nobody = reply.error().type() == QDBusError::ServiceUnknown || message.errorName() == "org.freedesktop.DBus.Error.NameHasNoOwner"_L1;
            m_items.clear();
            m_state = nobody ? u"off"_s : u"failed"_s;
        }
        Q_EMIT changed();
    });
}

QVariantList RecentChanges::pick(const QVariantList &entries, int count)
{
    QHash<qlonglong, qlonglong> undoOf;
    for (const QVariant &entry : entries) {
        const QVariantMap map = entry.toMap();
        undoOf.insert(map.value(u"id"_s).toLongLong(), map.value(u"undoOf"_s).toLongLong());
    }
    // the change that an undo, or an undo of an undo, is about; itself, if what it took back is no longer kept
    const auto rootOf = [&undoOf](qlonglong id) {
        for (qsizetype steps = undoOf.size(); steps > 0 && undoOf.value(id) > 0 && undoOf.contains(undoOf.value(id)); --steps) {
            id = undoOf.value(id);
        }
        return id;
    };
    // of each change, the last undo whose effect is there: taking that back is doing it again.
    // 0: it would set something else, chosen in between
    QHash<qlonglong, qlonglong> undone;
    for (const QVariant &entry : entries) {
        const QVariantMap map = entry.toMap();
        const qlonglong id = map.value(u"id"_s).toLongLong();
        const qlonglong root = rootOf(id);
        if (root != id && !undone.contains(root) && map.value(u"state"_s) == "now"_L1 && map.value(u"undoable"_s).toBool()) {
            undone.insert(root, map.value(u"exact"_s, true).toBool() ? id : 0);
        }
    }

    QVariantList items;
    QSet<QString> titles;
    for (const QVariant &entry : entries) {
        const QVariantMap map = entry.toMap();
        const qlonglong id = map.value(u"id"_s).toLongLong();
        const QVariantList changes = map.value(u"changes"_s).toList();
        if (changes.isEmpty() || rootOf(id) != id) {
            continue;
        }
        QVariantMap item = changes.constFirst().toMap();
        item.remove(u"rank"_s);
        const QString state = map.value(u"state"_s).toString();
        const QString title = item.value(u"title"_s).toString() + u'\n' + item.value(u"technical"_s).toString();
        // (tried one after the other, the sizes of the text are one change to who made them: the last)
        if (state == "changed"_L1 && titles.contains(title)) {
            continue;
        }
        titles.insert(title);
        const bool undoable = map.value(u"undoable"_s).toBool();
        const qlonglong with = state == "now"_L1 && undoable ? id : state == "back"_L1 ? undone.value(id) : 0;
        item.insert(u"id"_s, id);
        item.insert(u"with"_s, with); // (the entry to take back)
        item.insert(u"time"_s, map.value(u"time"_s));
        item.insert(u"state"_s, state);
        item.insert(u"action"_s, with == 0 ? ((state == "changed"_L1 && undoable) || (state == "back"_L1 && undone.contains(id)) ? u"look"_s : QString()) : state == "now"_L1 ? u"undo"_s : u"redo"_s);
        item.insert(u"others"_s, int(changes.size()) - 1);
        items.append(item);
        if (items.size() == count) {
            break;
        }
    }
    return items;
}

void RecentChanges::takeBack(qlonglong id)
{
    if (m_working != 0) {
        return;
    }
    qlonglong with = 0;
    for (const QVariant &item : std::as_const(m_items)) {
        if (item.toMap().value(u"id"_s).toLongLong() == id) {
            with = item.toMap().value(u"with"_s).toLongLong();
        }
    }
    if (with == 0) {
        return;
    }
    m_working = id;
    m_outcome.clear();
    Q_EMIT changed();
    PowerSettings::ask(this, NgChanges::call(u"Undo"_s, {with, false}), false, [this, id](const QDBusMessage &reply) {
        m_rest.start();
        const QString result = NgChanges::answer(reply).result;
        m_outcome = {{u"id"_s, id}, {u"result"_s, result}};
        Q_EMIT changed();
        Q_EMIT answered(id, result);
        refresh();
    }, UndoPatience);
}

void RecentChanges::dismiss()
{
    if (!m_outcome.isEmpty()) {
        m_outcome.clear();
        Q_EMIT changed();
    }
}

QString RecentChanges::state() const
{
    return m_state;
}

QVariantList RecentChanges::items() const
{
    return m_items;
}

qlonglong RecentChanges::working() const
{
    return m_working;
}

QVariantMap RecentChanges::outcome() const
{
    return m_outcome;
}

#include "moc_recentchanges.cpp"
