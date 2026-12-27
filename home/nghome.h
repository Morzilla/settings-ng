/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <KCModuleData>
#include <KPluginMetaData>
#include <KQuickConfigModule>

#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include "attention.h"
#include "batterysaver.h"
#include "brightness.h"
#include "computer.h"
#include "netlink.h"
#include "nightlight.h"
#include "reading.h"
#include "recentchanges.h"
#include "secondscreen.h"
#include "silence.h"
#include "toppages.h"

// Settings NG's home: the state of the computer at a glance, a search over every page, the pages used most and a few
// things worth a look. Shown when the program opens, in place of KDE's Quick Settings.
class NgHome : public KQuickConfigModule
{
    Q_OBJECT
    // every page that can be opened, of what this computer has: id, name, description, keywords, icon, category, the category's colour
    Q_PROPERTY(QVariantList pages READ pages NOTIFY pagesChanged)
    // the pages used most (ids), most used first; also those that are not in "pages" now: their thing may be plugged in later
    Q_PROPERTY(QStringList frequent READ frequent NOTIFY frequentChanged)
    Q_PROPERTY(QString userName READ userName CONSTANT)
    Q_PROPERTY(QString systemLine READ systemLine CONSTANT)
    // each in a file of its own: which computer this is and its battery, its network, the brightness of the screens, the night light, "do not
    // disturb", what there is to put right, the last settings changed, the pages at hand
    Q_PROPERTY(Computer *computer READ computer CONSTANT)
    Q_PROPERTY(NetLink *network READ network CONSTANT)
    Q_PROPERTY(Brightness *brightness READ brightness CONSTANT)
    Q_PROPERTY(NightLight *night READ night CONSTANT)
    Q_PROPERTY(Silence *silence READ silence CONSTANT)
    Q_PROPERTY(Attention *attention READ attention CONSTANT)
    Q_PROPERTY(RecentChanges *changes READ changes CONSTANT)
    Q_PROPERTY(TopPages *topPages READ topPages CONSTANT)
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
    Computer *computer();
    NetLink *network();
    Brightness *brightness();
    NightLight *night();
    Silence *silence();
    Attention *attention();
    RecentChanges *changes();
    TopPages *topPages();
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
    // the guided path another page has asked for, once (empty: none)
    Q_INVOKABLE QString takeWanted();

Q_SIGNALS:
    void pagesChanged();
    void frequentChanged();
    void factsChanged();
    void lookChanged();
    void wanted();

private:
    void readFrequent();

    // the pages of what this computer has now, from all of them
    void gatherPages();
    struct Page {
        KPluginMetaData plugin;
        QVariantMap words;
        KCModuleData *data = nullptr; // (of those that say themselves whether they serve here)
    };
    QList<Page> m_all;
    QTimer m_gatherSoon;
    QVariantList m_pages;
    QStringList m_frequent;
    QString m_wantedPath;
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
    QTimer m_lookSoon;
    QString m_lookSeen; // (what the page was told last: it may change elsewhere)
    // (made when the page first asks for them)
    Attention *m_attention = nullptr;
    Computer *m_computer = nullptr;
    NetLink *m_network = nullptr;
    Brightness *m_brightness = nullptr;
    NightLight *m_night = nullptr;
    Silence *m_silence = nullptr;
    RecentChanges *m_changes = nullptr;
    TopPages *m_topPages = nullptr;
    Reading *m_reading = nullptr;
    SecondScreen *m_secondScreen = nullptr;
    BatterySaver *m_batterySaver = nullptr;
};
