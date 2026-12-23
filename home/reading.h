/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <KScreen/Config>
#include <KScreen/Types>

#include <QHash>
#include <QObject>
#include <QPoint>
#include <QTimer>

// The guided path "Read text and windows better": the scale of one screen and the desktop's fonts, with a try that
// goes back by itself and an undo of what was applied.
class Reading : public QObject
{
    Q_OBJECT
    // false until the screens are known (or when they cannot be read)
    Q_PROPERTY(bool ready READ ready NOTIFY changed)
    // the screen's scale now, and the scales that make sense on it (nothing gets smaller than KDE's windows need)
    Q_PROPERTY(qreal scale READ scale NOTIFY changed)
    Q_PROPERTY(qreal maximumScale READ maximumScale NOTIFY changed)
    Q_PROPERTY(QString screenName READ screenName NOTIFY changed)
    // the seconds left of a try, 0 when there is none
    Q_PROPERTY(int trying READ trying NOTIFY tryingChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)

public:
    explicit Reading(QObject *parent = nullptr);
    ~Reading() override;

    bool ready() const;
    qreal scale() const;
    qreal maximumScale() const;
    QString screenName() const;
    int trying() const;
    bool canUndo() const;
    QString error() const;

    // reads the screens again; the path works on the one named, or on the first
    Q_INVOKABLE void load(const QString &screen);
    Q_INVOKABLE void tryScale(qreal scale);
    Q_INVOKABLE void stopTrying();
    // the page goes away: a try still running is taken back, even if the program is closing
    Q_INVOKABLE void leave();
    // sets it all at once: the scale, the points added to every font and whether the text is heavier
    Q_INVOKABLE void apply(qreal scale, int points, bool heavier);
    Q_INVOKABLE void undo();

Q_SIGNALS:
    void changed();
    void tryingChanged();

private:
    KScreen::OutputPtr output() const;
    void setScale(qreal scale, const QHash<int, QPoint> &positions = {});
    void endTry();
    bool changeFonts(int points, bool heavier);
    bool restoreFonts();

    struct Font {
        QString group;
        QString key;
        QString before;
        bool own; // written in the user's own file, not only a default
        QString after; // what was written in its place
    };

    KScreen::ConfigPtr m_config;
    QString m_wanted;
    int m_outputId = -1;
    QTimer m_timer;
    int m_trying = 0;
    qreal m_scaleBeforeTry = 0;
    QHash<int, QPoint> m_positionsBeforeTry;
    qreal m_scaleBefore = 0;
    QHash<int, QPoint> m_positionsBefore;
    QList<Font> m_fontsBefore;
    bool m_canUndo = false;
    QString m_error;
    bool m_fontsFailed = false; // (told until the next attempt: the screen's answers come and go meanwhile)
};
