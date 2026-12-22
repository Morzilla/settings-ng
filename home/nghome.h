/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <KQuickConfigModule>

#include <QVariantList>
#include <QVariantMap>

#include "batterysaver.h"
#include "reading.h"
#include "secondscreen.h"

// Settings NG's home: the state of the computer at a glance, a search over every page, the pages used most and a few
// things worth a look. Shown when the program opens, in place of KDE's Quick Settings.
class NgHome : public KQuickConfigModule
{
    Q_OBJECT
    // every page that can be opened: id, name, description, keywords, icon, category, the category's colour
    Q_PROPERTY(QVariantList pages READ pages CONSTANT)
    // the pages used most (ids), most used first
    Q_PROPERTY(QStringList frequent READ frequent NOTIFY frequentChanged)
    Q_PROPERTY(QString userName READ userName CONSTANT)
    Q_PROPERTY(QString systemLine READ systemLine CONSTANT)
    // whether KWin's night light is on (from its D-Bus interface)
    Q_PROPERTY(bool nightLight READ nightLight NOTIFY nightLightChanged)
    // what the checks found (checks.h): each fact with its "ok"; empty until the answers have come
    Q_PROPERTY(QVariantMap facts READ facts NOTIFY factsChanged)
    // the quick choice of the theme: "light", "dark" or "auto", and the two themes' previews
    Q_PROPERTY(QString look READ look NOTIFY lookChanged)
    Q_PROPERTY(QString lightPreview READ lightPreview NOTIFY lookChanged)
    Q_PROPERTY(QString darkPreview READ darkPreview NOTIFY lookChanged)
    // the look was changed here just now, and the page "Look" can take it back; of what the user had chosen on their own,
    // what went with it (the words of NgThemes::Theme::parts)
    Q_PROPERTY(bool lookChangedHere READ lookChangedHere NOTIFY lookChanged)
    Q_PROPERTY(QStringList lookReplaced READ lookReplaced NOTIFY lookChanged)
    // why the look was not changed: "journal" (the way back could not be kept: nothing was done), "apply"; empty: it was
    Q_PROPERTY(QString lookFailure READ lookFailure NOTIFY lookChanged)
    // the guided path "Read text and windows better"
    Q_PROPERTY(Reading *reading READ reading CONSTANT)
    // the guided paths "Use a second screen" and "Make the battery last longer"
    Q_PROPERTY(SecondScreen *secondScreen READ secondScreen CONSTANT)
    Q_PROPERTY(BatterySaver *batterySaver READ batterySaver CONSTANT)

public:
    NgHome(QObject *parent, const KPluginMetaData &data);

    QVariantList pages() const;
    QStringList frequent() const;
    QString userName() const;
    QString systemLine() const;
    bool nightLight() const;
    QVariantMap facts() const;

    QString look() const;
    QString lightPreview() const;
    QString darkPreview() const;
    bool lookChangedHere() const;
    QStringList lookReplaced() const;
    QString lookFailure() const;
    Reading *reading();
    SecondScreen *secondScreen();
    BatterySaver *batterySaver();

    Q_INVOKABLE void open(const QString &pluginId);
    Q_INVOKABLE void setLook(const QString &look);
    Q_INVOKABLE void refresh();
    // reads the facts again
    Q_INVOKABLE void check();
    // whether the history of the settings (pages/control) is being kept now
    Q_INVOKABLE bool historyOn() const;

Q_SIGNALS:
    void frequentChanged();
    void factsChanged();
    void nightLightChanged();
    void lookChanged();

private:
    void readFrequent();
    void readNightLight();

    QVariantList m_pages;
    QStringList m_frequent;
    bool m_nightLight = false;
    void noteLook(bool well);
    // a change begun on the page "Look" (or here) that has not ended: it ends first, or its way back would be lost
    void endLook(int waited);
    void changeLook(const QString &look);
    void restLook();
    QString m_lookWanted; // the choice being applied
    QString m_lookNext; // the one made meanwhile
    bool m_lookChangedHere = false;
    QStringList m_lookReplaced;
    QString m_lookFailure;
    QVariantMap m_facts;
    bool m_checking = false;
    bool m_checkAgain = false;
    Reading *m_reading = nullptr;
    SecondScreen *m_secondScreen = nullptr;
    BatterySaver *m_batterySaver = nullptr;
};
