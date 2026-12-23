/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The history on scratch files: what is compared, kept and put back. The user's own files are never touched.
#include "history.h"
#include "policy.h"

#include <KConfig>
#include <KConfigGroup>

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QLockFile>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

using namespace Qt::StringLiterals;
using namespace NgHistory;

class HistoryTest : public QObject
{
    Q_OBJECT

    std::unique_ptr<QTemporaryDir> m_dir;
    std::unique_ptr<History> m_history;
    QList<Change> m_told;

    QString config(const QString &name) const
    {
        return m_dir->path() + u"/config/"_s + name;
    }
    QString folder() const
    {
        return m_dir->path() + u"/history"_s;
    }
    void put(const QString &name, const QByteArray &data)
    {
        QFile file(config(name));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(data);
    }
    QByteArray get(const QString &name) const
    {
        QFile file(config(name));
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray("(none)");
    }
    void begin()
    {
        m_history = std::make_unique<History>(config(QString()).chopped(1), folder());
        m_history->setQuietTime(150, 3000);
        m_history->setTellers({}, [this](const QList<Change> &changes) {
            m_told = changes;
            return true;
        });
        QVERIFY(m_history->start());
    }
    QJsonObject newest() const
    {
        return m_history->entries(1).at(0).toObject();
    }
    QString undoNewest(bool force = false)
    {
        return m_history->undo(newest()["id"_L1].toInteger(), force)["result"_L1].toString();
    }

private Q_SLOTS:
    void init()
    {
        m_dir = std::make_unique<QTemporaryDir>();
        QVERIFY(QDir().mkpath(config(QString())));
        m_told.clear();
    }
    void cleanup()
    {
        m_history.reset();
        m_dir.reset();
    }

    // files come back to the byte: comments, order, marks and languages
    void fileRoundTrip()
    {
        const QByteArray text = "alone=1\n# a comment\n[A]\nb[$e]=$HOME/x\nName[it]=Così\nfont[$d]\n\n[A][B]\nk=\\sx\\n\n[][z]\ny=\n";
        put(u"kwinrc"_s, text);
        ConfigFile file(config(u"kwinrc"_s));
        QVERIFY(file.load());
        QCOMPARE(file.value(QString(), u"alone"_s).raw, u"1"_s);
        QCOMPARE(file.value(u"A"_s, u"b"_s).options, u"e"_s);
        QVERIFY(file.value(u"A"_s, u"font"_s).deleted());
        QCOMPARE(file.value(u"A"_s, u"Name[it]"_s).raw, u"Così"_s);
        QCOMPARE(unescaped(file.value(u"A\x1d" "B"_s, u"k"_s).raw), u" x\n"_s);
        QVERIFY(file.save());
        QCOMPARE(get(u"kwinrc"_s), text);
        // taken away and put back
        const Value font = file.value(u"A"_s, u"font"_s);
        file.setValue(u"A"_s, u"font"_s, Value());
        QVERIFY(!file.value(u"A"_s, u"font"_s).present);
        file.setValue(u"A"_s, u"font"_s, font);
        QVERIFY(file.save());
        QCOMPARE(get(u"kwinrc"_s), text);
    }

    void lists()
    {
        const QStringList list{u"Meta+,\tMeta+\\"_s, u"none"_s, u"Più, «volume»"_s};
        QCOMPARE(splitList(joinList(list)), list);
        // the same as KConfig writes
        KConfig written(config(u"klaunchrc"_s), KConfig::SimpleConfig);
        written.group(u"g"_s).writeEntry("k", list);
        written.sync();
        ConfigFile file(config(u"klaunchrc"_s));
        QVERIFY(file.load());
        QCOMPARE(file.value(u"g"_s, u"k"_s).raw, joinList(list));
    }

