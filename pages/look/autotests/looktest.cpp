/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "lookundo.h"
#include "themes.h"

#include <QColor>
#include <QDir>
#include <QFile>
#include <QPointF>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

namespace
{
const QByteArray Globals =
    "[Colors:Window]\nBackgroundNormal=39,41,45\n\n[General]\nColorSchemeHash=aaa\nfont[$d]\n\n[KDE]\nLookAndFeelPackage=ng.dark\n\n[KFileDialog Settings]\nSort by=Name\n";
const QByteArray ThemeGlobals = "[General]\nColorScheme=NgDark\n\n[KDE]\nwidgetStyle=BreezeNG\n";
const QByteArray Ng = "[Common]\nAuroraBodyOpacity=49\nVariant=Aurora\n";
}

class LookTest : public QObject
{
    Q_OBJECT

    std::unique_ptr<QTemporaryDir> m_dir;

    QString config(const QString &name) const
    {
        return m_dir->filePath(u"config/"_s + name);
    }
    QString store() const
    {
        return m_dir->filePath(u"state/undo.json"_s);
    }
    static void put(const QString &path, const QByteArray &data)
    {
        QDir().mkpath(QFileInfo(path).path());
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(data);
    }
    static QByteArray get(const QString &path)
    {
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray("(none)");
    }
    void addTheme(const QString &id, const QByteArray &defaults, bool splash = false)
    {
        const QString folder = m_dir->filePath(u"data/plasma/look-and-feel/"_s + id);
        put(folder + u"/metadata.json"_s, "{\"KPlugin\":{\"Id\":\"" + id.toUtf8() + "\",\"Name\":\"" + id.toUtf8() + "\"}}");
        if (!defaults.isEmpty()) {
            put(folder + u"/contents/defaults"_s, defaults);
        }
        if (splash) {
            put(folder + u"/contents/splash/Splash.qml"_s, "Item{}");
        }
    }
    // what KDE's tool does to the files, for a theme that is not Breeze NG
    void applyOther(const QByteArray &name)
    {
        put(config(u"kdeglobals"_s),
            "[Colors:Header]\nBackgroundNormal=1,1,1\n\n[Colors:Window]\nBackgroundNormal=239,240,241\n\n[General]\nColorSchemeHash=bbb\nfont[$d]\n\n[KDE]\nLookAndFeelPackage=" + name
                + "\n\n[KFileDialog Settings]\nSort by=Date\n");
        put(config(u"kdedefaults/kdeglobals"_s), "[General]\nColorScheme=" + name + "\n\n[KDE]\nwidgetStyle=Breeze\n");
        put(config(u"kdedefaults/plasmarc"_s), "[Theme]\nname=" + name + "\n");
        put(config(u"kdedefaults/package"_s), name);
    }

private Q_SLOTS:
    void init()
    {
        m_dir = std::make_unique<QTemporaryDir>();
        QDir().mkpath(m_dir->filePath(u"config"_s));
        qputenv("XDG_CONFIG_HOME", m_dir->filePath(u"config"_s).toUtf8());
        qputenv("XDG_CONFIG_DIRS", m_dir->filePath(u"config/kdedefaults"_s).toUtf8());
        qputenv("XDG_DATA_HOME", m_dir->filePath(u"data"_s).toUtf8());
        qputenv("XDG_DATA_DIRS", m_dir->filePath(u"none"_s).toUtf8());
        put(config(u"kdeglobals"_s), Globals);
        put(config(u"kdedefaults/kdeglobals"_s), ThemeGlobals);
        put(config(u"kdedefaults/package"_s), "ng.dark");
        put(config(u"breezengrc"_s), Ng);
    }

    void backExactly()
    {
        LookUndo undo(m_dir->filePath(u"config"_s), store());
        const auto before = undo.shot();
        applyOther("other");
        put(config(u"breezengrc"_s), "[Common]\nVariant=Soft\n");
        QVERIFY(undo.record(u"theme"_s, u"Other"_s, before, undo.shot(), {}, false));
        undo.prune(undo.shot());
        QCOMPARE(undo.steps().size(), 1);

        QList<NgHistory::Change> changes;
        LookUndo::Wallpapers walls;
        QVERIFY(undo.undo(1, &changes, &walls));
        QCOMPARE(get(config(u"kdedefaults/kdeglobals"_s)), ThemeGlobals);
        QCOMPARE(get(config(u"kdedefaults/package"_s)), "ng.dark"_ba);
        QCOMPARE(get(config(u"kdedefaults/plasmarc"_s)), "(none)"_ba); // (it was not there)
        QCOMPARE(undo.shot().files.value(u"breezengrc"_s), before.files.value(u"breezengrc"_s));
        const QByteArray globals = get(config(u"kdeglobals"_s));
        QVERIFY(globals.contains("font[$d]"));
        QVERIFY(globals.contains("BackgroundNormal=39,41,45"));
        QVERIFY(globals.contains("ColorSchemeHash=aaa"));
        QVERIFY(!undo.shot().files.value(u"kdeglobals"_s).contains(u"Colors:Header"_s));
        QVERIFY(globals.contains("Sort by=Date")); // (what is not the look's is left alone)
        QVERIFY(undo.steps().isEmpty());
        QVERIFY(!QFile::exists(store()));
    }

