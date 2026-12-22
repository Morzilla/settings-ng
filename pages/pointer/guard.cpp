/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// ng-settings-pointer-guard PROPERTY BACK SECONDS (SYSNAME NAME)...
//
// The page "Mouse & touchpad" starts this before it turns off a pointer that one may be left without. It says "ready",
// then waits for "keep" on its input; after the given seconds, or as soon as the page is gone (closed, or crashed: its
// end of the pipe closes), it sets the property back. The page may also be killed together with its child processes: the
// work is done in a process of its own.

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusReply>
#include <QDBusVariant>
#include <QDeadlineTimer>
#include <QSocketNotifier>
#include <QTimer>

#include <cstdio>

#include <csignal>
#include <sys/signalfd.h>
#include <sys/wait.h>
#include <unistd.h>

using namespace Qt::StringLiterals;

namespace
{
constexpr auto Service = "org.kde.KWin"_L1;
constexpr auto Path = "/org/kde/KWin/InputDevice"_L1;
constexpr auto Interface = "org.kde.KWin.InputDevice"_L1;

QVariant get(const QString &path, const QString &interface, const QString &property)
{
    auto message = QDBusMessage::createMethodCall(Service, path, u"org.freedesktop.DBus.Properties"_s, u"Get"_s);
    message << interface << property;
    const QDBusReply<QDBusVariant> reply = QDBusConnection::sessionBus().call(message, QDBus::Block, 1500);
    return reply.isValid() ? reply.value().variant() : QVariant();
}

QString pathOf(const QString &sysName)
{
    return Path + u'/' + sysName;
}

QString nameOf(const QString &sysName)
{
    return get(pathOf(sysName), Interface, u"name"_s).toString().simplified();
}

struct Pointer {
    QString sysName;
    QString name;
    bool back = false;
};

class Guard : public QObject
{
    Q_OBJECT
public:
    QString property;
    bool value = true;
    QList<Pointer> pointers;

    void giveBack()
    {
        if (!m_giving) {
            m_giving = true;
            m_until.setRemainingTime(90000);
            attempt();
        }
    }

private:
    // (KWin may be starting again just now, and the device have another number then)
    void attempt()
    {
        bool all = true;
        for (Pointer &pointer : pointers) {
            if (!pointer.back) {
                pointer.back = set(pointer);
                all = all && pointer.back;
            }
        }
        if (all || m_until.hasExpired()) {
            QCoreApplication::exit(all ? 0 : 1);
        } else {
            QTimer::singleShot(500, this, &Guard::attempt);
        }
    }

    bool set(const Pointer &pointer) const
    {
        QString sysName = pointer.sysName;
        if (nameOf(sysName) != pointer.name) {
            const QStringList all = get(Path, u"org.kde.KWin.InputDeviceManager"_s, u"devicesSysNames"_s).toStringList();
            const auto found = std::find_if(all.cbegin(), all.cend(), [&pointer](const QString &other) {
                return nameOf(other) == pointer.name;
            });
            if (found == all.cend()) {
                return false;
            }
            sysName = *found;
        }
        auto message = QDBusMessage::createMethodCall(Service, pathOf(sysName), u"org.freedesktop.DBus.Properties"_s, u"Set"_s);
        message << QString(Interface) << property << QVariant::fromValue(QDBusVariant(value));
        QDBusConnection::sessionBus().call(message, QDBus::Block, 1500);
        const QVariant now = get(pathOf(sysName), Interface, property);
        return now.isValid() && now.toBool() == value;
    }

    bool m_giving = false;
    QDeadlineTimer m_until;
};
}

int main(int argc, char **argv)
{
    sigset_t endings;
    sigemptyset(&endings);
    for (const int ending : {SIGTERM, SIGINT, SIGHUP}) {
        sigaddset(&endings, ending);
    }
    if (const pid_t child = fork(); child > 0) {
        // (the page kills this one when it closes: the other goes on)
        close(STDIN_FILENO);
        int status = 0;
        waitpid(child, &status, 0);
        return WIFEXITED(status) ? WEXITSTATUS(status) : 1;
    } else if (child < 0) {
        return 2;
    }
    setsid();
    signal(SIGPIPE, SIG_IGN);
    sigprocmask(SIG_BLOCK, &endings, nullptr);

    QCoreApplication app(argc, argv);
    const QStringList arguments = app.arguments();
    if (arguments.size() < 6 || arguments.size() % 2 != 0) {
        return 2;
    }
    Guard guard;
    guard.property = arguments[1];
    guard.value = arguments[2] == "true"_L1;
    for (int i = 4; i + 1 < arguments.size(); i += 2) {
        guard.pointers.append({arguments[i], arguments[i + 1]});
        // (nobody can be given back what cannot even be read)
        if (nameOf(arguments[i]) != arguments[i + 1]) {
            return 2;
        }
    }

    QSocketNotifier input(STDIN_FILENO, QSocketNotifier::Read);
    QObject::connect(&input, &QSocketNotifier::activated, &guard, [&input, &guard] {
        char text[64];
        const auto size = read(STDIN_FILENO, text, sizeof text);
        if (size > 0 && QByteArrayView(text, size).contains("keep")) {
            QCoreApplication::exit(0);
        } else if (size <= 0) {
            input.setEnabled(false);
            guard.giveBack();
        }
    });
    const int ended = signalfd(-1, &endings, SFD_CLOEXEC | SFD_NONBLOCK);
    QSocketNotifier stopped(ended, QSocketNotifier::Read);
    QObject::connect(&stopped, &QSocketNotifier::activated, &guard, [&stopped, &guard] {
        stopped.setEnabled(false);
        guard.giveBack();
    });
    QTimer::singleShot(qBound(1, arguments[3].toInt(), 120) * 1000, &guard, &Guard::giveBack);

    std::puts("ready");
    std::fflush(stdout);
    return app.exec();
}

#include "guard.moc"
