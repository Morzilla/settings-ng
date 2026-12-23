/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include "keyrules.h"
#include "kwinkeyboard.h"

#include <KQuickConfigModule>

#include <QHash>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include <functional>

// Settings NG's page for the keyboard: its languages as KWin has them, the ways to change from one to the other, the
// accents, what a key does while it is held down. Opening it only reads. What is chosen is written at once, a few keys at
// a time, as KDE's own page writes it.
class NgKeyboard : public KQuickConfigModule
{
    Q_OBJECT
    // "asking", "here", "away" (KWin was there: it is starting again), "none" (nobody here goes by these settings)
    Q_PROPERTY(QString state READ state NOTIFY changed)
    // { id, code, variant, label, name, note, broken (there is no such layout any more), spare (past the ones KWin takes) }
    Q_PROPERTY(QVariantList layouts READ layouts NOTIFY changed)
    // the one in use; -1: none of them (one of the first is broken), or it is not known
    Q_PROPERTY(int current READ current NOTIFY changed)
    // the user has chosen none: they are the computer's own
    Q_PROPERTY(bool fromSystem READ fromSystem NOTIFY changed)
    Q_PROPERTY(int most READ most CONSTANT)
    // what the keyboard writes in, when it cannot be the user's own list
    Q_PROPERTY(QString instead READ instead NOTIFY changed)
    // none of the languages in use writes the letters from a to z: a password with them cannot be typed where the screen is
    // locked, which has these same ones. And the one that "addLatin" would add
    Q_PROPERTY(bool noLatin READ noLatin NOTIFY changed)
    Q_PROPERTY(QString latinName READ latinName NOTIFY changed)
    // the layout of the login screen, if it is known and is not the first of these
    Q_PROPERTY(QString loginName READ loginName NOTIFY changed)

    // all the options in force, joined: "keys" goes by them
    Q_PROPERTY(QString options READ options NOTIFY changed)
    // the options as xkb calls them ("grp:alt_shift_toggle"; several joined), and as its list does; empty: none
    Q_PROPERTY(QString switchKeys READ switchKeys NOTIFY changed)
    Q_PROPERTY(QString switchKeysName READ switchKeysName NOTIFY changed)
    Q_PROPERTY(QString composeKey READ composeKey NOTIFY changed)
    Q_PROPERTY(QString composeKeyName READ composeKeyName NOTIFY changed)
    // "", "escape", "ctrl", "none", or the options
    Q_PROPERTY(QString capsLock READ capsLock NOTIFY changed)
    Q_PROPERTY(QString capsLockName READ capsLockName NOTIFY changed)
    // "", "compose", "grp" or "other"
    Q_PROPERTY(QString capsLockTakenBy READ capsLockTakenBy NOTIFY changed)
    // the signs that cannot be written any more if the right Alt is the one for the accents, in the language in use, or in
    // the first that has some; and which one it is
    Q_PROPERTY(QStringList altGrSigns READ altGrSigns NOTIFY changed)
    Q_PROPERTY(QString altGrName READ altGrName NOTIFY changed)
    // "Global", "Window", "WinClass" (each program), "Desktop"
    Q_PROPERTY(QString switchMode READ switchMode NOTIFY changed)
    // KWin's own shortcut to go to the next one, as the caps to press; empty: it has none
    Q_PROPERTY(QStringList nextKeys READ nextKeys NOTIFY changed)
    // a panel has the button with the letters of the layout
    Q_PROPERTY(bool panelButton READ panelButton NOTIFY changed)

    // "repeat", "nothing", or "accent" (it offers the accents)
    Q_PROPERTY(QString held READ held NOTIFY changed)
    Q_PROPERTY(int delay READ delay NOTIFY changed)
    Q_PROPERTY(double rate READ rate NOTIFY changed)
    // 0: on, 1: off, 2: as it was
    Q_PROPERTY(int numLock READ numLock NOTIFY changed)

    // fixed by who manages the computer (NgKeyRules::Settings)
    Q_PROPERTY(QStringList locked READ locked NOTIFY changed)
    // "" or { place, what: "write" (it could not be written) or "unheard" (written, but KWin has something else) }
    Q_PROPERTY(QVariantMap error READ error NOTIFY changed)
    // the last change, if it can be undone: { place: the card, what: "added", "removed", "moved", "keys"…, name,
    // count: how many there are, one before the other }
    Q_PROPERTY(QVariantMap undoable READ undoable NOTIFY changed)

public:
    NgKeyboard(QObject *parent, const KPluginMetaData &data);
    ~NgKeyboard() override;

