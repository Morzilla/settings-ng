/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// What is said to the running programs when something is put back, heard on a bus of its own: never the user's
#include "configfile.h"
#include "tellers.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusVirtualObject>
#include <QFile>
#include <QProcess>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace NgHistory;

namespace
{
class FakeKWin : public QDBusVirtualObject
{
    Q_OBJECT

public:
    QStringList heard;

    QString introspect(const QString &) const override
    {
        return {};
    }
    bool handleMessage(const QDBusMessage &message, const QDBusConnection &connection) override
    {
        heard.append(message.member() + u' ' + message.arguments().value(0).toString());
        return connection.send(message.createReply());
    }

public Q_SLOTS:
    void readAgain()
    {
        heard.append(u"reloadConfig"_s);
    }
};

Change change(const QString &group, const QString &key, const QString &now, const QString &file = u"kwinrc"_s)
{
    Change one;
    one.file = file;
    one.group = group;
    one.key = key;
    one.after = Value{.present = true, .options = {}, .raw = now};
    return one;
}
}

class TellersTest : public QObject
{
    Q_OBJECT

    QTemporaryDir m_dir;
    QProcess m_bus;
    FakeKWin m_kwin;

private Q_SLOTS:
    void initTestCase()
    {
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
        qputenv("DBUS_SESSION_BUS_ADDRESS", address);
        QDBusConnection fake = QDBusConnection::connectToBus(QString::fromLatin1(address), u"fake"_s);
        QVERIFY(fake.registerVirtualObject(u"/Effects"_s, &m_kwin));
        QVERIFY(fake.registerService(u"org.kde.KWin"_s));
        QVERIFY(fake.connect(QString(), u"/KWin"_s, u"org.kde.KWin"_s, u"reloadConfig"_s, &m_kwin, SLOT(readAgain())));
    }
    void cleanupTestCase()
    {
        QDBusConnection::disconnectFromBus(u"fake"_s);
        m_bus.terminate();
        QVERIFY(m_bus.waitForFinished(5000));
    }
    void init()
    {
        m_kwin.heard.clear();
    }

    // KWin reads its file again by itself, but not what an effect has taken from it
    void corners()
    {
        QVERIFY(tellPrograms({change(u"Effect-overview"_s, u"BorderActivate"_s, u"3"_s), change(u"Effect-overview"_s, u"GridBorderActivate"_s, u"9"_s),
                              change(u"Effect-windowview"_s, u"BorderActivateAll"_s, u"1"_s), change(u"ElectricBorders"_s, u"TopRight"_s, u"None"_s)}));
        QTRY_COMPARE(m_kwin.heard, (QStringList{u"reloadConfig"_s, u"reconfigureEffect overview"_s, u"reconfigureEffect windowview"_s}));
    }
    // one that is turned on again has its settings read after it is there
    void turnedOn()
    {
        QVERIFY(tellPrograms({change(u"Effect-zoom"_s, u"InitialZoom"_s, u"2"_s), change(u"Plugins"_s, u"zoomEnabled"_s, u"true"_s)}));
        QTRY_COMPARE(m_kwin.heard, (QStringList{u"reloadConfig"_s, u"loadEffect zoom"_s, u"reconfigureEffect zoom"_s}));
    }
    // the one that goes makes room for the one that comes, whatever they are called
    void oneForAnother()
    {
        for (const auto &[on, off] : {std::pair(u"blur"_s, u"better_blur_dx"_s), std::pair(u"better_blur_dx"_s, u"blur"_s)}) {
            m_kwin.heard.clear();
            QVERIFY(tellPrograms({change(u"Plugins"_s, on + "Enabled"_L1, u"true"_s), change(u"Plugins"_s, off + "Enabled"_L1, u"false"_s)}));
            QTRY_COMPARE(m_kwin.heard, (QStringList{u"reloadConfig"_s, "unloadEffect "_L1 + off, "loadEffect "_L1 + on}));
        }
    }
    void notItsOwn()
    {
        QVERIFY(effectsOf({change(u"Windows"_s, u"FocusPolicy"_s, u"ClickToFocus"_s), change(u"Effect-x"_s, u"a"_s, u"b"_s, u"kdeglobals"_s)}).isEmpty());
        QCOMPARE(effectsOf({change(u"Effect-x"_s + GroupSeparator + u"inner"_s, u"a"_s, u"b"_s)}), QStringList{u"x"_s});
    }
};

QTEST_GUILESS_MAIN(TellersTest)

#include "tellerstest.moc"
