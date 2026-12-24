/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// What Reloader does when somebody does not answer or refuses, with a pretend PowerDevil and a pretend UPower on a bus of
// their own
#include "powersettings.h"
#include "reloader.h"

#include <QDBusConnection>
#include <QDBusMetaType>
#include <QDBusVirtualObject>
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

namespace
{
// PowerDevil and UPower, as far as Reloader asks them; never the real ones
class Fake : public QDBusVirtualObject
{
public:
    QString mode = u"performance"_s;
    QString modeOfProfile; // (what a reload sets)
    bool refuses = false; // (a mode)
    bool mute = false; // (no mode is told after a reload)
    bool muted = false;
    bool lidSpeaks = true;
    bool lidClosed = false;
    int reloads = 0;

    QString introspect(const QString &) const override
    {
        return {};
    }
    bool handleMessage(const QDBusMessage &message, const QDBusConnection &connection) override
    {
        const QString method = message.member();
        if (method == "GetAll"_L1) {
            return connection.send(lidSpeaks ? message.createReply(QVariantMap{{u"LidIsClosed"_s, lidClosed}}) : message.createErrorReply(u"org.freedesktop.DBus.Error.Failed"_s, u"no"_s));
        }
        if (method == "currentProfile"_L1 && muted && message.path() == PowerSettings::ModePath) {
            return connection.send(message.createErrorReply(u"org.freedesktop.DBus.Error.Failed"_s, u"no"_s));
        }
        if (method == "currentProfile"_L1) {
            return connection.send(message.createReply(message.path() == PowerSettings::ModePath ? mode : u"AC"_s));
        }
        if (method == "profileHolds"_L1) {
            return connection.send(message.createReply(QVariant::fromValue(QList<QVariantMap>())));
        }
        if (method == "setProfile"_L1) {
            if (refuses) {
                return connection.send(message.createErrorReply(u"org.freedesktop.DBus.Error.AccessDenied"_s, u"no"_s));
            }
            mode = message.arguments().first().toString();
        } else if (method == "refreshStatus"_L1) {
            ++reloads;
            muted = mute;
            if (!modeOfProfile.isEmpty()) {
                mode = modeOfProfile;
            }
        }
        return connection.send(message.createReply());
    }
};
}

class ReloaderTest : public QObject
{
    Q_OBJECT

    QTemporaryDir m_dir;
    QProcess m_bus;
    Fake m_fake;

