/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// ng-settings-screens-guard SECONDS
//
// The page "Screens" starts this before a change that may leave one without a picture, and writes on its input the way back
// (one line, wayback.h). It says "ready" and until when (milliseconds). Then it listens: "was ..." is more that will change,
// "again" (another change of the same trial) starts the time anew, "keep" ends it, "back" gives back at once. When the time is
// over, or as soon as the page is gone (closed, or crashed: its end of the pipe closes), it says "back" and puts the screens
// back. One that was unplugged meanwhile is waited for ("waiting"), as long as it takes; "left ..." says what is still to be put
// back then. How it ends: NgScreens::End (wayback.h).
//
// The page may be killed with its child processes, and KWin may go down with all who are connected to it: the waiting is
// done by a process of its own that has no window system, the screens are put back by another that it starts ("restore").

#include "wayback.h"

#include <KScreen/Config>
#include <KScreen/ConfigMonitor>
#include <KScreen/GetConfigOperation>
#include <KScreen/Output>
#include <KScreen/SetConfigOperation>

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusReply>
#include <QDBusVariant>
#include <QDateTime>
#include <QDeadlineTimer>
#include <QFile>
#include <QGuiApplication>
#include <QProcess>
#include <QSocketNotifier>
#include <QTimer>

#include <algorithm>
#include <cstdio>
#include <utility>

#include <csignal>
#include <sys/signalfd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

using namespace Qt::StringLiterals;
using namespace NgScreens;

namespace
{
const QString UPower = u"org.freedesktop.UPower"_s;
const QString UPowerPath = u"/org/freedesktop/UPower"_s;
const QString Properties = u"org.freedesktop.DBus.Properties"_s;

void say(const char *words)
{
    std::puts(words);
    std::fflush(stdout);
}

class Guard : public QObject
{
    Q_OBJECT
public:
    explicit Guard(int seconds)
        : m_wait(seconds * 1000)
    {
        m_time.setSingleShot(true);
        m_time.setTimerType(Qt::PreciseTimer);
        connect(&m_time, &QTimer::timeout, this, &Guard::giveBack);
        m_restore.setProcessChannelMode(QProcess::ForwardedErrorChannel);
        // (this one hears the end of the session in its own way, the other in the usual one)
        m_restore.setChildProcessModifier([] {
            sigset_t none;
            sigemptyset(&none);
            sigprocmask(SIG_SETMASK, &none, nullptr);
        });
        connect(&m_restore, &QProcess::readyReadStandardOutput, this, &Guard::hearRestore);
        connect(&m_restore, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
            hearRestore();
            ended(status == QProcess::NormalExit ? code : Failed);
        });
        connect(&m_restore, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart) {
                ended(Failed);
            }
        });
    }

    void hear(const QByteArray &bytes)
    {
        m_heard += bytes;
        for (qsizetype end = m_heard.indexOf('\n'); end >= 0; end = m_heard.indexOf('\n')) {
            const QByteArray line = m_heard.left(end);
            m_heard.remove(0, end + 1);
            if (!m_way.isValid()) {
                m_way = WayBack::fromJson(line);
                if (!m_way.isValid()) {
                    QCoreApplication::exit(Unusable);
                    return;
                }
                start();
            } else if (m_giving) {
                // (once it has begun to give back, it goes through with it)
            } else if (line.startsWith("was ")) {
                m_way.add(fromJson(line.mid(4)));
            } else if (line == "keep") {
                m_time.stop();
                QCoreApplication::exit(Kept);
            } else if (line == "again") {
                start();
            } else if (line == "back") {
                giveBack();
            }
        }
    }

    // nobody has answered, or the page is gone
    void giveBack()
    {
        if (m_giving) {
            return;
        }
        m_giving = true;
        m_time.stop();
        if (!m_way.isValid()) {
            QCoreApplication::exit(Unusable);
            return;
        }
        say("back");
        m_until.setRemainingTime(Patience);
        restore();
    }

    // the session ends, and does not wait for long
    void hurry()
    {
        if (m_waiting) {
            QCoreApplication::exit(Back);
            return;
        }
        QTimer::singleShot(5000, this, [] {
            QCoreApplication::exit(Failed);
        });
        giveBack();
    }

