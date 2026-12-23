/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// ng-settings-pointer-guard PROPERTY BACK SECONDS (SYSNAME NAME)...
//
// The page "Mouse & touchpad" starts this before it turns off a pointer that one may be left without. It says "ready" and
// until when (milliseconds), then waits for "keep" on its input; at that time, or as soon as the page is gone (closed, or
// crashed: its end of the pipe closes), it sets the property back. A device that is unplugged then is waited for
// ("waiting"), as long as the session lasts. It ends with 0 if all is back, 3 if it was told to keep in time.
// The page may also be killed together with its child processes: the work is done in a process of its own.

#include <KConfig>
#include <KConfigGroup>

#include <QCoreApplication>
#include <QDateTime>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusReply>
#include <QDBusVariant>
#include <QDeadlineTimer>
#include <QSocketNotifier>
#include <QTimer>

#include <algorithm>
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
constexpr auto Manager = "org.kde.KWin.InputDeviceManager"_L1;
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

struct Pointer {
    QString sysName;
    // as KWin tells its settings from those of others (two of the same make share them)
    QStringList identity;
    bool back = false;
};

// (vendor, product, name; empty: it is not there)
QStringList identityOf(const QString &sysName)
{
    const QString name = get(pathOf(sysName), Interface, u"name"_s).toString();
    if (name.isEmpty()) {
        return {};
    }
    return {QString::number(get(pathOf(sysName), Interface, u"vendor"_s).toUInt()), QString::number(get(pathOf(sysName), Interface, u"product"_s).toUInt()), name};
}

class Guard : public QObject
{
    Q_OBJECT
public:
    QString property;
    bool value = true;
    QList<Pointer> pointers;

    Guard()
    {
        m_again.setSingleShot(true);
        connect(&m_again, &QTimer::timeout, this, &Guard::attempt);
        QDBusConnection::sessionBus().connect(Service, Path, Manager, u"deviceAdded"_s, this, SLOT(added()));
    }

    void giveBack()
    {
        if (!m_giving) {
            m_giving = true;
            m_until.setRemainingTime(90000);
            attempt();
        }
    }

    // (once it has begun to give back, it goes through with it: half of them would be left off)
    void keep()
    {
        if (!m_giving) {
            QCoreApplication::exit(Kept);
        }
    }

    // the session ends, or somebody wants this gone
    void end()
    {
        m_ending = true;
        if (m_giving) {
            attempt();
        } else {
            giveBack();
        }
    }

private Q_SLOTS:
    void added()
    {
        if (m_giving) {
            m_again.start(200);
        }
    }

private:
    enum class Outcome {
        Back,
        Away, // it is not plugged in
        Not,
    };
    static constexpr int Kept = 3;

    // (KWin may be starting again just now, and the device have another number then)
    void attempt()
    {
        bool away = false;
        bool not_ = false;
        for (Pointer &pointer : pointers) {
            if (!pointer.back) {
                const Outcome outcome = set(pointer);
                pointer.back = outcome == Outcome::Back;
                away = away || outcome == Outcome::Away;
                not_ = not_ || outcome == Outcome::Not;
            }
        }
        if (!away && !not_) {
            QCoreApplication::exit(0);
        } else if (not_) {
            if (m_until.hasExpired()) {
                QCoreApplication::exit(1);
            } else {
                m_again.start(500);
            }
        } else {
            // only what is unplugged is missing: it is turned on when it returns, in this session by this program, in a
            // later one by what is written down here
            if (!m_waiting) {
                m_waiting = true;
                writeDown();
                std::puts("waiting");
                std::fflush(stdout);
            }
            if (m_ending || !QDBusConnection::sessionBus().isConnected()) {
                QCoreApplication::exit(1);
            } else {
                // (KWin says when one is plugged in; the long wait is for a KWin that has started again)
                m_again.start(m_until.hasExpired() ? 30000 : 500);
            }
        }
    }

    Outcome set(Pointer &pointer)
    {
        const auto taken = [this, &pointer](const QString &sysName) {
            return std::any_of(pointers.cbegin(), pointers.cend(), [&](const Pointer &other) {
                return &other != &pointer && other.back && other.sysName == sysName;
            });
        };
        if (taken(pointer.sysName) || identityOf(pointer.sysName) != pointer.identity) {
            const QVariant all = get(Path, Manager, u"devicesSysNames"_s);
            if (!all.isValid()) {
                return Outcome::Not;
            }
            const QStringList sysNames = all.toStringList();
            const auto found = std::find_if(sysNames.cbegin(), sysNames.cend(), [&](const QString &other) {
                return !taken(other) && identityOf(other) == pointer.identity;
            });
            if (found == sysNames.cend()) {
                return Outcome::Away;
            }
            pointer.sysName = *found;
        }
        auto message = QDBusMessage::createMethodCall(Service, pathOf(pointer.sysName), u"org.freedesktop.DBus.Properties"_s, u"Set"_s);
        message << QString(Interface) << property << QVariant::fromValue(QDBusVariant(value));
        QDBusConnection::sessionBus().call(message, QDBus::Block, 1500);
        const QVariant now = get(pathOf(pointer.sysName), Interface, property);
        return now.isValid() && now.toBool() == value ? Outcome::Back : Outcome::Not;
    }

    // where KWin keeps it, for the next time it starts
    void writeDown() const
    {
        KConfig config(u"kcminputrc"_s, KConfig::SimpleConfig);
        for (const Pointer &pointer : pointers) {
            if (!pointer.back) {
                KConfigGroup group = config.group(u"Libinput"_s);
                for (const QString &part : pointer.identity) {
                    group = group.group(part);
                }
                group.writeEntry(QString(property.at(0).toUpper() + property.mid(1)), value);
            }
        }
        config.sync();
    }

    bool m_giving = false;
    bool m_waiting = false;
    bool m_ending = false;
    QDeadlineTimer m_until;
    QTimer m_again;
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
        const QStringList identity = identityOf(arguments[i]);
        // (nobody can be given back what cannot even be read)
        if (identity.isEmpty() || identity.last().simplified() != arguments[i + 1]) {
            return 2;
        }
        guard.pointers.append({arguments[i], identity});
    }

    QSocketNotifier input(STDIN_FILENO, QSocketNotifier::Read);
    QObject::connect(&input, &QSocketNotifier::activated, &guard, [&input, &guard] {
        char text[64];
        const auto size = read(STDIN_FILENO, text, sizeof text);
        if (size > 0 && QByteArrayView(text, size).contains("keep")) {
            guard.keep();
        } else if (size <= 0) {
            input.setEnabled(false);
            guard.giveBack();
        }
    });
    const int ended = signalfd(-1, &endings, SFD_CLOEXEC | SFD_NONBLOCK);
    QSocketNotifier stopped(ended, QSocketNotifier::Read);
    QObject::connect(&stopped, &QSocketNotifier::activated, &guard, [&stopped, &guard] {
        stopped.setEnabled(false);
        guard.end();
    });
    const int wait = qBound(1, arguments[3].toInt(), 120) * 1000;
    QTimer::singleShot(wait, Qt::PreciseTimer, &guard, &Guard::giveBack);

    std::printf("ready %lld\n", static_cast<long long>(QDateTime::currentMSecsSinceEpoch() + wait));
    std::fflush(stdout);
    return app.exec();
}

#include "guard.moc"
