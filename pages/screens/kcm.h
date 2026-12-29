/*
    SPDX-FileCopyrightText: 2019 Roman Gilg <subdiff@gmail.com>
    SPDX-FileCopyrightText: 2026 Morzilla

    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include "state.h"

#include <KQuickConfigModule>

#include <KScreen/Config>
#include <KScreen/Output>

#include <QElapsedTimer>
#include <QPoint>
#include <QProcess>
#include <QTimer>
#include <QVariantMap>

#include <functional>
#include <memory>
#include <optional>

class ConfigHandler;
class OutputModel;

// Settings NG: the page Screens. KDE's own (the output model, the config handler) know what a screen can do and change it;
// here a change acts at once, one that may leave without a picture is on trial (guard.cpp puts it back), any can be undone.
//
// There are two copies of how the screens are: m_seen follows the system, the handler's is what is asked for. While
// something is being changed the second goes first; when all is quiet it is made again from the first.
class KCMKScreen : public KQuickConfigModule
{
    Q_OBJECT

    // "loading", "ready", "none" (no screen at all), "broken" (nobody answers for them)
    Q_PROPERTY(QString state READ state NOTIFY screensChanged)
    // all that are plugged in, the main ones first, those that are off last
    Q_PROPERTY(QVariantList screens READ screens NOTIFY screensChanged)
    Q_PROPERTY(QString chosen READ chosen NOTIFY screensChanged)
    // the one that was chosen has been unplugged: its name
    Q_PROPERTY(QString lost READ lost NOTIFY screensChanged)
    // "beside", "same", "only/NAME", or empty: some other way
    Q_PROPERTY(QString use READ use NOTIFY screensChanged)
    Q_PROPERTY(bool tabletMode READ tabletMode NOTIFY screensChanged)
    Q_PROPERTY(bool lidClosed READ lidClosed NOTIFY screensChanged)
    // the trial: { until (milliseconds; 0: not yet), seen (what is tried is on the screens, and can be kept), back (it is
    // going back), what, name }; empty: there is none
    Q_PROPERTY(QVariantMap question READ question NOTIFY questionChanged)
    // { what, name, number, count, news (another one each time something is added to the step) }
    Q_PROPERTY(QVariantMap undoable READ undoable NOTIFY undoableChanged)
    // "refused", "guard" (without it nothing risky is tried), "back" (it could not go back), "off" (the last one), "wentBack",
    // "unplugged" (it went back because a screen was unplugged), "gone" (all is back but a resolution that is there no more)
    Q_PROPERTY(QString trouble READ trouble NOTIFY troubleChanged)
    Q_PROPERTY(bool xwaylandScales READ xwaylandScales WRITE setXwaylandScales NOTIFY globalChanged)
    Q_PROPERTY(bool tearing READ tearing WRITE setTearing NOTIFY globalChanged)

public:
    explicit KCMKScreen(QObject *parent, const KPluginMetaData &data);
    ~KCMKScreen() override;

    QString state() const;
    QVariantList screens() const;
    QString chosen() const;
    QString lost() const;
    QString use() const;
    bool tabletMode() const;
    bool lidClosed() const;
    QVariantMap question() const;
    QVariantMap undoable() const;
    QString trouble() const;
    bool xwaylandScales() const;
    void setXwaylandScales(bool scales);
    bool tearing() const;
    void setTearing(bool tearing);

    Q_INVOKABLE void choose(const QString &name);
    // one setting of a screen, by the names of screens()
    Q_INVOKABLE void set(const QString &name, const QString &setting, const QVariant &value);
    // a slider is being dragged: all of it is one change, and nothing pulls it back
    Q_INVOKABLE void hold(bool held);
    // where a screen would go if let go at that place of the desk; closer than "snap" it goes on a line of the others
    Q_INVOKABLE QPoint landing(const QString &name, qreal x, qreal y, qreal snap) const;
    Q_INVOKABLE void place(const QString &name, const QPoint &place);
    // one step on the desk; false: there is nowhere to go that way
    Q_INVOKABLE bool step(const QString &name, int x, int y);
    Q_INVOKABLE void useAs(const QString &how);
    // earlier (-1) or later (1) among the screens
    Q_INVOKABLE void order(const QString &name, int by);
    Q_INVOKABLE void identify();

    Q_INVOKABLE void keep();
    Q_INVOKABLE void takeBack();
    Q_INVOKABLE void undo(int number);
    Q_INVOKABLE void dismiss();
    Q_INVOKABLE void retry();

    // another page of the settings (the program is unique: started again with a page, the open window shows it)
    Q_INVOKABLE void openPage(const QString &pluginId);
    Q_INVOKABLE void startHdrCalibrator(const QString &name);

Q_SIGNALS:
    void screensChanged();
    void questionChanged();
    void undoableChanged();
    void troubleChanged();
    void globalChanged();

private Q_SLOTS:
    void lidMoved(const QString &interface, const QVariantMap &changed);

private:
    struct Trial {
        // how all was, and what it has changed, as it was before
        NgScreens::State all;
        NgScreens::State was;
        bool closed = false; // the lid, then
        NgScreens::State left; // what the guard still waits for
        QString what;
        QString name;
        qint64 until = 0;
        bool back = false;
        bool kept = false;
        bool applied = false; // something has changed already
        bool seen = false; // nothing of it is still on its way to the screens
        bool told = false; // one has said no
        bool unplugged = false;
        // the guard is done, and a change is still on its way: how it ended
        std::optional<int> early;
        std::unique_ptr<QProcess> guard;
    };
    struct Step {
        int number = 0;
        QString what;
        QString name;
        NgScreens::State before;
        NgScreens::State after;
        // of the two settings that are no screen's: what it was
        std::optional<bool> own;
        // the dragging it comes from (0: none)
        int drag = 0;
        // when something was last added to it, among all the times
        int news = 0;
    };
    using Change = std::function<bool(const KScreen::OutputPtr &)>;
    using Answer = std::function<void(const QString &error)>;

    void read();
    void adopt(bool fresh = false);
    bool isExpected(const NgScreens::State &seen) const;
    KScreen::ConfigPtr fresh() const;
    void lookAgain();
    void publish();
    void setTrouble(const QString &trouble);
    KScreen::OutputPtr output(const QString &name) const;
    QList<KScreen::OutputPtr> others(const KScreen::OutputPtr &output) const;
    QVariantMap describe(int row) const;
    bool isBusy() const;
    // nothing can be asked for now
    bool isClosed() const;

    // "geometry": the others make room, and close the holes
    void edit(const QString &what, const QString &name, bool geometry, const Change &change, int delay = 0);
    void send();
    void apply(const KScreen::ConfigPtr &target, const NgScreens::State &wanted, const NgScreens::State &mine, const Answer &answer);
    void refused(const QString &error);
    void sent(Step step);
    void startTrial(const NgScreens::State &all, const NgScreens::State &was);
    void startGuard();
    void showTried(bool seen);
    void keepAll();
    void giveBack();
    void hear();
    void trialEnded(int code);
    // the guard waits for a screen: the page goes on, and hears how it ends
    void follow(QProcess *guard, const Step &rest);
    void record(const Step &step, bool merge);
    void globalStep(const QString &what, bool was);
    void readLid();

    KScreen::ConfigPtr m_seen;
    std::unique_ptr<ConfigHandler> m_handler;
    // how the screens were when the handler's copy was made, and what has been changed here since
    NgScreens::State m_real;
    // that alone
    NgScreens::State m_mine;
    int m_reading = 0;
    // the page is not to be believed before the next reading
    bool m_stale = false;
    QVariantList m_screens;
    bool m_broken = false;
    QString m_chosen;
    QString m_lost;
    bool m_lidClosed = false;

    // the change that is under way
    QString m_what;
    QString m_name;
    int m_drag = 0;
    int m_drags = 0;
    bool m_sending = false;
    bool m_again = false;
    bool m_covered = false; // the guard has given the time for it
    bool m_held = false;
    bool m_own = false; // what comes next from the system is the answer to a change made here
    QTimer m_send;
    QTimer m_settle;

    std::unique_ptr<Trial> m_trial;
    QList<Step> m_steps;
    // what the guard could not put back: a step, once it is known how things are
    std::optional<Step> m_rest;
    int m_lastStep = 0;
    int m_news = 0;
    QElapsedTimer m_sinceStep;
    QString m_trouble;
};
