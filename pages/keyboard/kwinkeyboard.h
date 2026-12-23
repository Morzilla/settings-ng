/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QObject>
#include <QStringList>
#include <QTimer>

// The keyboard as KWin has it now (org.kde.keyboard): its layouts, by name, and the one in use
class KWinKeyboard : public QObject
{
    Q_OBJECT

public:
    struct Named {
        QString code;
        QString label;
        QString name;

        bool operator==(const Named &) const = default;
    };

    explicit KWinKeyboard(QObject *parent = nullptr);

    // "asking", "here", "away" (it was there: it is starting again), "none" (nobody here to ask)
    QString state() const;
    QList<Named> layouts() const;
    int current() const;
    // it has been told to read its settings again, and has not said yet what it has
    bool isReading() const;
    void ask();
    void use(int index);

Q_SIGNALS:
    void changed();
    // it has read its settings again, and now says what it has: it starts from the first layout then
    void readAgain();
    // it has said what it has, when asked
    void answered();
    // another layout, by the keys, the panel or this page
    void switched(int index);

private Q_SLOTS:
    void listChanged();
    void layoutChanged(uint index);

private:
    void said(bool there);

    QString m_state = QStringLiteral("asking");
    QList<Named> m_layouts;
    int m_current = 0;
    int m_asking = 0;
    bool m_again = false;
    QTimer m_patience;
    QTimer m_retry;
};