    void valueChangedAndUndone()
    {
        const QByteArray before = "[Daemon]\nTimeout=10\n";
        put(u"kscreenlockerrc"_s, before);
        begin();
        QCOMPARE(m_history->count(), 0);
        put(u"kscreenlockerrc"_s, "[Daemon]\nTimeout=5\n");
        QTRY_COMPARE(m_history->count(), 1);
        QCOMPARE(newest()["state"_L1].toString(), u"now"_s);
        QCOMPARE(undoNewest(), u"done"_s);
        QCOMPARE(get(u"kscreenlockerrc"_s), before);
        QCOMPARE(m_told.size(), 1);
        // the undo is an entry too, and can be undone
        QCOMPARE(m_history->count(), 2);
        QCOMPARE(newest()["undoOf"_L1].toInteger(), 1);
        QCOMPARE(m_history->entries(9).at(1)["state"_L1].toString(), u"back"_s);
        QTest::qWait(400); // (its own writing is not one more)
        QCOMPARE(m_history->count(), 2);
        QCOMPARE(undoNewest(), u"done"_s);
        QCOMPARE(get(u"kscreenlockerrc"_s), QByteArray("[Daemon]\nTimeout=5\n"));
    }

    // what was on trial and went back is not turned on by an undo; what was kept is a change like any other
    void trialAndReturn()
    {
        const QByteArray before = "[Windows]\nPlacement=Smart\n";
        const QByteArray on = before + "\n[Plugins]\ninvertEnabled=true\n";
        const QByteArray note = "\n[NgAccess]\nOnTrial=invert\n";
        put(u"kwinrc"_s, before);
        begin();
        put(u"kwinrc"_s, on + note);
        QTRY_COMPARE(m_history->count(), 1);
        QVERIFY(newest()["undoable"_L1].toBool());
        put(u"kwinrc"_s, before);
        QTRY_COMPARE(m_history->count(), 2);
        QCOMPARE(m_history->entries(9).at(1)["state"_L1].toString(), u"back"_s);
        QVERIFY(!newest()["undoable"_L1].toBool());
        for (const bool force : {false, true}) {
            QCOMPARE(undoNewest(force), u"failed"_s);
            QCOMPARE(get(u"kwinrc"_s), before);
        }

        put(u"kwinrc"_s, on + note);
        QTRY_COMPARE(m_history->count(), 3);
        put(u"kwinrc"_s, on); // (kept: the note alone goes)
        QTest::qWait(400);
        QCOMPARE(m_history->count(), 3);
        put(u"kwinrc"_s, before);
        QTRY_COMPARE(m_history->count(), 4);
        QVERIFY(newest()["undoable"_L1].toBool());
        QCOMPARE(undoNewest(), u"done"_s);
        QVERIFY(get(u"kwinrc"_s).contains("invertEnabled=true"));
    }

    // the key was not there: the undo takes it out, and does not leave an empty value
    void keyAbsentBefore()
    {
        const QByteArray before = "[KDE]\ncontrast=4\n";
        put(u"kdeglobals"_s, before);
        begin();
        KConfig written(config(u"kdeglobals"_s), KConfig::SimpleConfig);
        written.group(u"KDE"_s).writeEntry("SingleClick", true);
        written.group(u"Icons"_s).writeEntry("Theme", "NeoLine");
        written.sync();
        QTRY_COMPARE(m_history->count(), 1);
        const QJsonArray changes = newest()["changes"_L1].toArray();
        QCOMPARE(changes.size(), 2);
        QVERIFY(changes.at(0)["before"_L1].isNull());
        QCOMPARE(undoNewest(), u"done"_s);
        ConfigFile file(config(u"kdeglobals"_s));
        QVERIFY(file.load());
        QVERIFY(!file.value(u"KDE"_s, u"SingleClick"_s).present);
        QVERIFY(!file.groups().contains(u"Icons"_s));
        QCOMPARE(file.value(u"KDE"_s, u"contrast"_s).raw, u"4"_s);
    }

    // and the other way: a key taken away comes back; a file that was not there
    void keyAbsentAfter()
    {
        begin();
        put(u"kxkbrc"_s, "[Layout]\nLayoutList=it,us\n");
        QTRY_COMPARE(m_history->count(), 1);
        QVERIFY(QFile::remove(config(u"kxkbrc"_s)));
        QTRY_COMPARE(m_history->count(), 2);
        QCOMPARE(undoNewest(), u"done"_s);
        ConfigFile file(config(u"kxkbrc"_s));
        QVERIFY(file.load());
        QCOMPARE(file.value(u"Layout"_s, u"LayoutList"_s).raw, u"it,us"_s);
        QCOMPARE(QFile::permissions(config(u"kxkbrc"_s)) & (QFile::ReadGroup | QFile::ReadOther), QFile::Permissions());
    }