private:
    void start()
    {
        m_time.start(m_wait);
        std::printf("ready %lld\n", static_cast<long long>(QDateTime::currentMSecsSinceEpoch() + m_wait));
        std::fflush(stdout);
    }

    void restore()
    {
        m_restore.start(QCoreApplication::applicationFilePath(), {u"restore"_s});
        m_restore.write(m_way.toJson() + '\n');
        m_restore.closeWriteChannel();
    }

    // It waits for a screen, and says what is left for then. If it is started again (KWin may go down meanwhile), it goes on
    // from there: the screens that are back belong to the user again, who may have changed them since
    void hearRestore()
    {
        while (m_restore.canReadLine()) {
            const QByteArray line = m_restore.readLine().trimmed();
            const WayBack left = line.startsWith("left ") ? WayBack::fromJson(line.mid(5)) : WayBack();
            if (!left.isValid()) {
                continue;
            }
            m_way = left;
            m_rested = true;
            say(line.constData());
            if (!m_waiting) {
                m_waiting = true;
                say("waiting");
            }
        }
    }

    void ended(int code)
    {
        if (std::exchange(m_rested, false)) {
            // (the time is for a KWin that does not answer: a screen that is away does not use it up)
            m_until.setRemainingTime(Patience);
        }
        if (code == Back || code == Partly) {
            QCoreApplication::exit(code);
        } else if (m_until.hasExpired()) {
            QCoreApplication::exit(Failed);
        } else {
            // (KWin may be starting again just now)
            QTimer::singleShot(m_pause, this, &Guard::restore);
            m_pause = std::min(m_pause * 2, 10000);
        }
    }

    static constexpr int Patience = 90000;

    const int m_wait;
    QByteArray m_heard;
    WayBack m_way;
    int m_pause = 700;
    QTimer m_time;
    QProcess m_restore;
    QDeadlineTimer m_until;
    bool m_giving = false;
    bool m_waiting = false;
    // the one that is at it now has been waiting for a screen
    bool m_rested = false;
};

class Restore : public QObject
{
    Q_OBJECT
public:
    explicit Restore(const WayBack &way)
        : m_way(way)
    {
        m_again.setSingleShot(true);
        connect(&m_again, &QTimer::timeout, this, &Restore::attempt);
        connect(KScreen::ConfigMonitor::instance(), &KScreen::ConfigMonitor::configurationChanged, this, &Restore::lookAgain);
        QDBusConnection::systemBus().connect(UPower, UPowerPath, Properties, u"PropertiesChanged"_s, this, SLOT(lookAgain()));
        // (a compositor that does not answer)
        m_silence.setSingleShot(true);
        m_silence.setInterval(20000);
        connect(&m_silence, &QTimer::timeout, this, [] {
            QCoreApplication::exit(Failed);
        });
        m_silence.start();
        attempt();
    }

private Q_SLOTS:
    // a screen has come or gone, or the lid has moved
    void lookAgain()
    {
        if (m_waiting) {
            m_tries = 0;
            m_again.start(400);
            if (!m_silence.isActive()) {
                m_silence.start();
            }
        }
    }

private:
    void attempt()
    {
        auto *read = new KScreen::GetConfigOperation;
        connect(read, &KScreen::GetConfigOperation::finished, this, [this](KScreen::ConfigOperation *op) {
            const auto config = qobject_cast<KScreen::GetConfigOperation *>(op)->config();
            if (op->hasError() || !config || config->connectedOutputs().isEmpty()) {
                QCoreApplication::exit(Failed);
                return;
            }
            KScreen::ConfigMonitor::instance()->addConfig(config);
            m_config = config;
            put(config);
        });
    }

