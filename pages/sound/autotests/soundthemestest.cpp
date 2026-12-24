/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "soundthemes.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTest>

#include <algorithm>

using namespace Qt::StringLiterals;
using namespace NgSounds;

class SoundThemesTest : public QObject
{
    Q_OBJECT

    QTemporaryDir m_folder;

    void put(const QString &name, const QByteArray &text)
    {
        const QString path = m_folder.path() + u'/' + name;
        QVERIFY(QDir().mkpath(QFileInfo(path).path()));
        QFile file(path);
        QVERIFY(file.open(QFile::WriteOnly));
        file.write(text);
    }
    QByteArray get(const QString &name)
    {
        QFile file(m_folder.path() + u'/' + name);
        return file.open(QFile::ReadOnly) ? file.readAll() : QByteArray();
    }

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(m_folder.isValid());
        qputenv("HOME", m_folder.path().toUtf8());
        for (const char *name : {"XDG_CONFIG_HOME", "XDG_CONFIG_DIRS", "XDG_DATA_HOME", "XDG_DATA_DIRS", "XDG_CACHE_HOME"}) {
            qputenv(name, (m_folder.path() + u'/' + QString::fromLatin1(name)).toUtf8());
        }
    }
    void noThemes()
    {
        QVERIFY(themes().isEmpty());
        QVERIFY(rules().on);
        QCOMPARE(rules().theme, u"ocean"_s);
    }
    void someThemes()
    {
        put(u"XDG_DATA_DIRS/sounds/freedesktop/index.theme"_s, "[Sound Theme]\nName=Default\n");
        put(u"XDG_DATA_DIRS/sounds/zebra/index.theme"_s, "[Sound Theme]\nName=Zebra\nExample=hoof\n");
        put(u"XDG_DATA_DIRS/sounds/hidden/index.theme"_s, "[Sound Theme]\nName=Secret\nHidden=true\n");
        put(u"XDG_DATA_DIRS/sounds/alsa/noise.wav"_s, "");
        put(u"XDG_DATA_HOME/sounds/mine/index.theme"_s, "[Sound Theme]\nComment=No name\n");
        const QList<Theme> all = themes();
        QCOMPARE(all.size(), 3);
        const auto of = [&all](const QString &id) {
            const auto found = std::ranges::find(all, id, &Theme::id);
            return found != all.cend() ? *found : Theme();
        };
        QCOMPARE(of(u"mine"_s).name, u"mine"_s);
        QCOMPARE(of(u"zebra"_s).example, u"hoof"_s);
        // (the plain one last, whatever the language; how names are ordered hangs on it)
        QCOMPARE(all.at(2).id, u"freedesktop"_s);
    }
    void onTopOfTheSystems()
    {
        put(u"XDG_DATA_HOME/sounds/zebra/index.theme"_s, "[Sound Theme]\nName=My zebra\n");
        const QList<Theme> all = themes();
        const auto zebra = std::ranges::find(all, u"zebra"_s, &Theme::id);
        QVERIFY(zebra != all.cend());
        QCOMPARE(zebra->name, u"My zebra"_s);
        QCOMPARE(zebra->example, u"hoof"_s);
    }
    void writing()
    {
        put(u"XDG_CONFIG_HOME/kdeglobals"_s, "[General]\nColorScheme=Mine\n");
        QVERIFY(setOn(false));
        QVERIFY(setTheme(u"zebra"_s));
        QVERIFY(!rules().on);
        QCOMPARE(rules().theme, u"zebra"_s);
        QVERIFY(get(u"XDG_CONFIG_HOME/kdeglobals"_s).contains("ColorScheme=Mine"));
        QVERIFY(setOn(true));
        QVERIFY(rules().on);
    }
    void locked()
    {
        put(u"XDG_CONFIG_DIRS/kdeglobals"_s, "[Sounds]\nEnable[$i]=false\n");
        QVERIFY(rules().onLocked);
        QVERIFY(!rules().on);
        QVERIFY(!rules().themeLocked);
        QVERIFY(!setOn(true));
        QVERIFY(setTheme(u"mine"_s));
    }
};

QTEST_GUILESS_MAIN(SoundThemesTest)
#include "soundthemestest.moc"
