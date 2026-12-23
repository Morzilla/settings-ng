/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// ng-settings-access-guard THING SECONDS
//
// The page "Accessibility" starts this before it turns on something that changes the whole screen, or speaks: "zoom",
// "lens", "invert", "colours" or "reader". It takes note of how things are, says "ready" and until when (milliseconds), then
// waits on its input: "keep" ends it, "again" starts the time anew, "back" puts things back at once; "kind N", that this
// kind of correction is about to be written; "on", that the reader is on. It also puts things back
// when the time is up, or as soon as the page is gone (closed, or crashed: its end of the pipe closes); if KWin is starting
// again just then, it waits for it. It ends with 0 if all is back, 3 if it was told to keep in time, 4 if the screen reader
// was on already, or was started again by someone meanwhile: nobody's voice is to be taken away.
// The page may also be killed together with its child processes: the work is done in a process of its own.

#include "reader.h"
#include "settings.h"
#include "sight.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDBusConnection>
#include <QDeadlineTimer>
#include <QSocketNotifier>
#include <QTimer>

#include <cstdio>

#include <csignal>
#include <sys/signalfd.h>
#include <sys/wait.h>
#include <unistd.h>

using namespace Qt::StringLiterals;
using namespace NgAccess;

namespace
{
class Guard : public QObject
{
    Q_OBJECT
public:
    Guard(const QString &what, int milliseconds)
        : m_what(what)
        , m_files(keep(what))
        , m_wait(milliseconds)
    {
        m_time.setSingleShot(true);
        m_time.setTimerType(Qt::PreciseTimer);
        connect(&m_time, &QTimer::timeout, this, [this] {
            giveBack();
        });
        m_again.setSingleShot(true);
        connect(&m_again, &QTimer::timeout, this, &Guard::silence);
        connect(&m_sight, &Sight::changed, this, [this] {
            if (!m_ready && m_what != "reader"_L1) {
                if (m_sight.state() == "here"_L1) {
                    m_before = m_sight.now(m_what);
                    ready();
                } else if (m_sight.state() != "asking"_L1) {
                    // (nobody can be given back what cannot even be read)
                    QCoreApplication::exit(2);
                }
            } else if (m_giving && m_sight.state() != std::exchange(m_seen, m_sight.state()) && m_sight.state() != "here"_L1) {
                // (KWin writes how large the zoom was as it leaves, over what was put back)
                putBack(m_files);
            }
        });
        connect(&m_sight, &Sight::reached, this, [this](bool done) {
            if (!done) {
                putBack(m_files);
            }
            QCoreApplication::exit(done && m_filesBack ? 0 : 1);
        });
        if (m_what == "reader"_L1) {
            QTimer::singleShot(0, this, [this] {
                const auto on = Reader::onNow();
                if (on == false) {
                    ready();
                } else {
                    QCoreApplication::exit(on ? 4 : 2);
                }
            });
        } else {
            m_sight.refresh();
        }
    }

    void hear(const QByteArray &said)
    {
        const QList<QByteArray> words = said.split('\n');
        for (const QByteArray &word : words) {
            // (once it has begun to give back, it goes through with it)
            if (m_giving) {
                return;
            }
            if (word == "keep") {
                forgetTrial();
                QCoreApplication::exit(3);
                return;
            } else if (word == "back") {
                giveBack(true);
            } else if (word == "again" && m_ready) {
                ready();
            } else if (word.startsWith("kind ")) {
                tryKind(m_files, word.mid(5).toInt());
            } else if (word == "on") {
                m_start = Reader::startNow();
            }
        }
    }

    // "asked": the user, or the page, has said so
    void giveBack(bool asked = false)
    {
        if (std::exchange(m_giving, true)) {
            return;
        }
        m_time.stop();
        if (!m_ready) {
            QCoreApplication::exit(0); // (nothing has been changed yet)
            return;
        }
        m_until.setRemainingTime(90000);
        m_seen = m_sight.state();
        if (m_what == "reader"_L1) {
            if (!asked && Reader::startedAgain(m_start)) {
                QCoreApplication::exit(4);
                return;
            }
            silence();
            return;
        }
        // (the files first: a KWin that starts again goes by them)
        m_filesBack = putBack(m_files);
        m_sight.reach(m_before, read().zoomStep, 90000);
    }

    // the session ends, or somebody wants this gone
    void end()
    {
        giveBack();
        // (KWin may be ending too: there is no use in waiting for it)
        m_until.setRemainingTime(3000);
        QTimer::singleShot(3000, this, [this] {
            if (m_ready && m_what != "reader"_L1) {
                putBack(m_files);
            }
            QCoreApplication::exit(1);
        });
    }

private:
    void ready()
    {
        m_ready = true;
        m_time.start(m_wait);
        std::printf("ready %lld\n", static_cast<long long>(QDateTime::currentMSecsSinceEpoch() + m_wait));
        std::fflush(stdout);
    }

    void silence()
    {
        if (Reader::setNow(false)) {
            QCoreApplication::exit(0);
        } else if (m_until.hasExpired()) {
            QCoreApplication::exit(1);
        } else {
            m_again.start(500);
        }
    }

    const QString m_what;
    QList<Kept> m_files;
    const int m_wait;
    Sight m_sight;
    Want m_before;
    QString m_start; // of the reader, for the trial
    bool m_ready = false;
    bool m_giving = false;
    bool m_filesBack = true;
    QString m_seen;
    QTimer m_time;
    QTimer m_again;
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
    if (arguments.size() != 3 || !QStringList{u"zoom"_s, u"lens"_s, u"invert"_s, u"colours"_s, u"reader"_s}.contains(arguments[1])) {
        return 2;
    }
    Guard guard(arguments[1], qBound(1, arguments[2].toInt(), 120) * 1000);

    QSocketNotifier input(STDIN_FILENO, QSocketNotifier::Read);
    QObject::connect(&input, &QSocketNotifier::activated, &guard, [&input, &guard] {
        char text[256];
        const auto size = read(STDIN_FILENO, text, sizeof text);
        if (size > 0) {
            guard.hear(QByteArray(text, size));
        } else {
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
    return app.exec();
}

#include "guard.moc"
