/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include "computerparts.h"

#include <KQuickConfigModule>

#include <QMap>
#include <QPointer>
#include <QTimer>
#include <QVariantMap>

#include "reader.h"
#include "settings.h"
#include "sight.h"

class QProcess;

// Settings NG, Accessibility. What is turned on acts at once; what changes the whole screen, or speaks, goes back by itself
// unless one keeps it. The things are called as in settings.h.
class NgAccessPage : public KQuickConfigModule
{
    Q_OBJECT
    // what this computer has: a battery, a touchpad…
    Q_PROPERTY(ComputerParts *parts READ parts CONSTANT)
    // whether KWin answers: "asking", "here", "away" (it was here, and is starting again), "none"
    Q_PROPERTY(QString state READ state NOTIFY changed)
    // each thing: whether it is on; and "kind", "holds", "slowDelay", "bounceDelay", "animations" (in hundredths), "pointerSize"
    Q_PROPERTY(QVariantMap values READ values NOTIFY changed)
    // why a thing cannot be turned on, if so: "locked", "missing" (this KWin or this graphics card does not do it),
    // "session" (KWin is not there), "orca", "service" (KDE's service for the reader is not there), "repeat", "slow" or
    // "sticky" (that other thing is on, and the two do not work together)
    Q_PROPERTY(QVariantMap cannot READ cannot NOTIFY changed)
    // on now, in the order of the page
    Q_PROPERTY(QStringList on READ on NOTIFY changed)
    // what is on its way to being so
    Q_PROPERTY(QStringList busy READ busy NOTIFY changed)
    // the keys of "zoomIn", "zoomOut", "zoomReset", "invert", "reader", as lists of names; empty if there are none
    Q_PROPERTY(QVariantMap keys READ keys NOTIFY changed)
    // a voice for the screen reader was found
    Q_PROPERTY(bool voice READ voice NOTIFY changed)
    // a key held down goes on writing: without that, slow keys never write
    Q_PROPERTY(bool repeats READ repeats NOTIFY changed)
    // "what", "until" (milliseconds; 0: not on yet), "back" (it is going back); empty: nothing asked
    Q_PROPERTY(QVariantMap question READ question NOTIFY questionChanged)
    // the last thing that went another way than asked: "what", "why": "write", "failed", "time" (nobody answered)
    Q_PROPERTY(QVariantMap trouble READ trouble NOTIFY troubleChanged)

public:
    NgAccessPage(QObject *parent, const KPluginMetaData &data);
    ~NgAccessPage() override;

    QString state() const;
    QVariantMap values() const;
    QVariantMap cannot() const;
    QStringList on() const;
    QStringList busy() const;
    QVariantMap keys() const;
    bool voice() const;
    bool repeats() const;
    QVariantMap question() const;
    QVariantMap trouble() const;

    Q_INVOKABLE void turn(const QString &what, bool on);
    // of the correction of the colours; it turns it on too
    Q_INVOKABLE void setKind(int kind);
    Q_INVOKABLE void setDelay(const QString &what, int milliseconds);
    Q_INVOKABLE void setAnimations(int hundredths);
    Q_INVOKABLE void zoom(bool more);
    Q_INVOKABLE void ring();
    Q_INVOKABLE void keep();
    Q_INVOKABLE void takeBack();
    Q_INVOKABLE void dismiss();
    Q_INVOKABLE void refresh();
    // what KWin does is only known by asking: again and again, while the page is in sight
    Q_INVOKABLE void watch(bool seen);
    Q_INVOKABLE void openPage(const QString &pluginId, const QString &argument = {});
    ComputerParts *parts() const;

Q_SIGNALS:
    void changed();
    void questionChanged();
    void troubleChanged();
    // what has been asked for did not come to be: the controls show again how things are
    void settle();

private:
    bool isOn(const QString &what) const;
    QString why(const QString &what) const;
    void takeSettings();
    void readFiles();
    bool write(const QString &what, const QList<NgAccess::Entry> &entries);
    void carryOut(const QString &what, bool on);
    void ask(const QString &what);
    void answer(const QByteArray &word);
    bool inTime() const;
    void noteLate();
    bool sayKind(int kind);
    void ended(int code);
    void failed(const QString &what, bool wanted);
    void setTrouble(const QString &what, const QString &why);

    NgAccess::Sight m_sight;
    Reader m_reader;
    NgAccess::Settings m_settings;
    // how long the animations were before there were none
    double m_motion = 1;
    // the kind the correction is to be turned on with (-1: the one there is)
    int m_kind = -1;
    // on their way
    QMap<QString, bool> m_wanted;
    QTimer m_soon;
    QTimer m_look;
    QVariantMap m_keys;
    bool m_orca = false;
    bool m_voice = false;

    QVariantMap m_question;
    QPointer<QProcess> m_guard;
    // as things were before the trial, should the guard not do it
    QList<NgAccess::Kept> m_kept;
    NgAccess::Want m_before;
    // something was written when the guard may have gone already
    bool m_late = false;
    QVariantMap m_trouble;
};