    void save(const QByteArray &text)
    {
        QFile file(m_dir.path() + u"/config/powerdevilrc"_s);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(text);
    }

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(QDir().mkpath(m_dir.path() + u"/config"_s));
        qputenv("XDG_CONFIG_HOME", QFile::encodeName(m_dir.path() + u"/config"_s));
        QFile conf(m_dir.path() + u"/bus.conf"_s);
        QVERIFY(conf.open(QFile::WriteOnly));
        conf.write("<!DOCTYPE busconfig PUBLIC \"-//freedesktop//DTD D-Bus Bus Configuration 1.0//EN\" \"http://www.freedesktop.org/standards/dbus/1.0/busconfig.dtd\">\n"
                   "<busconfig><type>session</type><listen>unix:dir="
                   + m_dir.path().toUtf8()
                   + "</listen><auth>EXTERNAL</auth><policy context=\"default\"><allow send_destination=\"*\" eavesdrop=\"true\"/><allow eavesdrop=\"true\"/><allow own=\"*\"/></policy></busconfig>\n");
        conf.close();
        m_bus.start(u"dbus-daemon"_s, {u"--config-file="_s + conf.fileName(), u"--print-address"_s, u"--nofork"_s});
        QVERIFY(m_bus.waitForReadyRead(5000));
        const QByteArray address = m_bus.readLine().trimmed();
        qputenv("DBUS_SYSTEM_BUS_ADDRESS", address);
        qputenv("DBUS_SESSION_BUS_ADDRESS", address);
        qDBusRegisterMetaType<QList<QVariantMap>>();
        QDBusConnection fake = QDBusConnection::connectToBus(QString::fromLatin1(address), u"fake"_s);
        QVERIFY(fake.registerVirtualObject(u"/"_s, &m_fake, QDBusConnection::SubPath));
        QVERIFY(fake.registerService(PowerSettings::Service));
        QVERIFY(fake.registerService(u"org.freedesktop.UPower"_s));
    }
    void cleanupTestCase()
    {
        QDBusConnection::disconnectFromBus(u"fake"_s);
        m_bus.terminate();
        QVERIFY(m_bus.waitForFinished(5000));
    }

    // the mode of before comes back; and when it is refused to the end, that is told
    void putBack()
    {
        save("[AC][Performance]\nPowerProfile=power-saver\n");
        m_fake.modeOfProfile = u"power-saver"_s;
        QSignalSpy told(Reloader::self(), &Reloader::told);
        Reloader::self()->written(u"AC"_s);
        QTRY_COMPARE(told.size(), 1);
        QCOMPARE(told.takeFirst().first().toString(), QString());
        QCOMPARE(m_fake.mode, u"performance"_s);

        m_fake.refuses = true;
        Reloader::self()->written(u"AC"_s);
        QTRY_COMPARE_WITH_TIMEOUT(told.size(), 1, 10000);
        QCOMPARE(told.takeFirst().first().toString(), u"back"_s);
        QCOMPARE(m_fake.mode, u"power-saver"_s);
        m_fake.refuses = false;

        // (and when nobody tells how it is now)
        m_fake.mode = u"performance"_s;
        m_fake.mute = true;
        Reloader::self()->written(u"AC"_s);
        QTRY_COMPARE_WITH_TIMEOUT(told.size(), 1, 10000);
        QCOMPARE(told.takeFirst().first().toString(), u"back"_s);
        m_fake.mute = m_fake.muted = false;
    }

    // PowerDevil that changes nothing is no failure: there was nothing to put back
    void nothingToPutBack()
    {
        m_fake.mode = u"performance"_s;
        m_fake.modeOfProfile.clear();
        QSignalSpy told(Reloader::self(), &Reloader::told);
        Reloader::self()->written(u"AC"_s);
        QTRY_COMPARE_WITH_TIMEOUT(told.size(), 1, 10000);
        QCOMPARE(told.takeFirst().first().toString(), QString());
    }

    // a lid of which nothing is known may be closed: no reload until UPower says that it is not
    void lidUnknown()
    {
        save("[AC][SuspendAndShutdown]\nLidAction=1\nInhibitLidActionWhenExternalMonitorPresent=false\n");
        m_fake.lidSpeaks = false;
        const int before = m_fake.reloads;
        QSignalSpy told(Reloader::self(), &Reloader::told);
        Reloader::self()->written(u"AC"_s);
        QTRY_COMPARE(told.size(), 1);
        QCOMPARE(told.takeFirst().first().toString(), QString());
        QCOMPARE(Reloader::self()->waiting(), u"unread"_s);
        QCOMPARE(m_fake.reloads, before);
        // (the other profile is changed again and again, and the lid is asked about all the same)
        for (int i = 0; i < 12; ++i) {
            Reloader::self()->written(u"Battery"_s);
            QTest::qWait(400);
        }
        // (closed: as always)
        m_fake.lidSpeaks = true;
        m_fake.lidClosed = true;
        QTRY_COMPARE_WITH_TIMEOUT(Reloader::self()->waiting(), u"lid"_s, 8000);
        QCOMPARE(m_fake.reloads, before);
        m_fake.lidClosed = false;
        Reloader::self()->written(u"AC"_s);
        QTRY_COMPARE(Reloader::self()->waiting(), QString());
        QTRY_COMPARE(m_fake.reloads, before + 1);
    }
};

QTEST_GUILESS_MAIN(ReloaderTest)
#include "reloadertest.moc"
