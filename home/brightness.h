/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include "screennames.h"

#include <KScreen/Config>

#include <QObject>
#include <QStringList>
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
    // all the screens that can: id, label, internal, percent, failed, and "name", what one would call it; and the id of the
    // one the slider is for (the computer's own, if nothing else was chosen)
    Q_PROPERTY(QVariantList screens READ screens NOTIFY changed)
    // their ids alone: another list only when a screen comes or goes, not at every change of light
    Q_PROPERTY(QStringList ids READ ids NOTIFY idsChanged)
    Q_PROPERTY(QString current READ current WRITE setCurrent NOTIFY changed)
    // the last change was not done
    Q_PROPERTY(bool failed READ failed NOTIFY changed)

public:
    explicit Brightness(QObject *parent = nullptr);
    ~Brightness() override;

    struct Screen {
        QString id;
        QString label;
        bool internal = false;
        int now = -1;
        int most = 0;
        // what was asked for and is not known to be done yet; -1: nothing
        int wanted = -1;
        bool sending = false;
        // the last change was not done
        bool failed = false;

        int percent() const;
        int valueOf(int percent) const;
        bool isUsable() const;
        bool operator==(const Screen &) const = default;
    };
    // what each of them is called; seen: the screens that are plugged in, for the maker and the size
    static QStringList namesOf(const QList<Screen> &screens, const QList<NgScreenNames::Screen> &seen, bool italian);
    // which of them the slider is for; -1: none
    static qsizetype choose(const QList<Screen> &screens, const QString &wanted);

    bool available() const;
    int percent() const;
    QString label() const;
    bool internal() const;
    QVariantList screens() const;
    QStringList ids() const;
    QString current() const;
    void setCurrent(const QString &id);
    bool failed() const;
    Q_INVOKABLE void dismiss();

    // while a hand is on the slider too: only the last one asked for is sent on, and no notice covers the screen
    Q_INVOKABLE void set(int percent);
    Q_INVOKABLE void setOf(const QString &id, int percent);

public Q_SLOTS:
    void refresh();

Q_SIGNALS:
    void changed();
    void idsChanged();

private Q_SLOTS:
    void brightnessChanged(const QString &id, int value);
    void rangeChanged(const QString &id, int most, int value);

private:
    void readPlugged();
    void send(const QString &id);
    void readBack(const QString &id, int asked);
    static Screen *find(QList<Screen> &screens, const QString &id);
    Screen *find(const QString &id);
    // what was said of a screen just now; most, if not below zero, too
    void take(const QString &id, int now, int most = -1);
    // something has changed; before: the ids as they were
    void tell(const QStringList &before);
    void put(QList<Screen> screens);

    QList<Screen> m_screens;
    KScreen::ConfigPtr m_config;
    // the answers of the last refresh(), until they have all come
    std::shared_ptr<QList<Screen>> m_coming;
    QString m_current;
    int m_turn = 0;
};
