/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QObject>
#include <QVariantList>
#include <QVariantMap>

#include <memory>

// How bright the screens are, on PowerDevil's service (org.kde.ScreenBrightness): for the home's slider. It follows what
// others change, and says what was read, not what was asked for.
class Brightness : public QObject
{
    Q_OBJECT
    // there is a screen whose brightness can be changed; false until it is known
    Q_PROPERTY(bool available READ available NOTIFY changed)
    // of the screen the slider is for: 0 (the least one can still see) to 100
    Q_PROPERTY(int percent READ percent NOTIFY changed)
    // PowerDevil's name for it; empty: it has none. "internal": it is a part of the computer
    Q_PROPERTY(QString label READ label NOTIFY changed)
    Q_PROPERTY(bool internal READ internal NOTIFY changed)
    // all the screens that can: id, label, internal, percent; and the id of the one the slider is for (the computer's own, if
    // nothing else was chosen)
    Q_PROPERTY(QVariantList screens READ screens NOTIFY changed)
    Q_PROPERTY(QString current READ current WRITE setCurrent NOTIFY changed)
    // the last change was not done
    Q_PROPERTY(bool failed READ failed NOTIFY changed)

public:
    explicit Brightness(QObject *parent = nullptr);

    struct Screen {
        QString id;
        QString label;
        bool internal = false;
        int now = -1;
        int most = 0;
        // what was asked for and is not known to be done yet; -1: nothing
        int wanted = -1;
        bool sending = false;

        int percent() const;
        int valueOf(int percent) const;
        bool isUsable() const;
        bool operator==(const Screen &) const = default;
    };
    // which of them the slider is for; -1: none
    static qsizetype choose(const QList<Screen> &screens, const QString &wanted);

    bool available() const;
    int percent() const;
    QString label() const;
    bool internal() const;
    QVariantList screens() const;
    QString current() const;
    void setCurrent(const QString &id);
    bool failed() const;
    Q_INVOKABLE void dismiss();

    // while a hand is on the slider too: only the last one asked for is sent on, and no notice covers the screen
    Q_INVOKABLE void set(int percent);

public Q_SLOTS:
    void refresh();

Q_SIGNALS:
    void changed();

private Q_SLOTS:
    void brightnessChanged(const QString &id, int value);
    void rangeChanged(const QString &id, int most, int value);

private:
    void send(const QString &id);
    void readBack(const QString &id, int asked);
    static Screen *find(QList<Screen> &screens, const QString &id);
    Screen *find(const QString &id);
    // what was said of a screen just now; most, if not below zero, too
    void take(const QString &id, int now, int most = -1);
    void put(QList<Screen> screens);

    QList<Screen> m_screens;
    // the answers of the last refresh(), until they have all come
    std::shared_ptr<QList<Screen>> m_coming;
    QString m_current;
    int m_turn = 0;
    bool m_failed = false;
};