    static bool lidClosed()
    {
        auto message = QDBusMessage::createMethodCall(UPower, UPowerPath, Properties, u"Get"_s);
        message << UPower << u"LidIsClosed"_s;
        const QDBusReply<QDBusVariant> reply = QDBusConnection::systemBus().call(message, QDBus::Block, 1000);
        return reply.isValid() && reply.value().variant().toBool();
    }

    void put(const KScreen::ConfigPtr &config)
    {
        const bool closed = lidClosed();
        const auto wanted = config->clone();
        if (!m_way.put(wanted, closed) || difference(stateOf(wanted), stateOf(config)).isEmpty()) {
            if (!m_way.isOffered(config, closed) && ++m_tries <= 8) {
                // (a screen that has just come back may not have told all of its resolutions yet)
                m_again.start(250);
                return;
            }
            if (!m_written && !m_waiting && ++m_looks <= 4) {
                // (nothing has changed: what the page asked for just before it went may still be on its way)
                m_again.start(250);
                return;
            }
            if (m_way.done(config, closed)) {
                QCoreApplication::exit(m_way.lacks() ? Partly : Back);
                return;
            }
            // what is there is as it was; the rest when its screens are
            m_waiting = true;
            m_silence.stop();
            say(QByteArray("left " + m_way.toJson()).constData());
            return;
        }
        if (++m_tries > 8) {
            QCoreApplication::exit(Failed);
            return;
        }
        m_written = true;
        auto *write = new KScreen::SetConfigOperation(wanted);
        // (it is believed when it is read again, not when it is said)
        connect(write, &KScreen::SetConfigOperation::finished, this, [this] {
            m_again.start(250);
        });
    }

    WayBack m_way;
    KScreen::ConfigPtr m_config;
    QTimer m_again;
    QTimer m_silence;
    int m_tries = 0;
    int m_looks = 0;
    bool m_written = false;
    bool m_waiting = false;
};

// (without a compositor Qt does not give an error: it aborts)
bool isCompositorThere()
{
    QByteArray path = qgetenv("WAYLAND_DISPLAY");
    if (path.isEmpty()) {
        path = "wayland-0";
    }
    if (!path.startsWith('/')) {
        path = qgetenv("XDG_RUNTIME_DIR") + '/' + path;
    }
    sockaddr_un address{};
    address.sun_family = AF_UNIX;
    if (path.size() >= qsizetype(sizeof address.sun_path)) {
        return false;
    }
    std::copy(path.cbegin(), path.cend(), address.sun_path);
    const int end = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    const bool there = end >= 0 && connect(end, reinterpret_cast<const sockaddr *>(&address), sizeof address) == 0;
    if (end >= 0) {
        close(end);
    }
    return there;
}

int restore(int argc, char **argv)
{
    if (!isCompositorThere()) {
        return Failed;
    }
    QGuiApplication app(argc, argv);
    QFile input;
    if (!input.open(stdin, QIODevice::ReadOnly)) {
        return Failed;
    }
    const Restore restoring(WayBack::fromJson(input.readLine().trimmed()));
    return app.exec();
}
}

int main(int argc, char **argv)
{
    if (argc == 2 && qstrcmp(argv[1], "restore") == 0) {
        return restore(argc, argv);
    }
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
        return WIFEXITED(status) ? WEXITSTATUS(status) : Failed;
    } else if (child < 0) {
        return Unusable;
    }
    setsid();
    signal(SIGPIPE, SIG_IGN);
    sigprocmask(SIG_BLOCK, &endings, nullptr);

    QCoreApplication app(argc, argv);
    Guard guard(argc > 1 ? qBound(1, atoi(argv[1]), 120) : 15);
    QSocketNotifier input(STDIN_FILENO, QSocketNotifier::Read);
    QObject::connect(&input, &QSocketNotifier::activated, &guard, [&input, &guard] {
        char text[4096];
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
        guard.hurry();
    });
    return app.exec();
}

#include "guard.moc"
