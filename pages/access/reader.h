/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

#include <optional>

// The screen reader (Orca), which KDE's service starts and stops
class Reader : public QObject
{
    Q_OBJECT
public:
    explicit Reader(QObject *parent = nullptr);

    static bool installed();
    // a voice of the speech service is there; one of the kinds that only pass the text on to something else is not enough
    static bool hasVoice(const QStringList &folders = voiceFolders());
    static QStringList voiceFolders();

    // "asking", "here", "none"
    QString state() const;
    bool on() const;

    void refresh();
    // the same, unless an answer is still awaited: to ask again and again
    void look();
    void set(bool on);

    // the same, waiting for the answer; nothing: the service does not answer
    static std::optional<bool> onNow();
    static bool setNow(bool on);

Q_SIGNALS:
    void changed();
    void done(bool done);

private:
    void ask();
    void told(bool here, bool on);

    QString m_state;
    bool m_on = false;
    int m_asking = 0;
    bool m_awaited = false;
    bool m_setting = false;
    bool m_goal = false;
    int m_tries = 0;
};
