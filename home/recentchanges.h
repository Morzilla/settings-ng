/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

// The last settings that changed, from the service of the history (history/), and taking one back: for the home. Turning the
// history on is up to the page "Check-up".
class RecentChanges : public QObject
{
    Q_OBJECT
    // "asking", "off" (nobody keeps it), "failed" (it did not say what is in it), "empty" (nothing has changed yet), "ready"
    Q_PROPERTY(QString state READ state NOTIFY changed)
    // The last two, newest first: "id", "time" (when it was changed), "state" ("now": it is still so; "back": it is again as
    // it was before; "changed": something else has been set since), "action", what takeBack() does with it: "undo", "redo"
    // (puts it again as it had been changed), "look" (nothing: its page or the history are to be opened), "" (it cannot be
    // taken back); of what was changed: "title", "to", "from", "many", "tooLong", "toColour", "fromColour", "page", "technical" (see
    // NgNames::describe), and "others": how many more settings changed with it
    Q_PROPERTY(QVariantList items READ items NOTIFY changed)
    // the one being taken back, and a moment more; 0: none
    Q_PROPERTY(qlonglong working READ working NOTIFY changed)
    // how the last takeBack() went: "id" and "result" (see History::undo, and "unanswered"); empty: none
    Q_PROPERTY(QVariantMap outcome READ outcome NOTIFY changed)

public:
    explicit RecentChanges(QObject *parent = nullptr);

    // from the entries (see NgChanges::entries). An undo is not a change of its own: it goes with the one it took back
    static QVariantList pick(const QVariantList &entries, int count);

    QString state() const;
    QVariantList items() const;
    qlonglong working() const;
    QVariantMap outcome() const;

    // never by force: with "changed" nothing was done, and the page "Check-up" is where to choose
    Q_INVOKABLE void takeBack(qlonglong id);
    Q_INVOKABLE void dismiss();

public Q_SLOTS:
    void refresh();

Q_SIGNALS:
    void changed();
    void answered(qlonglong id, const QString &result);

private:
    QString m_state = QStringLiteral("asking");
    QVariantList m_items;
    qlonglong m_working = 0;
    QVariantMap m_outcome;
    int m_turn = 0;
    QTimer m_rest;
};
