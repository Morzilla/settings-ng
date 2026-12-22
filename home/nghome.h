/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <KQuickConfigModule>

#include <QVariantList>

#include "reading.h"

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
    // the quick choice of the theme: "light", "dark", "auto" or "" (another theme), and the two themes' previews
    Q_PROPERTY(QString look READ look NOTIFY lookChanged)
    Q_PROPERTY(QString lightPreview READ lightPreview CONSTANT)
    Q_PROPERTY(QString darkPreview READ darkPreview CONSTANT)
    // the guided path "Read text and windows better"
    Q_PROPERTY(Reading *reading READ reading CONSTANT)

public:
    NgHome(QObject *parent, const KPluginMetaData &data);

    QVariantList pages() const;
    QStringList frequent() const;
    QString userName() const;
    QString systemLine() const;
    bool nightLight() const;

    QString look() const;
    QString lightPreview() const;
    QString darkPreview() const;
    Reading *reading();

    Q_INVOKABLE void open(const QString &pluginId);
    Q_INVOKABLE void setLook(const QString &look);
    Q_INVOKABLE void refresh();

Q_SIGNALS:
    void frequentChanged();
    void nightLightChanged();
    void lookChanged();

private:
    void readFrequent();
    void readNightLight();

    QVariantList m_pages;
    QStringList m_frequent;
    bool m_nightLight = false;
    Reading *m_reading = nullptr;
    QString lightPackage() const;
    QString darkPackage() const;
};
