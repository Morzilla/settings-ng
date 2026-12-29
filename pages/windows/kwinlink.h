/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include "effects.h"

#include <QList>
#include <QObject>
#include <QStringList>
#include <QTimer>

#include <functional>
#include <optional>

class QDBusMessage;

namespace NgWindows
{
struct Desktop {
    QString id;
    QString name;
    bool operator==(const Desktop &other) const = default;
};

// KWin as it runs: its desktops, which only it can change, and the effects it has. What is asked of it here is asked and waited
// for (it draws this very window: were it stuck, there would be nothing to see anyway), what it tells is followed.
class KWinLink : public QObject
{
    Q_OBJECT

public:
    explicit KWinLink(QObject *parent = nullptr);

    // "asking", "here", "away" (it is starting again), "none"
    QString state() const;
    const QList<Desktop> &desktops() const;
    int rows() const;
    // the id of the one in use
    QString current() const;

    // What became of something asked of it. "Unsure": it did not answer, and may have done it: how things are tells it, once it
    // answers again. "Mixed": it did it, but somebody else made a desktop too, and which is which cannot be told
    enum class Answer {
        No,
        Yes,
        Unsure,
        Mixed,
    };
    // "name": empty for KWin's own. "id": of the new one
    Answer create(int position, const QString &name, QString &id);
    // the one made with that name since there were only those
    Answer made(const QList<Desktop> &before, const QString &name, QString &id) const;
    Answer rename(const QString &id, const QString &name);
    Answer remove(const QString &id);
    Answer setRows(int rows);

    // an effect is there and this computer can show it (taken for granted until KWin answers)
    bool can(const QString &effect) const;
    const std::optional<Running> &effects() const;
    // now, and waiting for it. False: it does not answer, and how they are is not known any more
    bool lookEffects();
    // these off, and then this one on (empty: none); true: they are so
    bool turn(const QStringList &off, const QString &on);

    // KWin reads its settings again, and these effects theirs
    void reload(const QStringList &effects);
    void refresh();
    // now, and waiting for it
    bool look();

Q_SIGNALS:
    void changed();

private Q_SLOTS:
    void soon();

private:
    QDBusMessage ask(const QString &path, const QString &interface, const QString &method, const QVariantList &arguments) const;
    void take(const QDBusMessage &reply);
    // "so": what was asked for is there
    Answer outcome(const QDBusMessage &reply, const std::function<bool()> &so);
    void askEffects();
    void takeEffects(const QDBusMessage &reply);

    QString m_state;
    QList<Desktop> m_desktops;
    int m_rows = 1;
    QString m_current;
    std::optional<Running> m_effects;
    QStringList m_unsupported;
    int m_asking = 0;
    int m_askingEffects = 0;
    QTimer m_soon;
    QTimer m_patience;
};
}