    void twoInARow()
    {
        const auto twice = [this](int first) {
            init();
            LookUndo undo(m_dir->filePath(u"config"_s), store());
            const auto start = undo.shot();
            applyOther("one");
            const auto middle = undo.shot();
            undo.record(u"theme"_s, u"One"_s, start, middle, {{0, {{u"Image"_s, u"mine"_s}}}}, false);
            applyOther("two");
            undo.record(u"theme"_s, u"Two"_s, middle, undo.shot(), {{0, {{u"Image"_s, u"of one"_s}}}}, false);

            // (a program closed and opened again knows them too)
            LookUndo again(m_dir->filePath(u"config"_s), store());
            QCOMPARE(again.steps().size(), 2);
            again.prune(again.shot());
            QCOMPARE(again.steps().size(), 2);
            QList<NgHistory::Change> changes;
            LookUndo::Wallpapers walls;
            QVERIFY(again.undo(first, &changes, &walls));
            QVERIFY(!changes.isEmpty());
            QCOMPARE(walls.value(0).value(u"Image"_s).toString(), first == 1 ? u"of one"_s : u"mine"_s);
            QCOMPARE(get(config(u"kdedefaults/package"_s)), first == 1 ? "one"_ba : "ng.dark"_ba);
            again.prune(again.shot());
            QCOMPARE(again.steps().size(), 2 - first);
            if (first == 1) {
                QVERIFY(again.undo(1, &changes, &walls));
            }
            QCOMPARE(get(config(u"kdedefaults/kdeglobals"_s)), ThemeGlobals);
            QCOMPARE(again.shot().files.value(u"kdedefaults/kdeglobals"_s), start.files.value(u"kdedefaults/kdeglobals"_s));
        };
        twice(1);
        twice(2);
    }

    // one colour after the other is one step, and none when one comes back by hand
    void accents()
    {
        LookUndo undo(m_dir->filePath(u"config"_s), store());
        const auto set = [&](const QByteArray &accent) {
            const auto before = undo.shot();
            QByteArray text = Globals;
            put(config(u"kdeglobals"_s), accent.isEmpty() ? text : text.replace("[General]\n", QByteArray("[General]\nAccentColor=" + accent + '\n')));
            undo.record(u"accent"_s, QString(), before, undo.shot(), {}, false);
        };
        set("1,2,3");
        set("4,5,6");
        QCOMPARE(undo.steps().size(), 1);
        set("");
        QCOMPARE(undo.steps().size(), 0);
        set("7,8,9");
        QList<NgHistory::Change> changes;
        LookUndo::Wallpapers walls;
        QVERIFY(undo.undo(1, &changes, &walls));
        QCOMPARE(get(config(u"kdeglobals"_s)), Globals);
    }

    // changed elsewhere since: there is no way back to offer
    void stale()
    {
        LookUndo undo(m_dir->filePath(u"config"_s), store());
        const auto before = undo.shot();
        applyOther("one");
        undo.record(u"theme"_s, u"One"_s, before, undo.shot(), {}, false);
        applyOther("elsewhere");
        undo.prune(undo.shot());
        QVERIFY(undo.steps().isEmpty());
    }

