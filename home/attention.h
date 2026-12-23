/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QObject>
#include <QSet>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

// What there is to put right, for the home: the same facts as the page "Check-up" (pages/control/checks.h), the most
// important first, and what can be done about each from here.
class Attention : public QObject
{
    Q_OBJECT
    // what the checks found: each fact with its "ok"
    Q_PROPERTY(QVariantMap facts READ facts NOTIFY changed)
    // the first answers have come
    Q_PROPERTY(bool ready READ ready NOTIFY changed)
    // how many could be read, and how many of them are as they should be
    Q_PROPERTY(int total READ total NOTIFY changed)
    Q_PROPERTY(int good READ good NOTIFY changed)
    // all those that are not, the most important first: "key" (the fact's name), "fact", "page" (the one about it; empty: it is
    // not on this computer), and "action", what act() does about it: "fix" (puts it right here), "space" (the program that
    // shows what takes the space), "updates" (the program that installs them), "bluetooth" (up to who has the switch of it),
    // "open" (the page), "" (nothing)
    Q_PROPERTY(QVariantList items READ items NOTIFY changed)
    // the key of what is being put right now, or whose program is opening; empty: nothing
    Q_PROPERTY(QString acting READ acting NOTIFY changed)
    // how the last act() went: "key" and "result"; empty: none, or it is no longer among the items. The results: "done" (looked at
    // again, and it is so), "started" (the program), "failed" (nothing was changed, or the program did not start), "unsure"
    // (it was written, but it is not so yet), "unsaved" (that it is to be ignored could not be written)
    Q_PROPERTY(QVariantMap outcome READ outcome NOTIFY changed)
    // the keys of those that are not as they should be, but one does not want to hear about them: neither among the items nor in the total
    Q_PROPERTY(QStringList ignored READ ignored NOTIFY changed)
    // the key of the one just ignored, to take it back; empty: none
    Q_PROPERTY(QString justIgnored READ justIgnored NOTIFY changed)
    // the last takeBack() could not be written: it can be tried again
    Q_PROPERTY(bool stillIgnored READ stillIgnored NOTIFY changed)

public:
    explicit Attention(const QSet<QString> &pages, QObject *parent = nullptr);

    // what the program can do about them, besides what it can always do
    struct Can {
        QSet<QString> pages;
        bool space = false;
        bool updates = false;
    };
    static QVariantList itemsOf(const QVariantMap &facts, const Can &can);

    QVariantMap facts() const;
    bool ready() const;
    int total() const;
    int good() const;
    QVariantList items() const;
    QString acting() const;
    QVariantMap outcome() const;
    QStringList ignored() const;
    QString justIgnored() const;
    bool stillIgnored() const;

    // Bluetooth is known to who shows its switch; the page "Check-up" counts it too
    Q_INVOKABLE void tellBluetooth(bool there, bool on);
    // for "open" and "bluetooth" it does nothing
    Q_INVOKABLE void act(const QString &key);
    // one of the items: it is not shown any more, here or in the page's count
    Q_INVOKABLE void ignore(const QString &key);
    Q_INVOKABLE void takeBack();
    Q_INVOKABLE void dismiss();

public Q_SLOTS:
    // reads the facts again
    void check();

Q_SIGNALS:
    void changed();
    // only when they are others
    void factsChanged();

private:
    void read(const QVariantMap &found);
    void end(const QString &key, const QString &result);
    void launch(const QString &key, const QString &program, const QStringList &arguments);
    // each fact, but for what is ignored
    QVariantMap all() const;
    QVariantMap known() const;

    Can m_can;
    QVariantMap m_facts;
    QVariantMap m_bluetooth;
    bool m_ready = false;
    bool m_checking = false;
    bool m_checkAgain = false;
    QString m_acting;
    int m_looks = 0;
    bool m_lockHeard = true; // (who locks the screen has read what act() wrote)
    QTimer m_opening;
    QVariantMap m_outcome;
    QStringList m_ignored;
    QString m_justIgnored;
    bool m_stillIgnored = false;
};