    QString state() const;
    QVariantList layouts() const;
    int current() const;
    bool fromSystem() const;
    int most() const;
    QString instead() const;
    bool noLatin() const;
    QString latinName() const;
    QString options() const;
    QString loginName() const;
    QString switchKeys() const;
    QString switchKeysName() const;
    QString composeKey() const;
    QString composeKeyName() const;
    QString capsLock() const;
    QString capsLockName() const;
    QString capsLockTakenBy() const;
    QStringList altGrSigns() const;
    QString altGrName() const;
    QString switchMode() const;
    QStringList nextKeys() const;
    bool panelButton() const;
    QString held() const;
    int delay() const;
    double rate() const;
    int numLock() const;
    QStringList locked() const;
    QVariantMap error() const;
    QVariantMap undoable() const;

    // what can be added, best first: { id, code, variant, name, note, there (it is in the list) }
    Q_INVOKABLE QVariantList find(const QString &text) const;
    // four rows of keys: { code, plain, shift, altGr, altGrShift }, each with "text" and "waits"
    Q_INVOKABLE QVariantList keys(const QString &code, const QString &variant) const;

    Q_INVOKABLE void use(int index);
    Q_INVOKABLE bool add(const QString &code, const QString &variant);
    // never the last one
    Q_INVOKABLE bool remove(int index);
    // without this one there would be no way left to write from a to z
    Q_INVOKABLE bool isOnlyLatin(int index) const;
    // the computer's own, or English
    Q_INVOKABLE bool addLatin();
    Q_INVOKABLE bool move(int from, int to);
    // moved so, none of those in use would write from a to z any more
    Q_INVOKABLE bool isLatinLostMoving(int from, int to) const;
    // the ones that do not exist go; if there is no other, the computer's own takes their place
    Q_INVOKABLE bool mend();
    Q_INVOKABLE bool setSwitchKeys(const QString &option);
    Q_INVOKABLE bool setSwitchMode(const QString &mode);
    Q_INVOKABLE bool setComposeKey(const QString &option);
    Q_INVOKABLE bool setCapsLock(const QString &what);
    Q_INVOKABLE bool setHeld(const QString &held);
    Q_INVOKABLE void setDelay(int delay);
    Q_INVOKABLE void setRate(double rate);
    Q_INVOKABLE bool setNumLock(int numLock);

    Q_INVOKABLE bool undo();
    Q_INVOKABLE void dismissError();
    Q_INVOKABLE void openPage(const QString &pluginId);

public Q_SLOTS:
    void refresh();

Q_SIGNALS:
    void changed();
    // a control is to say again how things are
    void settle();

private:
    struct Undo {
        QString place;
        QString what;
        QString name;
        NgKeyRules::Words before;
        QString inUse;
    };

    void readFiles();
    // reads the files again, that may have changed a moment ago; false: the languages are not the ones one was seeing
    bool sameLayouts();
    void readRest();
    void askLogin();
    // the list to start from: the user's, or the computer's own
    QList<NgKeyRules::Unit> computers() const;
    void look();
    QString nameOf(const NgKeyRules::Unit &unit) const;
    QString currentId() const;
    NgKeyRules::Unit latin() const;
    // writes with "how", and keeps what was there for "Undo"
    bool change(const QString &place, const QString &what, const QString &name, const std::function<bool()> &how);
    bool changeUnits(const QString &what, const QString &name, const QList<NgKeyRules::Unit> &units);
    void failed(const QString &place, const QString &what);
    // after KWin has read again it starts from the first layout: back to the one that was in use
    void keep(const QString &id);
    void takeUp();
    // KWin has read again, and is at the one that was in use
    bool isBack() const;
    // goes to the one that was clicked
    void go();
    bool heard() const;
    bool isAt(int place, const NgKeyRules::Unit &unit) const;
    // where KWin has it now, whatever the order here; -1: it has not
    int placeOf(const QString &id) const;
    // which one KWin has there
    QString idAt(int place) const;
    bool writeHeld(const QString &place, const QString &key, const QString &value);
    bool flush();

    KWinKeyboard m_kwin;
    NgKeyRules::System m_system;
    NgKeyRules::Settings m_settings;
    NgKeyRules::Words m_words;
    QList<NgKeyRules::Unit> m_units;
    QVariantList m_layouts;
    int m_current = -1;
    QString m_instead;
    // one of the first does not exist: KWin goes by none of them
    bool m_broken = false;
    NgKeyRules::Unit m_login;
    // for each language, what the right Alt alone writes
    QList<QStringList> m_lost;
    QStringList m_altGrSigns;
    QString m_altGrName;
    QString m_altGrOf;
    QStringList m_nextKeys;
    bool m_panelButton = false;
    QMap<QString, QString> m_toWrite;
    QList<Undo> m_undo;
    QVariantMap m_error;
    QString m_keep;
    // KWin is to read again what was written
    bool m_due = false;
    int m_waited = 0;
    QString m_wanted;
    QTimer m_keeping;
    QTimer m_soon;
    QTimer m_later;
    QTimer m_unheard;
    mutable QHash<QString, QVariantList> m_keys;
};