    // the automatic change turned on in the evening, taken back in the morning: the theme of the evening comes back
    void morning()
    {
        const QByteArray own = QByteArray(Globals) + "\n[Icons]\nTheme=mine\n";
        const auto automatic = [](QByteArray text) {
            return text.replace("[KDE]\n", "[KDE]\nAutomaticLookAndFeel=true\n");
        };
        // what Plasma does at dawn: the icons are the theme's, and what was the user's own goes
        const auto dawn = [&] {
            applyOther("light");
            QByteArray text = get(config(u"kdeglobals"_s));
            put(config(u"kdeglobals"_s), automatic(text.replace("[KDE]\n", "[KDE]\nframeContrast=0.2\n")));
        };
        put(config(u"kdeglobals"_s), own);
        LookUndo undo(m_dir->filePath(u"config"_s), store());
        const auto before = undo.shot();
        put(config(u"kdeglobals"_s), automatic(own));
        undo.record(u"mode"_s, QString(), before, undo.shot(), {}, false);
        // a colour chosen meanwhile is over with the theme it was put on
        const auto evening = undo.shot();
        put(config(u"kdeglobals"_s), automatic(own).replace("[General]\n", "[General]\nLastX=1\nAccentColor=1,2,3\n"));
        undo.record(u"accent"_s, QString(), evening, undo.shot(), {}, false);
        put(config(u"kdeglobals"_s), automatic(own));
        undo.prune(undo.shot());
        QCOMPARE(undo.steps().size(), 1);

        dawn();
        undo.prune(undo.shot());
        QCOMPARE(undo.steps().size(), 1);
        QList<NgHistory::Change> changes;
        LookUndo::Wallpapers walls;
        QVERIFY(undo.undo(1, &changes, &walls));
        QCOMPARE(get(config(u"kdedefaults/kdeglobals"_s)), ThemeGlobals);
        QCOMPARE(get(config(u"kdedefaults/package"_s)), "ng.dark"_ba);
        QCOMPARE(get(config(u"kdedefaults/plasmarc"_s)), "(none)"_ba);
        auto now = undo.shot().files.value(u"kdeglobals"_s);
        auto was = before.files.value(u"kdeglobals"_s);
        now.remove(u"KFileDialog Settings"_s);
        was.remove(u"KFileDialog Settings"_s);
        QCOMPARE(now, was);

        // what the user has chosen after it is not Plasma's doing, and stays
        put(config(u"kdeglobals"_s), own);
        const auto again = undo.shot();
        put(config(u"kdeglobals"_s), automatic(own));
        undo.record(u"mode"_s, QString(), again, undo.shot(), {}, false);
        put(config(u"kdeglobals"_s), automatic(own).replace("Theme=mine", "Theme=newer"));
        QVERIFY(undo.undo(1, &changes, &walls));
        QCOMPARE(undo.shot().files.value(u"kdeglobals"_s).value(u"Icons"_s).value(u"Theme"_s).raw, u"newer"_s);
    }

    // who leaves the page at once finds the way back there later
    void pending()
    {
        const LookUndo::Wallpapers walls{{0, {{u"wallpaperPlugin"_s, u"org.kde.color"_s}, {u"Color"_s, QColor(47, 111, 106)}}},
                                         {1, {{u"wallpaperPlugin"_s, u"odd"_s}, {u"What"_s, QVariant::fromValue(QPointF(1, 2))}}}};
        LookUndo::Shot before;
        {
            LookUndo undo(m_dir->filePath(u"config"_s), store());
            before = undo.shot();
            undo.begin({.kind = u"theme"_s, .name = u"Other"_s, .wallpapers = walls, .own = {{u"icons"_s, u"mine"_s}}, .expected = LookUndo::expectedOf(u"other"_s, u"other"_s)});
        }
        LookUndo undo(m_dir->filePath(u"config"_s), store());
        QVERIFY(undo.pending());
        QVERIFY(!LookUndo::isDone(*undo.pending(), undo.shot()));
        applyOther("other");
        const LookUndo::Pending pending = *undo.pending();
        QVERIFY(LookUndo::isDone(pending, undo.shot()));
        QCOMPARE(pending.own.value(u"icons"_s), u"mine"_s);
        QCOMPARE(pending.wallpapers.size(), 1); // (what cannot be sent back as it was is not promised)
        QCOMPARE(pending.wallpapers.value(0).value(u"Color"_s).value<QColor>(), QColor(47, 111, 106));
        QVERIFY(undo.record(pending.kind, pending.name, pending.before, undo.shot(), pending.wallpapers, false, {u"icons"_s}));
        QVERIFY(!undo.pending());

        LookUndo again(m_dir->filePath(u"config"_s), store());
        QVERIFY(!again.pending());
        QCOMPARE(again.steps().size(), 1);
        QCOMPARE(again.steps().constFirst().replaced, QStringList{u"icons"_s});
        QList<NgHistory::Change> changes;
        LookUndo::Wallpapers back;
        QVERIFY(again.undo(1, &changes, &back));
        QCOMPARE(back.value(0).value(u"Color"_s).value<QColor>(), QColor(47, 111, 106));
        QCOMPARE(get(config(u"kdedefaults/kdeglobals"_s)), ThemeGlobals);
        QCOMPARE(get(config(u"kdedefaults/plasmarc"_s)), "(none)"_ba);
        QVERIFY(get(config(u"kdeglobals"_s)).contains("Sort by=Date"));
    }

