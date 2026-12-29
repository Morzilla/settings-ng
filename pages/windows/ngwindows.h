/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include "edges.h"
#include "effects.h"
#include "kwinlink.h"
#include "layouts.h"
#include "rules.h"

#include <KQuickConfigModule>

#include <QHash>
#include <QProcess>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include <optional>

// Settings NG's page for how windows, desktops, corners and Alt+Tab behave. It writes KWin's settings one key at a time and
// tells it; the desktops, which only KWin can change, are asked of it. Each change has its undo.
class NgWindowsPage : public KQuickConfigModule
{
    Q_OBJECT
    // see NgWindows::Settings; and "wobbly", "dim", "blur": as KWin has them now, when it answers
    Q_PROPERTY(QVariantMap values READ values NOTIFY changed)
    // what an administrator has fixed
    Q_PROPERTY(QStringList locked READ locked NOTIFY changed)
    // the last three that cannot be turned on or off, and why: see NgWindows::hindrance
    Q_PROPERTY(QVariantMap hindered READ hindered NOTIFY changed)
    // see KWinLink::state
    Q_PROPERTY(QString kwin READ kwin NOTIFY changed)
    // as maps: "id", "name", "here" (it is the one in use)
    Q_PROPERTY(QVariantList desktops READ desktops NOTIFY changed)
    Q_PROPERTY(int rows READ rows NOTIFY changed)
    // for each place, as KWin counts them: "action", "others" (how many more there are), "asleep", "locked"
    Q_PROPERTY(QVariantList corners READ corners NOTIFY changed)
    // as maps: "id", "name" (see NgWindows::Action), "on", "locked"
    Q_PROPERTY(QVariantList actions READ actions NOTIFY changed)
    // as maps: "id", "name"
    Q_PROPERTY(QVariantList layouts READ layouts NOTIFY changed)
    Q_PROPERTY(bool canTry READ canTry CONSTANT)
    // the list whose sample did not start; empty: none
    Q_PROPERTY(QString untried READ untried NOTIFY changed)
    // the keys to press, by action: "left", "right", "up", "down", "grid", "tab"; a list for each, empty: none
    Q_PROPERTY(QVariantMap keys READ keys NOTIFY changed)
    // the last change that can be undone: "number", "what", "value", "name", "count"; empty: none
    Q_PROPERTY(QVariantMap undoable READ undoable NOTIFY changed)
    // "place" ("open", "windows", "desktops", "corners", "tabs", "motion", "undo") and "what": "write", "locked", "kwin" (it did
    // not do it), "unsure" and "mixed" (see KWinLink::Answer), "effect" (it cannot, and all is as before), "half" (not all of it
    // is), "late" (the effect follows when KWin answers), "few" (desktops, for the rows of before), "rows" (they alone are not back)
    Q_PROPERTY(QVariantMap error READ error NOTIFY changed)
    Q_PROPERTY(int mostDesktops READ mostDesktops CONSTANT)

public:
    NgWindowsPage(QObject *parent, const KPluginMetaData &data);
    ~NgWindowsPage() override;

    QVariantMap values() const;
    QStringList locked() const;
    QVariantMap hindered() const;
    QString kwin() const;
    QVariantList desktops() const;
    int rows() const;
    QVariantList corners() const;
    QVariantList actions() const;
    QVariantList layouts() const;
    bool canTry() const;
    QString untried() const;
    QVariantMap keys() const;
    QVariantMap undoable() const;
    QVariantMap error() const;
    int mostDesktops() const;

    Q_INVOKABLE void set(const QString &what, const QVariant &value);
    Q_INVOKABLE void setCorner(int place, const QString &action);

    // the id of the new one
    Q_INVOKABLE QString addDesktop();
    // empty: KWin's own name for its place. False: KWin did not do it, or did not say
    Q_INVOKABLE bool renameDesktop(const QString &id, const QString &name);
    // a name being typed: it is given if the page goes meanwhile. No id: nothing is
    Q_INVOKABLE void keepName(const QString &id = {}, const QString &name = {});
    Q_INVOKABLE void removeDesktop(const QString &id);
    Q_INVOKABLE void setRows(int rows);

    // KWin's own sample of a list for Alt+Tab, with pretend windows; it goes away with a key or a click elsewhere
    Q_INVOKABLE void tryLayout(const QString &id);

    // "number": of the change one was shown; if it is not the last any more, nothing is done
    Q_INVOKABLE void undo(int number);
    Q_INVOKABLE void dismissError();
    Q_INVOKABLE void openPage(const QString &pluginId) const;

public Q_SLOTS:
    void refresh();

Q_SIGNALS:
    void changed();

private:
    // something asked of KWin about a desktop
    struct Desk {
        enum Kind {
            Added,
            Renamed,
            Removed,
            Rows,
        };
        Kind kind;
        QString id;
        QString before; // its name
        QString after;
        int position = 0;
        int rowsBefore = 1;
        int rowsAfter = 1;
    };
    struct Change {
        QString what;
        QString value;
        QString name;
        QString place; // where it was made
        NgWindows::Steps keys;
        std::optional<Desk> desk;
        // of KWin's effects: these off, this one on
        QStringList off = {};
        QString on = {};
        int number = 0;
    };
    // asked of KWin, which did not answer
    struct Awaited {
        Change change;
        QList<NgWindows::Desktop> before; // what there was
        bool undoing = false; // it was the undo of a desktop that was removed
    };

    void readFiles();
    QList<NgWindows::Effect> effects(const QString &what) const;
    void turnEffect(const QString &what, bool on);
    // KWin turns them off and on, now or when it answers again. What went wrong; empty: nothing
    QString turnNow(const QString &what, const NgWindows::Turn &turn);
    void tell(const NgWindows::Steps &steps);
    // what came of a change asked of KWin. True: it is done
    bool became(NgWindows::KWinLink::Answer answer, const Change &change, const QList<NgWindows::Desktop> &before = {});
    // what went wrong, as in "error"; empty: nothing
    QString undoDesk(const Change &change);
    // the desktop that was removed is there again, with another id
    QString putBack(const Desk &desk, const QString &id);
    // now, and what was awaited with it. False: KWin does not answer
    bool look();
    // KWin answers again: what it had not said, and what it has not heard
    void settle();
    void drop(int number);
    // what somebody else has changed since is not ours to take back
    void forget();
    void done(const Change &change);
    void failed(const QString &place, const QString &what);
    // the effect behind an action, if any, is one this computer can show
    bool works(const QString &id) const;
    QString defaultName(int position) const;
    // for a new one: KWin's own, unless another has it already
    QString freeName(int position) const;
    int indexOf(const QString &id) const;
    void endSample();

    NgWindows::KWinLink m_kwin;
    NgWindows::Settings m_settings;
    QList<NgWindows::Action> m_actions;
    std::array<NgWindows::Corner, NgWindows::Places> m_corners;
    QList<NgWindows::Layout> m_layouts;
    QVariantMap m_keys;
    QVariantMap m_error;
    // the oldest first. (They outlive the page, which goes when one looks at another)
    static inline QList<Change> s_changes;
    static inline int s_number = 0;
    static inline std::optional<Awaited> s_awaited;
    static inline QHash<QString, NgWindows::Turn> s_late;
    QTimer m_soon;
    QProcess m_sample;
    QString m_sampler;
    QString m_sampled;
    QString m_untried;
    std::pair<QString, QString> m_typed; // a desktop's id and its name to be
};