    // "font[$d]" hides the system's font: putting back an empty value, or nothing, would not be the same
    void deletedMark()
    {
        const QByteArray before = "[General]\nfont[$d]\nmenuFont=Hack,10\n";
        put(u"kdeglobals"_s, before);
        begin();
        put(u"kdeglobals"_s, "[General]\nfont=Noto Sans,12\nmenuFont[$d]\n");
        QTRY_COMPARE(m_history->count(), 1);
        QCOMPARE(undoNewest(), u"done"_s);
        QCOMPARE(get(u"kdeglobals"_s), before);
    }

    void immutable()
    {
        put(u"kwinrc"_s, "[Windows]\nFocusPolicy=Click\nPlacement=Smart\n");
        put(u"plasmarc"_s, "[Theme]\nname=a\n");
        begin();
        put(u"kwinrc"_s, "[Windows]\nFocusPolicy[$i]=Sloppy\nPlacement=Centered\n");
        QTRY_COMPARE(m_history->count(), 1);
        // the locked one stays, the other goes back
        QCOMPARE(undoNewest(), u"partly"_s);
        QCOMPARE(get(u"kwinrc"_s), QByteArray("[Windows]\nFocusPolicy[$i]=Sloppy\nPlacement=Smart\n"));
        const QByteArray group = "[Theme][$i]\nname=b\n";
        put(u"plasmarc"_s, group);
        QTRY_COMPARE(m_history->count(), 3);
        QCOMPARE(undoNewest(true), u"immutable"_s);
        QCOMPARE(get(u"plasmarc"_s), group);
        const QByteArray file = "[$i]\n[Theme]\nname=c\n";
        put(u"plasmarc"_s, file);
        QTRY_COMPARE(m_history->count(), 4);
        QCOMPARE(undoNewest(), u"immutable"_s);
        QCOMPARE(get(u"plasmarc"_s), file);
    }

