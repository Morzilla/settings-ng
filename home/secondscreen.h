/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <KScreen/Config>
#include <KScreen/Types>

#include <QObject>
#include <QSize>
#include <QTimer>
#include <QVariantList>

// The guided path "Use a second screen": beside the first, above or below it, the same picture, or only that one, with a
// try that goes back by itself unless it is kept, and an undo of what was kept.
class SecondScreen : public QObject
{
    Q_OBJECT
    // false until the screens are known
    Q_PROPERTY(bool ready READ ready NOTIFY changed)
    // the screen the others are added to: the computer's own, else the main one
    Q_PROPERTY(QString first READ first NOTIFY changed)
    Q_PROPERTY(QString firstTitle READ firstTitle NOTIFY changed)
    Q_PROPERTY(bool firstIsPanel READ firstIsPanel NOTIFY changed)
    // the others that are plugged in: name, title (as in screennames.h), size
    Q_PROPERTY(QVariantList others READ others NOTIFY changed)
    // the name of the one the path works on, empty when there is none
    Q_PROPERTY(QString second READ second NOTIFY changed)
    // how it is used now: "right", "left", "above", "below", "same", "only", "off", or "other" (one over a part of the other, a mix)
    Q_PROPERTY(QString now READ now NOTIFY changed)
    // whether the others can be turned off, to use only that one
    Q_PROPERTY(bool canOnly READ canOnly NOTIFY changed)
    // the seconds left of a try, 0 when there is none
    Q_PROPERTY(int trying READ trying NOTIFY tryingChanged)
    // what was asked is on its way to the screens
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY changed)
    // the second screen went away during a try
    Q_PROPERTY(bool unplugged READ unplugged NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)

public:
    explicit SecondScreen(QObject *parent = nullptr);
    ~SecondScreen() override;

    bool ready() const;
    QString first() const;
    QString firstTitle() const;
    bool firstIsPanel() const;
    QVariantList others() const;
    QString second() const;
    QString now() const;
    bool canOnly() const;
    int trying() const;
    bool busy() const;
    bool canUndo() const;
    bool unplugged() const;
    QString error() const;

    Q_INVOKABLE void load();
    Q_INVOKABLE void choose(const QString &name);
    // "right", "left", "above", "below", "same" or "only"
    Q_INVOKABLE void tryUse(const QString &use);
    Q_INVOKABLE void stopTrying();
    Q_INVOKABLE void keep();
    Q_INVOKABLE void undo();
    // the page goes away: a try still running is taken back, even if the program is closing
    Q_INVOKABLE void leave();

    // The arrangement itself, without touching any screen. False when it cannot be done.
    static bool arrange(const KScreen::ConfigPtr &config, const QString &first, const QString &second, const QString &use);
    static QString useOf(const KScreen::ConfigPtr &config, const QString &first, const QString &second);
    // puts the screens that are still there as they were, and leaves at least one on
    static void restore(const KScreen::ConfigPtr &config, const KScreen::ConfigPtr &before);
    // the same, for kscreen-doctor
    static QStringList restoreArguments(const KScreen::ConfigPtr &config, const KScreen::ConfigPtr &before);
    // the screens that were plugged in then and are not now
    static QStringList missing(const KScreen::ConfigPtr &config, const KScreen::ConfigPtr &before);

Q_SIGNALS:
    void changed();
    void tryingChanged();

protected:
    // (the only ones that reach the screens, and the clock: the tests put their own in place)
    virtual void readScreens();
    virtual void applyScreens(const KScreen::ConfigPtr &config);
    virtual void restoreDetached(const QStringList &arguments);
    // puts the screens back if that program dies, or stops answering, before the mark is removed
    virtual void startGuard(qint64 program, const QString &mark, const QStringList &arguments);
    void screensRead(const KScreen::ConfigPtr &config, const QString &error);
    void screensApplied(const QString &error);
    QTimer m_timer;

private:
    void endTry();
    void endGuard();
    void goBackTo(const KScreen::ConfigPtr &before);

    KScreen::ConfigPtr m_config;
    KScreen::ConfigPtr m_beforeTry;
    KScreen::ConfigPtr m_before;
    KScreen::ConfigPtr m_owed; // (how the screens go back to be, once the one that was unplugged is there again)
    QString m_left; // (how the screens were left meanwhile: changed since, they are the user's, and nothing is owed)
    QString m_guard; // (the mark of the try that is running)
    QString m_first;
    QString m_second;
    int m_trying = 0;
    int m_applying = 0;
    bool m_unplugged = false;
    QString m_error;
};
