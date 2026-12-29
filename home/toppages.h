/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <KScreen/Types>
#include <KSharedConfig>

#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

// The pages the home keeps at hand: those one has pinned, then those opened most, then a few that everybody needs; each with
// what is set there now, where it can be read for little.
class TopPages : public QObject
{
    Q_OBJECT
    // six of them at most: those of "pages" of the home (id, name, icon, tint, category…), and "pinned"
    Q_PROPERTY(QVariantList pages READ pages NOTIFY pagesChanged)
    // the ids of those pinned, in the order in which they were
    Q_PROPERTY(QStringList pinned READ pinned NOTIFY pagesChanged)
    // no more can be pinned
    Q_PROPERTY(bool full READ full NOTIFY pagesChanged)
    // by id, what is set now; no entry: it is not known here. "kind": "screen" (width, height: in pixels; scale: per cent; count:
    // the screens in use, of which this is the first; alike: they all have that scale), "font" (name, size), "browser" (name), "shortcuts" (count), "theme"
    // (name). Of the pages whose state the home has already (sound, network, night light…) nothing is said here
    Q_PROPERTY(QVariantMap values READ values NOTIFY valuesChanged)

public:
    static constexpr int Most = 6;

    // all: the pages there are, as "pages" of the home
    explicit TopPages(const QVariantList &all, QObject *parent = nullptr);

    ~TopPages() override;

    static QStringList choose(const QStringList &pinned, const QStringList &frequent, const QStringList &usual, const QStringList &all);

    QVariantList pages() const;
    QStringList pinned() const;
    bool full() const;
    QVariantMap values() const;

    void setFrequent(const QStringList &frequent);
    // (a page may come or go, or be called something else, with what is plugged in)
    void setAll(const QVariantList &all);

    // "" (done, and saved), "full" (six already), "write" (it could not be saved: nothing changed) or "unknown" (no such page)
    Q_INVOKABLE QString pin(const QString &id, bool on);

public Q_SLOTS:
    void refresh();

Q_SIGNALS:
    void pagesChanged();
    void valuesChanged();

private:
    void know(const QVariantList &all);
    void place();
    void readValues();
    void readScreens();
    void setValue(const QString &id, const QVariantMap &value);

    QVariantList m_all;
    QStringList m_ids;
    QStringList m_pinned; // (also those of pages that are not here now)
    QStringList m_frequent;
    QStringList m_shown;
    QVariantMap m_values;
    KScreen::ConfigPtr m_config;
    QTimer m_soon;
};
