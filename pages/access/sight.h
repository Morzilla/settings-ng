/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QDeadlineTimer>
#include <QHash>
#include <QMap>
#include <QObject>
#include <QStringList>
#include <QTimer>

#include <functional>

class QDBusMessage;

namespace NgAccess
{
// what KWin says of its effects
struct View {
    QStringList known;
    QStringList loaded;
    QStringList active; // at work on the screen now
};

// how some of them are to be; what is not named is left as it is
struct Want {
    QMap<QString, bool> loaded;
    QMap<QString, bool> active;
};

struct Step {
    enum Kind {
        None, // it is all as wanted
        Load,
        Unload,
        Press, // one of KWin's global shortcuts, as if its keys were pressed
    };
    Kind kind = None;
    QString name;
    int times = 1;
    bool operator==(const Step &) const = default;
};

// KWin's name of what does a thing of the page ("" for what is not an effect)
QString effectOf(const QString &what);
Want wantFor(const QString &what, bool on);
// the effects a thing touches, as they are now
Want asNow(const QString &what, const View &view);
// "deaf": the keys to go back to the normal size have been pressed, and nothing came of it
Step nextStep(const Want &want, const View &view, double zoomStep, bool deaf = false);

// The things KWin does to the whole screen, over D-Bus. Loading an effect does not always do something: the zoom, the lens
// and the inverted colours wait for their keys, which are "pressed" here.
class Sight : public QObject
{
    Q_OBJECT
public:
    explicit Sight(QObject *parent = nullptr);

    // "asking", "here", "away" (KWin was here, and is starting again), "none"
    QString state() const;
    const View &view() const;
    bool supports(const QString &effect) const;

    void refresh();
    // works at it until KWin is so, or for that long; asked again meanwhile, both
    void reach(const Want &want, double zoomStep, int patience = 5000);
    void stop();
    bool reaching() const;
    // waits until KWin has read what was written last
    void settle();

    void press(const QString &shortcut, int times = 1);
    void reconfigure(const QString &effect);
    // makes it ring, where the active window is
    void ring();

Q_SIGNALS:
    void changed();
    void reached(bool done);

private:
    void ask(const QString &path, const QString &interface, const QString &method, const QVariantList &arguments, const std::function<void(const QDBusMessage &)> &then = {});
    void askSupport();
    void go();
    void finish(bool done);

    QString m_state;
    View m_view;
    QStringList m_unsupported;
    int m_asking = 0;
    QTimer m_again;
    QTimer m_patience;

    bool m_reaching = false;
    Want m_want;
    double m_zoomStep = 1.2;
    QDeadlineTimer m_until;
    Step m_last;
    QDeadlineTimer m_lastUntil;
    int m_resets = 0;
    QTimer m_next;
};
}