    // one file that cannot be written: none is, and one can try again
    void allOrNothing()
    {
        LookUndo undo(m_dir->filePath(u"config"_s), store());
        const auto before = undo.shot();
        applyOther("other");
        undo.record(u"theme"_s, u"Other"_s, before, undo.shot(), {}, false);
        const auto after = undo.shot();
        QFile locked(config(u"kdedefaults/plasmarc"_s));
        QVERIFY(locked.setPermissions(QFile::ReadOwner));
        if (QFileInfo(locked).isWritable()) {
            QSKIP("run by root");
        }
        QList<NgHistory::Change> changes;
        LookUndo::Wallpapers walls;
        QVERIFY(!undo.undo(1, &changes, &walls));
        QVERIFY(changes.isEmpty());
        QCOMPARE(undo.shot(), after);
        QCOMPARE(undo.steps().size(), 1);
        QVERIFY(locked.setPermissions(QFile::ReadOwner | QFile::WriteOwner));
        QVERIFY(undo.undo(1, &changes, &walls));
        QCOMPARE(get(config(u"kdedefaults/kdeglobals"_s)), ThemeGlobals);
    }

    // what the user has chosen besides the theme
    void ownParts()
    {
        addTheme(u"ng.dark"_s, "[kdeglobals][General]\nColorScheme=NgDark\n[kdeglobals][Icons]\nTheme=ngicons\n[kdeglobals][KDE]\nwidgetStyle=BreezeNG\n");
        put(config(u"kdedefaults/kdeglobals"_s), "[Icons]\nTheme=ngicons\n\n[KDE]\nwidgetStyle=BreezeNG\n");
        QVERIFY(NgThemes::ownParts().isEmpty());
        put(config(u"kdeglobals"_s), QByteArray(Globals) + "\n[Icons]\nTheme=mine\n");
        const auto own = NgThemes::ownParts();
        QCOMPARE(own.keys(), QStringList{u"icons"_s});
        QVERIFY(NgThemes::replaced(own).isEmpty());
        put(config(u"kdeglobals"_s), Globals);
        QCOMPARE(NgThemes::replaced(own), QStringList{u"icons"_s});
    }

    void themes()
    {
        put(m_dir->filePath(u"data/color-schemes/NgDark.colors"_s), "[Colors:Window]\nBackgroundNormal=39,41,45\n");
        put(m_dir->filePath(u"data/color-schemes/NgLight.colors"_s), "[Colors:Window]\nBackgroundNormal=240,240,240\n");
        put(m_dir->filePath(u"data/color-schemes/123-Store.colors"_s), "[Colors:Window]\nBackgroundNormal=240,240,240\n");
        addTheme(u"ng"_s, "[kdeglobals][General]\nColorScheme=NgDark\n");
        addTheme(u"ng.light"_s, "[kdeglobals][General]\nColorScheme=NgLight\n", true);
        addTheme(u"empty"_s, {});
        put(m_dir->filePath(u"data/plasma/look-and-feel/broken/metadata.json"_s), "{ not json");
        put(m_dir->filePath(u"data/plasma/look-and-feel/nothing/readme"_s), "x");

        const auto all = NgThemes::installed();
        QCOMPARE(all.size(), 3); // (without the two that say nothing of themselves)
        QVERIFY(!NgThemes::theme(u"empty"_s).isWhole());
        QVERIFY(!NgThemes::theme(u"../ng"_s).isValid());
        QVERIFY(NgThemes::theme(u"ng"_s).dark);
        QCOMPARE(NgThemes::theme(u"ng.light"_s).parts.value(u"start"_s), u"ng.light"_s);
        QVERIFY(NgThemes::schemeFile(u"Store"_s).endsWith("123-Store.colors"_L1));
        QVERIFY(NgThemes::schemeFile(u"Gone"_s).isEmpty());
        QVERIFY(NgThemes::coloursOf(u"Gone"_s).isEmpty());

        // the one in use and its sister
        put(config(u"kdeglobals"_s), "[KDE]\nLookAndFeelPackage=ng.light\n");
        put(config(u"kdedefaults/kdeglobals"_s), "[General]\nColorScheme=NgLight\n");
        QCOMPARE(NgThemes::pair(all).light, u"ng.light"_s);
        QCOMPARE(NgThemes::pair(all).dark, u"ng"_s);
        QCOMPARE(NgThemes::mode(), u"light"_s);
        // with the automatic change: the two that Plasma uses
        put(config(u"kdeglobals"_s), "[KDE]\nAutomaticLookAndFeel=true\nDefaultDarkLookAndFeel=ng\nLookAndFeelPackage=ng.light\n");
        QCOMPARE(NgThemes::pair(all).light, u"org.kde.breeze.desktop"_s);
        QCOMPARE(NgThemes::pair(all).dark, u"ng"_s);
        QCOMPARE(NgThemes::mode(), u"auto"_s);
    }
};

QTEST_GUILESS_MAIN(LookTest)
#include "looktest.moc"