    // a file that is a link is seen when written where it leads, and stays a link
    void symlink()
    {
        const QString real = m_dir->path() + u"/elsewhere/breezengrc"_s;
        QVERIFY(QDir().mkpath(m_dir->path() + u"/elsewhere"_s));
        QFile file(real);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("[Common]\nVariant=Aurora\n");
        file.close();
        QVERIFY(QFile::link(real, config(u"breezengrc"_s)));
        begin();
        KConfig written(real, KConfig::SimpleConfig);
        written.group(u"Common"_s).writeEntry("Variant", "Glass");
        written.sync();
        QTRY_COMPARE(m_history->count(), 1);
        QCOMPARE(undoNewest(), u"done"_s);
        QVERIFY(QFileInfo(config(u"breezengrc"_s)).isSymLink());
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), QByteArray("[Common]\nVariant=Aurora\n"));
        file.close();
        // still watched after the undo has renamed a new file over the real one
        written.reparseConfiguration();
        written.group(u"Common"_s).writeEntry("Variant", "Soft");
        written.sync();
        QTRY_COMPARE(m_history->count(), 3);
    }

    // KConfig writes a new file and renames it over: twice, to be sure that the watch is not on the old one
    void replacedByRename()
    {
        put(u"kcminputrc"_s, "[Mouse]\ncursorSize=24\n");
        begin();
        for (int size : {32, 48}) {
            KConfig written(config(u"kcminputrc"_s), KConfig::SimpleConfig);
            written.group(u"Mouse"_s).writeEntry("cursorSize", size);
            written.sync();
            QTRY_COMPARE(m_history->count(), size / 16 - 1);
        }
        QCOMPARE(newest()["changes"_L1][0]["before"_L1][0].toString(), u"32"_s);
    }

    void changedSince()
    {
        put(u"kwinrc"_s, "[NightColor]\nActive=false\nNightTemperature=4500\n");
        begin();
        put(u"kwinrc"_s, "[NightColor]\nActive=true\nNightTemperature=4500\n");
        QTRY_COMPARE(m_history->count(), 1);
        put(u"kwinrc"_s, "[NightColor]\nActive=1\nNightTemperature=3000\n");
        QTRY_COMPARE(m_history->count(), 2);
        QCOMPARE(m_history->entries(9).at(1)["state"_L1].toString(), u"changed"_s);
        const QJsonObject answer = m_history->undo(1, false);
        QCOMPARE(answer["result"_L1].toString(), u"changed"_s);
        QCOMPARE(answer["changed"_L1][0]["now"_L1][0].toString(), u"1"_s);
        QCOMPARE(get(u"kwinrc"_s), QByteArray("[NightColor]\nActive=1\nNightTemperature=3000\n")); // (untouched)
        QCOMPARE(m_history->undo(1, true)["result"_L1].toString(), u"done"_s);
        QCOMPARE(get(u"kwinrc"_s), QByteArray("[NightColor]\nActive=false\nNightTemperature=3000\n")); // (only that one)
    }

    // changed, and not yet noted, when the undo is asked for
    void changedJustBeforeUndo()
    {
        put(u"kwinrc"_s, "[NightColor]\nActive=false\n");
        begin();
        put(u"kwinrc"_s, "[NightColor]\nActive=true\n");
        QTRY_COMPARE(m_history->count(), 1);
        put(u"kwinrc"_s, "[NightColor]\nActive=other\n");
        QCOMPARE(m_history->undo(1, false)["result"_L1].toString(), u"changed"_s);
        QCOMPARE(m_history->count(), 2);
    }

    void twoQuickChanges()
    {
        put(u"kwinrc"_s, "[Windows]\nPlacement=Smart\n");
        put(u"plasmarc"_s, "[Theme]\nname=a\n");
        begin();
        put(u"kwinrc"_s, "[Windows]\nPlacement=Random\n");
        QTest::qWait(60);
        put(u"kwinrc"_s, "[Windows]\nPlacement=Centered\n");
        put(u"plasmarc"_s, "[Theme]\nname=b\n");
        QTRY_COMPARE(m_history->count(), 1);
        QTest::qWait(400);
        QCOMPARE(m_history->count(), 1);
        const QJsonArray changes = newest()["changes"_L1].toArray();
        QCOMPARE(changes.size(), 2);
        QCOMPARE(changes.at(0)["before"_L1][0].toString(), u"Smart"_s);
        QCOMPARE(changes.at(0)["after"_L1][0].toString(), u"Centered"_s);
        QCOMPARE(undoNewest(), u"done"_s);
        QCOMPARE(get(u"plasmarc"_s), QByteArray("[Theme]\nname=a\n"));
        // there and back at once: nothing happened
        put(u"plasmarc"_s, "[Theme]\nname=z\n");
        put(u"plasmarc"_s, "[Theme]\nname=a\n");
        QTest::qWait(400);
        QCOMPARE(m_history->count(), 2);
    }

    void nonAscii()
    {
        const QByteArray before = "[Theme]\nname=Città «blu» 日本 🎨\n[Bytes]\nk=\xE8\xE9\n";
        put(u"plasmarc"_s, before);
        begin();
        put(u"plasmarc"_s, "[Theme]\nname=Perché\n[Bytes]\nk=x\n");
        QTRY_COMPARE(m_history->count(), 1);
        // through the disk too
        begin();
        QCOMPARE(m_history->count(), 1);
        QCOMPARE(undoNewest(), u"done"_s);
        QVERIFY(get(u"plasmarc"_s).startsWith("[Theme]\nname=Città «blu» 日本 🎨\n"));
        // (bytes that are not UTF-8 come back as KConfig's escape for them, which it reads as the same bytes)
        QVERIFY(get(u"plasmarc"_s).endsWith("k=\\xe8\\xe9\n"));
        const KConfig read(config(u"plasmarc"_s), KConfig::SimpleConfig);
        QCOMPARE(read.group(u"Bytes"_s).readEntry("k", QByteArray()), QByteArray("\xE8\xE9"));
    }

    void noiseIsLeftOut()
    {
        begin();
        put(u"kwinrc"_s, "[Tiling][a][b]\ntiles={}\n[Desktops]\nNumber=2\n[Effect-zoom]\nInitialZoom=1.44\n");
        put(u"kdeglobals"_s, "[KFileDialog Settings]\nSort by=Date\n[General]\nLastUsedCustomAccentColor=1,2,3\nColorSchemeHash=abc\n[X]\nApiToken=1\n");
        put(u"kwalletrc"_s, "[Wallet]\nEnabled=false\n");
        QTest::qWait(400);
        QCOMPARE(m_history->count(), 0);
        QFile snapshot(snapshotFile(folder()));
        QVERIFY(snapshot.open(QIODevice::ReadOnly));
        const QByteArray kept = snapshot.readAll();
        QVERIFY(!kept.contains("ApiToken") && !kept.contains("kwallet"));
    }

    // settings whose names only sound like a secret or a list of what was done
    void settingsThatSoundLikeNoise()
    {
        put(u"kscreenlockerrc"_s, "[Daemon]\nRequirePassword=true\n");
        begin();
        put(u"kscreenlockerrc"_s, "[Daemon]\nRequirePassword=false\n");
        put(u"krunnerrc"_s, "[General]\nhistoryBehavior=Disabled\nhistory=ls\n");
        put(u"plasmanotifyrc"_s, "[Notifications]\nLowPriorityHistory=true\n[Applications][a]\nShowInHistory=false\nPassword=x\n");
        QTRY_COMPARE(m_history->count(), 1);
        QStringList keys;
        const QJsonArray changes = newest()["changes"_L1].toArray();
        for (const QJsonValue &change : changes) {
            keys.append(change["key"_L1].toString());
        }
        keys.sort();
        QCOMPARE(keys, (QStringList{u"LowPriorityHistory"_s, u"RequirePassword"_s, u"ShowInHistory"_s, u"historyBehavior"_s}));
        QCOMPARE(undoNewest(), u"done"_s);
        QCOMPARE(get(u"kscreenlockerrc"_s), QByteArray("[Daemon]\nRequirePassword=true\n"));
    }

    // KWin holds the shortcuts and writes them itself: while it is asked, no file may be locked
    void shortcutsAskedWithoutLocks()
    {
        put(u"kglobalshortcutsrc"_s, "[kwin]\nCut=Meta+X,Meta+X,Cut\n");
        put(u"kwinrc"_s, "[Windows]\nPlacement=Smart\n");
        begin();
        const QByteArray changed = "[kwin]\nCut=Meta+Y,Meta+X,Cut\n";
        put(u"kglobalshortcutsrc"_s, changed);
        put(u"kwinrc"_s, "[Windows]\nPlacement=Random\n");
        QTRY_COMPARE(m_history->count(), 1);
        const auto after = [](const QList<Change> &) {
            return true;
        };
        // refused: nothing is written
        m_history->setTellers([](const QList<Change> &, bool) { return false; }, after);
        QCOMPARE(undoNewest(), u"failed"_s);
        QCOMPARE(get(u"kglobalshortcutsrc"_s), changed);
        QCOMPARE(get(u"kwinrc"_s), QByteArray("[Windows]\nPlacement=Random\n"));
        // answered, while it writes the file itself and somebody else changes the other setting
        bool free = true;
        m_history->setTellers([&](const QList<Change> &, bool) {
            for (const QString &name : {u"kglobalshortcutsrc"_s, u"kwinrc"_s}) {
                QLockFile lock(config(name) + u".lock"_s);
                free = free && lock.tryLock(0);
            }
            put(u"kglobalshortcutsrc"_s, "[kwin]\nCut=Meta+X,Meta+X,Cut\nNew=Meta+N,Meta+N,New\n");
            put(u"kwinrc"_s, "[Windows]\nPlacement=Centered\n");
            return true;
        }, after);
        QCOMPARE(undoNewest(), u"partly"_s);
        QVERIFY(free);
        QCOMPARE(get(u"kglobalshortcutsrc"_s), QByteArray("[kwin]\nCut=Meta+X,Meta+X,Cut\nNew=Meta+N,Meta+N,New\n"));
        QCOMPARE(get(u"kwinrc"_s), QByteArray("[Windows]\nPlacement=Centered\n"));
    }

    // the key that would come back is of another action now: asked first
    void shortcutTakenMeanwhile()
    {
        put(u"kglobalshortcutsrc"_s, "[kwin]\nCut=Meta+X,Meta+X,Cut\n");
        begin();
        const QByteArray changed = "[kwin]\nCut=Meta+Y,Meta+X,Cut\n";
        put(u"kglobalshortcutsrc"_s, changed);
        QTRY_COMPARE(m_history->count(), 1);
        int asked = 0;
        bool taken = false;
        m_history->setTellers([&](const QList<Change> &, bool take) { taken = take; return ++asked > 0; }, {});
        // (who has the key cannot be known)
        m_history->setHolders([](const QList<Change> &) { return std::nullopt; });
        QCOMPARE(undoNewest(), u"failed"_s);
        QCOMPARE(asked, 0);
        m_history->setHolders([&](const QList<Change> &changes) {
            QLockFile lock(config(u"kglobalshortcutsrc.lock"_s));
            const bool free = lock.tryLock(0);
            return free && changes.size() == 1 && changes.constFirst().after.raw == "Meta+X,Meta+X,Cut"_L1 ? QList<Holder>{{u"Meta+X"_s, u"Paste"_s, u"KWin"_s}} : QList<Holder>();
        });
        const QJsonObject answer = m_history->undo(newest()["id"_L1].toInteger(), false);
        QCOMPARE(answer["result"_L1].toString(), u"changed"_s);
        QCOMPARE(answer["taken"_L1].toArray().size(), 1);
        QCOMPARE(answer["taken"_L1][0]["action"_L1].toString(), u"Paste"_s);
        QCOMPARE(asked, 0);
        QCOMPARE(get(u"kglobalshortcutsrc"_s), changed);
        QCOMPARE(undoNewest(true), u"done"_s);
        QCOMPARE(asked, 1);
        QVERIFY(taken);
        QCOMPARE(get(u"kglobalshortcutsrc"_s), QByteArray("[kwin]\nCut=Meta+X,Meta+X,Cut\n"));
    }

    void shortcuts()
    {
        put(u"kglobalshortcutsrc"_s, "[kwin]\nCut=Meta+X,Meta+X,Taglia\n");
        begin();
        // a program introduces itself, and the language changes
        put(u"kglobalshortcutsrc"_s, "[kwin]\nCut=Meta+X,Meta+X,Cut\n[new]\n_k_friendly_name=New\nOpen=Meta+N,Meta+N,Open\n");
        QTest::qWait(400);
        QCOMPARE(m_history->count(), 0);
        put(u"kglobalshortcutsrc"_s, "[kwin]\nCut=Meta+\\\\,,Meta+X,Cut\n[new]\nOpen=Meta+N,Meta+N,Open\n[services][a.desktop]\n_launch=Meta+E\n");
        QTRY_COMPARE(m_history->count(), 1);
        QCOMPARE(newest()["changes"_L1].toArray().size(), 2);
        QCOMPARE(undoNewest(), u"done"_s);
        QCOMPARE(get(u"kglobalshortcutsrc"_s), QByteArray("[kwin]\nCut=Meta+X,Meta+X,Cut\n[new]\nOpen=Meta+N,Meta+N,Open\n"));
        QCOMPARE(m_history->entries(9).at(1)["state"_L1].toString(), u"back"_s);
    }

    // the theme's values are in a folder of their own, made the first time a theme is applied
    void themeFolderMadeLater()
    {
        begin();
        QVERIFY(QDir().mkpath(config(u"kdedefaults"_s)));
        QTest::qWait(50);
        put(u"kdedefaults/kdeglobals"_s, "[General]\nColorScheme=BreezeNG\n");
        QTRY_COMPARE(m_history->count(), 1);
        QCOMPARE(newest()["changes"_L1][0]["file"_L1].toString(), u"kdedefaults/kdeglobals"_s);
    }

    void themeUndoneAndAutomatic()
    {
        QVERIFY(QDir().mkpath(config(u"kdedefaults"_s)));
        const auto theme = [this](const QByteArray &name, const QByteArray &automatic, const QByteArray &more = {}) {
            put(u"kdedefaults/package"_s, name);
            put(u"kdedefaults/kwinrc"_s, "[org.kde.kdecoration2]\ntheme=" + name + '\n');
            put(u"kdeglobals"_s, "[KDE]\nAutomaticLookAndFeel=" + automatic + "\nDefaultDarkLookAndFeel=dark\nDefaultLightLookAndFeel=light\nLookAndFeelPackage=" + name + '\n' + more);
        };
        theme("light", "false");
        begin();
        theme("dark", "false");
        QTRY_COMPARE(m_history->count(), 1);
        QCOMPARE(undoNewest(), u"done"_s);
        QCOMPARE(get(u"kdedefaults/package"_s), QByteArray("light"));
        QCOMPARE(get(u"kdedefaults/kwinrc"_s), QByteArray("[org.kde.kdecoration2]\ntheme=light\n"));
        // switched on: an entry; then the evening comes: none
        theme("light", "true");
        QTRY_COMPARE(m_history->count(), 3);
        theme("dark", "true");
        QTest::qWait(400);
        QCOMPARE(m_history->count(), 3);
        // the morning, and something of the user's in the same moment
        theme("light", "true", "SingleClick=true\n");
        QTRY_COMPARE(m_history->count(), 4);
        QCOMPARE(newest()["changes"_L1].toArray().size(), 1);
    }

    // the accent taken from the wallpaper changes with every picture
    void wallpaperColours()
    {
        const auto colours = [this](const QByteArray &accent, const QByteArray &wallpaper, const QByteArray &scheme, const QByteArray &more = {}) {
            put(u"kdeglobals"_s, "[Colors:View]\nDecorationFocus=" + accent + "\n\n[General]\nColorScheme=" + scheme + "\nColorSchemeHash=" + accent
                    + "\naccentColorFromWallpaper=" + wallpaper + "\n\n[WM]\nactiveBlend=" + accent + '\n' + more);
        };
        colours("1,1,1", "false", "Light");
        begin();
        colours("2,2,2", "false", "Light"); // (by hand)
        QTRY_COMPARE(m_history->count(), 1);
        colours("3,3,3", "true", "Light"); // (switched on)
        QTRY_COMPARE(m_history->count(), 2);
        colours("4,4,4", "true", "Light");
        QTest::qWait(400);
        QCOMPARE(m_history->count(), 2);
        // the font of the title bars is kept among their colours
        colours("4,4,5", "true", "Light", "activeFont=Noto Sans,12\n");
        QTRY_COMPARE(m_history->count(), 3);
        QCOMPARE(newest()["changes"_L1].toArray().size(), 1);
        colours("4,4,5", "true", "Light");
        QTRY_COMPARE(m_history->count(), 4);
        // something of the user's in the same moment
        colours("5,5,5", "true", "Light", "\n[KDE]\nSingleClick=true\n");
        QTRY_COMPARE(m_history->count(), 5);
        QCOMPARE(newest()["changes"_L1].toArray().size(), 1);
        // another scheme, by hand
        colours("6,6,6", "true", "Dark", "\n[KDE]\nSingleClick=true\n");
        QTRY_COMPARE(m_history->count(), 6);
    }

    // changed while the service was off: noted at its start, with the date of the file
    void changedWhileOff()
    {
        put(u"kwinrc"_s, "[Windows]\nPlacement=Smart\n");
        begin();
        m_history.reset();
        put(u"kwinrc"_s, "[Windows]\nPlacement=Random\n");
        QFile file(config(u"kwinrc"_s));
        QVERIFY(file.open(QIODevice::ReadWrite));
        const QDateTime yesterday = QDateTime::currentDateTime().addDays(-1);
        QVERIFY(file.setFileTime(yesterday, QFileDevice::FileModificationTime));
        file.close();
        begin();
        QCOMPARE(m_history->count(), 1);
        QCOMPARE(newest()["time"_L1].toInteger() / 1000, yesterday.toSecsSinceEpoch());
    }

    // the last line cut short by a crash: the entries that come after it are not lost with it
    void lineCutShort()
    {
        put(u"kwinrc"_s, "[Windows]\nPlacement=Smart\n");
        begin();
        put(u"kwinrc"_s, "[Windows]\nPlacement=Random\n");
        QTRY_COMPARE(m_history->count(), 1);
        for (const QByteArray &rest : {QByteArray("{\"id\":2,\"cha"), QByteArray()}) {
            m_history.reset();
            QFile file(entriesFile(folder()));
            QVERIFY(file.open(QIODevice::ReadWrite));
            if (rest.isEmpty()) {
                QVERIFY(file.resize(file.size() - 1)); // (a whole entry, without its end of line)
            } else {
                file.seek(file.size());
                file.write(rest);
            }
            file.close();
            begin();
            const int count = m_history->count();
            put(u"kwinrc"_s, "[Windows]\nPlacement=Centered" + QByteArray::number(count) + '\n');
            QTRY_COMPARE(m_history->count(), count + 1);
            begin();
            QCOMPARE(m_history->count(), count + 1);
        }
        QCOMPARE(m_history->count(), 3);
        // and while it runs: a full disk, then room again
        QFile file(entriesFile(folder()));
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Append));
        file.write("{\"id\":9,\"cha");
        file.close();
        put(u"kwinrc"_s, "[Windows]\nPlacement=Smart\n");
        QTRY_COMPARE(m_history->count(), 4);
        begin();
        QCOMPARE(m_history->count(), 4);
    }

    // with the service off, the page takes away what is too old
    void oldEntriesForgotten()
    {
        QVERIFY(QDir().mkpath(folder()));
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const auto write = [&](const QList<qint64> &days) {
            QFile file(entriesFile(folder()));
            QVERIFY(file.open(QIODevice::WriteOnly));
            qint64 id = 0;
            for (qint64 day : days) {
                const Entry entry{++id, now - day * 24 * 3600 * 1000, 0, {Change{u"kwinrc"_s, u"Windows"_s, u"Placement"_s, {true, {}, u"a"_s}, {true, {}, u"b"_s}}}};
                file.write(QJsonDocument(toJson(entry)).toJson(QJsonDocument::Compact) + '\n');
            }
        };
        write({200, 91, 89, 1});
        forgetOldEntries(folder());
        begin();
        QCOMPARE(m_history->count(), 2);
        QCOMPARE(newest()["id"_L1].toInteger(), 4);
        m_history.reset();
        QVERIFY(QFile::remove(snapshotFile(folder())));
        write({200, 91});
        forgetOldEntries(folder());
        QVERIFY(!QFile::exists(folder()));
    }

    void privateAndBounded()
    {
        QVERIFY(QDir().mkpath(folder()));
        QFile old(entriesFile(folder()));
        QVERIFY(old.open(QIODevice::WriteOnly));
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const auto line = [](qint64 id, qint64 time) {
            Entry entry{id, time, 0, {Change{u"kwinrc"_s, u"Windows"_s, u"Placement"_s, {true, {}, u"a"_s}, {true, {}, u"b"_s}}}};
            return QJsonDocument(toJson(entry)).toJson(QJsonDocument::Compact) + '\n';
        };
        old.write(line(1, now - 91LL * 24 * 3600 * 1000));
        for (int i = 2; i < 2400; ++i) {
            old.write(line(i, now - 1000));
        }
        old.write("{\"id\":99,\"cha"); // (cut short)
        old.close();
        begin();
        QCOMPARE(m_history->count(), 1800);
        put(u"kwinrc"_s, "[Windows]\nPlacement=Random\nTitle=" + QByteArray(20000, 'x') + '\n');
        QTRY_COMPARE(m_history->count(), 1801);
        QCOMPARE(newest()["id"_L1].toInteger(), 2400);
        QVERIFY(QFileInfo(entriesFile(folder())).size() < 1024 * 1024);
        const auto others = QFile::ReadGroup | QFile::WriteGroup | QFile::ReadOther | QFile::WriteOther;
        for (const QString &path : {entriesFile(folder()), snapshotFile(folder()), folder()}) {
            QVERIFY(!(QFile::permissions(path) & others));
        }
        // the one that was too long says so, and the other goes back
        QCOMPARE(undoNewest(), u"partly"_s);
        m_history->clear();
        QCOMPARE(m_history->count(), 0);
        QVERIFY(!QFile::exists(entriesFile(folder())));
        m_history.reset();
        removeHistory(folder());
        QVERIFY(!QFile::exists(folder()));
    }
};

QTEST_GUILESS_MAIN(HistoryTest)
#include "historytest.moc"
