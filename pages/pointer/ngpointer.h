/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include "computerparts.h"

#include <KQuickConfigModule>

#include <QDBusError>
#include <QDBusMessage>
#include <QHash>
#include <QPointer>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include <functional>

#include "devices.h"

class QProcess;

// Settings NG, Mouse & touchpad: the pointing devices as KWin describes them on the session bus. What is set there acts
// at once, and KWin keeps it by itself. A property is called as KWin calls it; a kind of device "touchpad", "mouse" or
// "stick".
class NgPointer : public KQuickConfigModule
{
    Q_OBJECT
    // what this computer has: a battery, a touchpad…
    Q_PROPERTY(ComputerParts *parts READ parts CONSTANT)
    // "asking" (the first answer has not come), "here", "away" (KWin was here, and is starting again), "none" (this
    // session has no such interface: X11, another compositor)
    Q_PROPERTY(QString state READ state NOTIFY changed)
    // for each kind: "there", "which" (tells the devices a change goes to from any others), "names" (of its devices, in one string), "held" (it scrolls with a button held); "can", "values", "standard" and
    // "mixed" (its devices differ) by property
    Q_PROPERTY(QVariantMap touchpad READ touchpad NOTIFY changed)
    Q_PROPERTY(QVariantMap mouse READ mouse NOTIFY changed)
    Q_PROPERTY(QVariantMap stick READ stick NOTIFY changed)
    // the devices of a kind, when there are several to choose among: "id", "name"; and the chosen one's id, "" for all
    Q_PROPERTY(QVariantMap several READ several NOTIFY severalChanged)
    Q_PROPERTY(QVariantMap chosen READ chosen NOTIFY changed)
    // the device that was chosen and is not connected now, by kind: its name. It is chosen again when it comes back.
    Q_PROPERTY(QVariantMap missing READ missing NOTIFY changed)
    // there is a mouse that puts to rest what rests with a mouse
    Q_PROPERTY(bool mouseThere READ mouseThere NOTIFY changed)
    // no device at all answers to the hand
    Q_PROPERTY(bool stranded READ stranded NOTIFY changed)
    // "kind", "property", "until" (milliseconds): it goes back to how it was unless one keeps it; "mouse":
    // what is left is a mouse (or another touchpad, or stick); empty: nothing asked
    Q_PROPERTY(QVariantMap question READ question NOTIFY questionChanged)
    // the last thing that went another way than asked: "kind", "property", "why": "failed" (KWin did not do it),
    // "alone" (one would be left without a pointer), "time" (nobody answered), "gone" (the other pointer left
    // meanwhile), "lost" (the one in question did)
    Q_PROPERTY(QVariantMap trouble READ trouble NOTIFY troubleChanged)

public:
    NgPointer(QObject *parent, const KPluginMetaData &data);
    ~NgPointer() override;

    QString state() const;
    QVariantMap touchpad() const;
    QVariantMap mouse() const;
    QVariantMap stick() const;
    QVariantMap several() const;
    QVariantMap chosen() const;
    QVariantMap missing() const;
    bool mouseThere() const;
    bool stranded() const;
    QVariantMap question() const;
    QVariantMap trouble() const;

    Q_INVOKABLE void set(const QString &kind, const QString &property, const QVariant &value);
    Q_INVOKABLE void choose(const QString &kind, const QString &id);
    Q_INVOKABLE void keep();
    Q_INVOKABLE void takeBack();
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void openPage(const QString &pluginId);
    ComputerParts *parts() const;

Q_SIGNALS:
    void changed();
    void severalChanged();
    void questionChanged();
    void troubleChanged();
    // what has been asked for did not come to be: the controls show again how things are
    void settle();

private Q_SLOTS:
    void deviceAdded(const QString &sysName);
    void deviceRemoved(const QString &sysName);
    void propertiesChanged(const QDBusMessage &message);

private:
    using Key = std::pair<QString, QString>; // (device, property)
    struct Write {
        QVariant wanted;
        QVariant sent;
        QString kind;
        bool busy = false;
    };

    void read();
    void readDevices(int mine, const QStringList &sysNames);
    void unreadable(const QDBusError &error);
    void picture();
    QVariantMap pictureOf(NgPointers::Kind kind) const;
    // the devices of a kind that a change goes to
    QStringList targets(NgPointers::Kind kind) const;
    const NgPointers::Device *device(const QString &sysName) const;
    // as KWin says it, or as it has just been asked to be
    QVariant value(const NgPointers::Device &device, const QString &property) const;
    // the devices as one can count on them: what takes a pointer away counts from when it is asked, what gives it back
    // from when it is done
    QList<NgPointers::Device> sure() const;

    void write(const QString &sysName, const QString &kind, const QString &property, const QVariant &value);
    void send(const Key &key);
    void verify(const Key &key);
    void written(const Key &key, const QVariant &now);
    void notWritten(const Key &key, const QDBusError &error);
    void call(const QString &path, const QString &method, const QVariantList &arguments, const std::function<void(const QDBusMessage &)> &then);

    void ask(const QString &kind, const QString &property, const QVariant &value, const QStringList &sysNames);
    void endQuestion(bool kept = false);
    void setTrouble(const QString &kind, const QString &property, const QString &why);

    QString m_state;
    QList<NgPointers::Device> m_devices;
    int m_reading = 0;
    QTimer m_readSoon;
    QTimer m_patience;
    QMap<Key, Write> m_writes;
    QHash<QString, NgPointers::Entry> m_chosen;
    QVariantMap m_pictures;
    QVariantMap m_several;
    bool m_stranded = false;

    QVariantMap m_question;
    QStringList m_questionOf;
    // one of them has been unplugged meanwhile
    bool m_questionLost = false;
    QVariant m_before;
    // the property that this page is giving back because the guard could not
    QString m_late;
    QPointer<QProcess> m_guard;
    QVariantMap m_trouble;
};
