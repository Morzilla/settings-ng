/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "keymap.h"
#include "keyrules.h"
#include "layouts.h"

#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace NgKeyRules;

class KeyboardTest : public QObject
{
    Q_OBJECT

    QTemporaryDir m_folder;
    const System m_plain{u"it"_s, {}, {}};

    QString path(const QString &file) const
    {
        return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u'/' + file;
    }
    void put(const QString &file, const QByteArray &text) const
    {
        QFile out(path(file));
        out.setPermissions(QFile::ReadOwner | QFile::WriteOwner);
        QVERIFY(out.open(QIODevice::WriteOnly));
        out.write(text);
    }
    QByteArray got(const QString &file) const
    {
        QFile in(path(file));
        return in.open(QIODevice::ReadOnly) ? in.readAll() : QByteArray();
    }

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(m_folder.isValid());
        qputenv("XDG_CONFIG_HOME", m_folder.path().toUtf8());
        qputenv("XDG_CONFIG_DIRS", (m_folder.path() + u"/none"_s).toUtf8());
        QVERIFY(path(u"x"_s).startsWith(m_folder.path()));
    }

    void init()
    {
        QFile::remove(m_folder.path() + u"/none/kxkbrc"_s);
        for (const QString &file : {u"kxkbrc"_s, u"kcminputrc"_s}) {
            QFile::setPermissions(path(file), QFile::ReadOwner | QFile::WriteOwner);
            QFile::remove(path(file));
        }
    }

    // --- the options

    void groups()
    {
        const QStringList options = split(u"grp:alt_shift_toggle, eurosign:e,,compose:ralt,grp_led:scroll,eurosign:e"_s);
        QCOMPARE(options, (QStringList{u"grp:alt_shift_toggle"_s, u"eurosign:e"_s, u"compose:ralt"_s, u"grp_led:scroll"_s}));
        QCOMPARE(inGroup(options, u"grp"_s), u"grp:alt_shift_toggle"_s);
        QCOMPARE(inGroup(options, u"compose"_s), u"compose:ralt"_s);
        QCOMPARE(inGroup(options, u"caps"_s), QString());
        // the others stay, where they were
        QCOMPARE(withGroup(options, u"grp"_s, u"grp:win_space_toggle"_s), (QStringList{u"grp:win_space_toggle"_s, u"eurosign:e"_s, u"compose:ralt"_s, u"grp_led:scroll"_s}));
        QCOMPARE(withGroup(options, u"grp"_s, {}), (QStringList{u"eurosign:e"_s, u"compose:ralt"_s, u"grp_led:scroll"_s}));
        QCOMPARE(withGroup({u"eurosign:e"_s}, u"compose"_s, u"compose:menu"_s), (QStringList{u"eurosign:e"_s, u"compose:menu"_s}));
        // two of a group become one
        QCOMPARE(withGroup({u"grp:toggle"_s, u"a:b"_s, u"grp:caps_toggle"_s}, u"grp"_s, u"grp:win_space_toggle"_s), (QStringList{u"grp:win_space_toggle"_s, u"a:b"_s}));
    }

    void capsLocks()
    {
        QCOMPARE(capsLock({}), QString());
        QCOMPARE(capsLock({u"caps:escape"_s}), u"escape"_s);
        QCOMPARE(capsLock({u"ctrl:nocaps"_s}), u"ctrl"_s);
        QCOMPARE(capsLock({u"caps:ctrl_modifier"_s}), u"ctrl"_s);
        QCOMPARE(capsLock({u"caps:none"_s}), u"none"_s);
        QCOMPARE(capsLock({u"caps:swapescape"_s}), u"caps:swapescape"_s);
        QCOMPARE(capsLock({u"ctrl:lctrl_meta"_s}), QString()); // (that is about Ctrl)
        QCOMPARE(withCapsLock({u"ctrl:nocaps"_s, u"ctrl:lctrl_meta"_s}, u"escape"_s), (QStringList{u"caps:escape"_s, u"ctrl:lctrl_meta"_s}));
        QCOMPARE(withCapsLock({u"ctrl:lctrl_meta"_s}, u"ctrl"_s), (QStringList{u"ctrl:lctrl_meta"_s, u"ctrl:nocaps"_s}));
        QCOMPARE(withCapsLock({u"caps:none"_s}, {}), QStringList());
        // one set by hand is put back as it was
        QCOMPARE(withCapsLock({}, u"caps:swapescape"_s), QStringList{u"caps:swapescape"_s});
        QCOMPARE(capsLockTakenBy({u"compose:caps"_s}), u"compose"_s);
        QCOMPARE(capsLockTakenBy({u"grp:caps_toggle"_s}), u"grp"_s);
        QCOMPARE(capsLockTakenBy({u"lv3:caps_switch"_s}), u"other"_s);
        QCOMPARE(capsLockTakenBy({u"caps:escape"_s, u"grp:win_space_toggle"_s}), QString());
    }

    // --- the files

    void nothingChosen()
    {
        const Settings settings = read({u"it,us"_s, u",intl"_s, u"compose:menu"_s});
        QVERIFY(settings.units.isEmpty());
        QCOMPARE(settings.options, QStringList{u"compose:menu"_s}); // (the computer's)
        QCOMPARE(settings.switchMode, u"Global"_s);
        QCOMPARE(settings.held, u"repeat"_s);
        QCOMPARE(settings.delay, 600);
        QCOMPARE(settings.rate, 25.0);
        QCOMPARE(settings.numLock, 2);
        QVERIFY(settings.locked.isEmpty());
        QVERIFY(words().isEmpty());
    }

    void listWithoutUse()
    {
        // (KWin goes by the list, whatever "Use" says)
        put(u"kxkbrc"_s, "[Layout]\nUse=false\nLayoutList=it,us\nVariantList=,intl\nDisplayNames=,EN\nOptions=caps:none\nSwitchMode=window\n");
        const Settings settings = read(m_plain);
        QCOMPARE(settings.units, (QList<Unit>{{u"it"_s, {}, {}}, {u"us"_s, u"intl"_s, u"EN"_s}}));
        // ("Options" does not count without ResetOldOptions)
        QVERIFY(settings.options.isEmpty());
        QCOMPARE(settings.switchMode, u"Window"_s);
    }

    void oddLists()
    {
        QCOMPARE(unitsFrom(u"it"_s, u"\\0"_s).size(), 1);
        QCOMPARE(unitsFrom(QString(), QString()).size(), 0);
        QCOMPARE(unitsFrom(u"\\0"_s, QString()).size(), 0);
        QCOMPARE(unitsFrom(u"it,us"_s, QString()).value(1).id(), u"us"_s);
        QCOMPARE(unitsFrom(u"it,us"_s, u",intl"_s).value(1).id(), u"us(intl)"_s);
    }

    void writeAndBack()
    {
        const QByteArray before = "[Layout]\nLayoutList=it\nLayoutLoopCount=-1\nModel=pc105\nOptions=eurosign:e\nResetOldOptions=true\n";
        put(u"kxkbrc"_s, before);
        const Words was = words();
        QVERIFY(writeUnits({{u"it"_s, {}, {}}, {u"us"_s, u"intl"_s, {}}}));
        QCOMPARE(read(m_plain).units.size(), 2);
        QByteArray now = got(u"kxkbrc"_s);
        QVERIFY(now.contains("LayoutList=it,us\n"));
        QVERIFY(now.contains("VariantList=,intl\n"));
        QVERIFY(!now.contains("DisplayNames"));
        QVERIFY(now.contains("Use=true\n"));
        QVERIFY(now.contains("Model=pc105\n"));
        QVERIFY(writeOptions({u"eurosign:e"_s, u"caps:escape"_s}, m_plain));
        QVERIFY(got(u"kxkbrc"_s).contains("Options=eurosign:e,caps:escape\n"));
        QVERIFY(writeSwitchMode(u"Window"_s));
        // no variant in any: no word about them
        QVERIFY(writeUnits({{u"it"_s, {}, {}}, {u"us"_s, {}, {}}}));
        QVERIFY(!got(u"kxkbrc"_s).contains("VariantList"));
        QVERIFY(putBack(was));
        QCOMPARE(got(u"kxkbrc"_s), before);
        QVERIFY(!writeUnits({}));
    }

    void fromNoFileAndBack()
    {
        QVERIFY(writeUnits({{u"it"_s, {}, {}}, {u"fr"_s, {}, {}}}));
        QVERIFY(putBack({}));
        QVERIFY(read(m_plain).units.isEmpty());
        QVERIFY(words().isEmpty());
    }

    void noOptions()
    {
        QVERIFY(writeOptions({u"compose:menu"_s}, m_plain));
        QCOMPARE(read(m_plain).options, QStringList{u"compose:menu"_s});
        QVERIFY(writeOptions({}, m_plain));
        QVERIFY(words().isEmpty());
        // where the computer has some, none is a choice
        const System with{u"it"_s, {}, u"caps:none"_s};
        QVERIFY(writeOptions({}, with));
        QVERIFY(read(with).options.isEmpty());
        QVERIFY(got(u"kxkbrc"_s).contains("ResetOldOptions=true"));
    }

    // a file of the system's, under the user's
    void system(const QByteArray &text) const
    {
        QVERIFY(QDir().mkpath(m_folder.path() + u"/none"_s));
        QFile out(m_folder.path() + u"/none/kxkbrc"_s);
        QVERIFY(out.open(QIODevice::WriteOnly));
        out.write(text);
    }

    void backWithOneFixed()
    {
        // (a key that was not changed, fixed by others, is no reason not to go back)
        system("[Layout]\nSwitchMode[$i]=Global\n");
        put(u"kxkbrc"_s, "[Layout]\nLayoutList=it,us\nVariantList=,intl\n");
        const Words was = words();
        QVERIFY(writeUnits({{u"it"_s, {}, {}}}));
        QCOMPARE(read(m_plain).units.size(), 1);
        QVERIFY(putBack(was));
        QCOMPARE(words(), was);
        QVERIFY(!writeSwitchMode(u"Window"_s));
    }

    void labelsFixed()
    {
        system("[Layout]\nDisplayNames[$i]=IT,EN\n");
        QVERIFY(writeUnits({{u"it"_s, {}, u"IT"_s}, {u"us"_s, {}, u"EN"_s}}));
        QVERIFY(writeUnits({{u"us"_s, {}, u"EN"_s}}));
        QCOMPARE(read(m_plain).units.constFirst().layout, u"us"_s);
    }

    void variantsOfTheSystem()
    {
        // (its variants are for its own list, not for the user's)
        system("[Layout]\nLayoutList=it,us\nVariantList=,intl\nDisplayNames=,EN\n");
        QVERIFY(writeUnits({{u"it"_s, {}, {}}}));
        QCOMPARE(read(m_plain).units, (QList<Unit>{{u"it"_s, {}, {}}}));
        QVERIFY(writeUnits({{u"it"_s, {}, {}}, {u"de"_s, {}, {}}}));
        QCOMPARE(read(m_plain).units, (QList<Unit>{{u"it"_s, {}, {}}, {u"de"_s, {}, {}}}));
        QVERIFY(putBack({}));
        QCOMPARE(read(m_plain).units.value(1).id(), u"us(intl)"_s);
    }

    void optionsOfTheSystem()
    {
        system("[Layout]\nOptions=caps:escape\nResetOldOptions=true\n");
        QCOMPARE(read(m_plain).options, QStringList{u"caps:escape"_s});
        QVERIFY(writeOptions({}, m_plain));
        QVERIFY(read(m_plain).options.isEmpty());
        QVERIFY(!words().isEmpty());
        QVERIFY(putBack({}));
        QCOMPARE(read(m_plain).options, QStringList{u"caps:escape"_s});
        // (options the system's file has but does not count)
        system("[Layout]\nOptions=caps:escape\n");
        QVERIFY(writeOptions({}, m_plain));
        QVERIFY(words().isEmpty());
    }

    void readOnly()
    {
        const QByteArray before = "[Layout]\nLayoutList=it\n";
        put(u"kxkbrc"_s, before);
        QFile::setPermissions(path(u"kxkbrc"_s), QFile::ReadOwner);
        // (KConfig replaces a file by another of its name: the folder must be closed too)
        QFile::setPermissions(m_folder.path(), QFile::ReadOwner | QFile::ExeOwner);
        const bool done = writeUnits({{u"it"_s, {}, {}}, {u"us"_s, {}, {}}});
        QFile::setPermissions(m_folder.path(), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        QVERIFY(!done);
        QCOMPARE(got(u"kxkbrc"_s), before);
    }

    void administrator()
    {
        put(u"kxkbrc"_s, "[Layout]\nLayoutList[$i]=it\nOptions[$i]=caps:none\nResetOldOptions[$i]=true\n");
        put(u"kcminputrc"_s, "[Keyboard]\nRepeatDelay[$i]=300\n");
        const Settings settings = read(m_plain);
        QCOMPARE(settings.locked, (QStringList{u"layouts"_s, u"options"_s, u"RepeatDelay"_s}));
        QVERIFY(!writeUnits({{u"it"_s, {}, {}}, {u"us"_s, {}, {}}}));
        QVERIFY(!writeOptions({}, m_plain));
        QVERIFY(!writeHeld({{u"RepeatDelay"_s, u"500"_s}}));
        QVERIFY(writeHeld({{u"RepeatRate"_s, u"40"_s}}));
        QVERIFY(writeSwitchMode(u"Window"_s));
        QCOMPARE(read(m_plain).units.size(), 1);
    }

    void heldDown()
    {
        put(u"kcminputrc"_s, "[Keyboard]\nKeyRepeat=accent\nRepeatRate=120.5\nRepeatDelay=5000\nNumLock=0\n\n[Mouse]\ncursorSize=24\n");
        Settings settings = read(m_plain);
        QCOMPARE(settings.held, u"accent"_s);
        QCOMPARE(settings.rate, 120.5);
        QCOMPARE(settings.delay, 5000);
        QCOMPARE(settings.numLock, 0);
        QVERIFY(writeHeld({{u"KeyRepeat"_s, u"nothing"_s}, {u"RepeatRate"_s, u"33"_s}}));
        settings = read(m_plain);
        QCOMPARE(settings.held, u"nothing"_s);
        QCOMPARE(settings.rate, 33.0);
        QVERIFY(got(u"kcminputrc"_s).contains("cursorSize=24"));
    }

    // --- the names

    void names_data()
    {
        QTest::addColumn<QString>("english");
        QTest::addColumn<QString>("translated");
        QTest::addColumn<QString>("en");
        QTest::addColumn<QString>("it");
        QTest::newRow("base") << u"Belgian"_s << u"Belga"_s << u"Belgian"_s << u"Belga"_s;
        QTest::newRow("country") << u"English (US)"_s << u"Inglese (USA)"_s << u"English (US)"_s << u"Inglese (USA)"_s;
        QTest::newRow("accents") << u"English (US, intl., with dead keys)"_s << u"Inglese (USA, intl., con tasti muti)"_s << u"English (US), with accents"_s << u"Inglese (USA), con accenti"_s;
        QTest::newRow("altgr") << u"English (intl., with AltGr dead keys)"_s << u"Inglese (intl., con tasti muti AltGr)"_s << u"English, accents with AltGr"_s << u"Inglese, accenti con AltGr"_s;
        QTest::newRow("alone") << u"English (US, alt. intl.)"_s << u"Inglese (USA, alt. intl.)"_s << u"English (US), international, the other one"_s << u"Inglese (USA), internazionale, l'altra"_s;
        QTest::newRow("unknown") << u"English (Workman)"_s << u"Inglese (Workman)"_s << u"English, Workman"_s << u"Inglese, Workman"_s;
        QTest::newRow("odd") << u"Greek (polytonic)"_s << u"Greca (politonica)"_s << u"Greek, polytonic"_s << u"Greco, politonica"_s;
    }
    void names()
    {
        QFETCH(QString, english);
        QFETCH(QString, translated);
        QTEST(NgLayouts::plainName(english, translated, false), "en");
        // (the languages' own catalogue speaks only in an Italian session)
        const QString italian = NgLayouts::plainName(english, translated, true);
        QFETCH(QString, it);
        QCOMPARE(italian.section(u' ', 1), it.section(u' ', 1));
    }

    void list()
    {
        const auto all = NgLayouts::readLayouts(u"it"_s);
        QVERIFY(all.size() > 400);
        QSet<QString> names;
        for (const auto &layout : all) {
            QVERIFY2(!names.contains(layout.name), qPrintable(layout.name));
            names.insert(layout.name);
        }
        QVERIFY(NgLayouts::find(all, u"it"_s, QString()));
        QVERIFY(!NgLayouts::find(all, u"it"_s, u"gone"_s));
        const auto *intl = NgLayouts::named(all, u"us"_s, u"English (US, intl., with dead keys)"_s);
        QVERIFY(intl);
        QCOMPARE(intl->variant, u"intl"_s);
        QVERIFY(!NgLayouts::named(all, u"us"_s, u"Italian"_s));
    }

    // two variants of one layout are told apart by the name KWin gives them
    void variants()
    {
        const auto all = NgLayouts::readLayouts(u"en"_s);
        const QString plain = NgKeymap::nameOf(u"us"_s, QString());
        const QString intl = NgKeymap::nameOf(u"us"_s, u"intl"_s);
        QVERIFY(plain != intl);
        QCOMPARE(NgLayouts::variantOf(all, u"us"_s, intl, QString()), u"intl"_s);
        QCOMPARE(NgLayouts::variantOf(all, u"us"_s, intl, u"intl"_s), u"intl"_s);
        QCOMPARE(NgLayouts::variantOf(all, u"us"_s, plain, u"intl"_s), QString());
        // (a name in a language that is not ours tells nothing)
        QCOMPARE(NgLayouts::variantOf(all, u"us"_s, u"Nobody knows"_s, u"intl"_s), u"intl"_s);
        QCOMPARE(NgLayouts::variantOf(all, u"us"_s, QString(), u"intl"_s), u"intl"_s);
        // whatever the layout, by the name inside its keymap it is itself
        for (const auto &layout : all) {
            QCOMPARE(NgLayouts::variantOf(all, layout.code, NgKeymap::nameOf(layout.code, layout.variant), layout.variant), layout.variant);
        }
    }

    void search_data()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<QString>("first");
        QTest::newRow("language") << u"italian"_s << u"it"_s;
        QTest::newRow("country") << u"Switzerland"_s << u"ch"_s;
        QTest::newRow("native") << u"русск"_s << u"ru"_s;
        QTest::newRow("native 2") << u"日本"_s << u"jp"_s;
        QTest::newRow("accents") << u"FRANÇAIS"_s << u"fr"_s;
        QTest::newRow("code") << u"us"_s << u"us"_s;
        QTest::newRow("name") << u"english us accents"_s << u"us(intl)"_s;
        QTest::newRow("other") << u"arabic"_s << u"ara"_s;
    }
    void search()
    {
        QFETCH(QString, text);
        QFETCH(QString, first);
        static const auto all = NgLayouts::readLayouts(u"en"_s);
        const auto found = NgLayouts::search(all, text, u"it"_s, u"IT"_s);
        QVERIFY(!found.isEmpty());
        QCOMPARE(found.constFirst()->id(), first);
        QVERIFY(NgLayouts::search(all, text + u"xq"_s, u"it"_s, u"IT"_s).isEmpty());
        QVERIFY(NgLayouts::search(all, QString(), u"it"_s, u"IT"_s).constFirst()->id() == u"it"_s);
    }

    // --- the keys

    void keys()
    {
        using NgKeymap::Sign;
        const auto italian = NgKeymap::keysOf(u"it"_s, QString());
        QCOMPARE(italian.size(), 4);
        QCOMPARE(italian[0].size(), 13);
        QCOMPARE(italian[2].size(), 12);
        QCOMPARE(italian[3].size(), 11);
        QCOMPARE(italian[1][0].plain, (Sign{u"q"_s, false}));
        QCOMPARE(italian[1][0].shift, (Sign{u"Q"_s, false}));
        QCOMPARE(italian[1][0].code, 24);
        QCOMPARE(italian[2][9].plain.text, u"ò"_s);
        QCOMPARE(italian[2][9].altGr.text, u"@"_s);
        QVERIFY(italian[2][9].altGrShift.waits);
        // no third level, and the backslash above
        const auto american = NgKeymap::keysOf(u"us"_s, QString());
        QCOMPARE(american[1].size(), 13);
        QCOMPARE(american[1][12].plain.text, u"\\"_s);
        for (const auto &row : american) {
            for (const auto &key : row) {
                QVERIFY(!key.plain.text.isEmpty());
                QVERIFY(key.altGr.text.isEmpty());
            }
        }
        QVERIFY(NgKeymap::keysOf(u"us"_s, u"intl"_s)[2][10].plain.waits);
        QCOMPARE(NgKeymap::keysOf(u"ru"_s, QString())[1][0].plain.text, u"й"_s);
        QVERIFY(NgKeymap::keysOf(u"it"_s, u"gone"_s).isEmpty());
        QVERIFY(!NgKeymap::exists(u"it"_s, u"gone"_s));
        QVERIFY(NgKeymap::exists(u"it"_s, QString()));
    }

    // every layout of the list makes a keymap, with something on its keys
    void inputMethods()
    {
        // (said of them that they write Latin letters: is it so?)
        const auto all = NgLayouts::readLayouts(u"en"_s);
        for (const QString &code : {u"cn"_s, u"tw"_s, u"jp"_s, u"kr"_s}) {
            const auto *layout = NgLayouts::find(all, code, QString());
            QVERIFY(layout && layout->note.contains("Latin"_L1));
            QCOMPARE(NgKeymap::keysOf(code, QString()).at(2).constFirst().plain.text, u"a"_s);
        }
    }

    void everyLayout()
    {
        const auto all = NgLayouts::readLayouts(u"en"_s);
        for (const auto &layout : all) {
            const auto rows = NgKeymap::keysOf(layout.code, layout.variant);
            QVERIFY2(rows.size() == 4, qPrintable(layout.id()));
            int written = 0;
            for (const auto &row : rows) {
                for (const auto &key : row) {
                    written += key.plain.text.isEmpty() ? 0 : 1;
                }
            }
            // (some variants write little by themselves, and Braille is written with a few keys pressed together)
            const bool whole = layout.variant.isEmpty() && layout.code != "brai"_L1;
            QVERIFY2(written > (whole ? 20 : 0), qPrintable(layout.id() + u' ' + QString::number(written)));
        }
    }

    void rightAlt()
    {
        const QStringList with{u"compose:ralt"_s};
        const QStringList italian = NgKeymap::lost(u"it"_s, QString(), {}, with);
        QVERIFY(italian.size() > 5);
        QCOMPARE(italian.mid(0, 2), (QStringList{u"@"_s, u"#"_s}));
        QVERIFY(NgKeymap::lost(u"us"_s, QString(), {}, with).isEmpty());
        QVERIFY(NgKeymap::lost(u"it"_s, QString(), {}, {u"compose:menu"_s}).isEmpty());
        // another key leads there too
        QVERIFY(NgKeymap::lost(u"it"_s, QString(), {u"lv3:menu_switch"_s}, {u"lv3:menu_switch"_s, u"compose:ralt"_s}).isEmpty());
    }

    void withOptions()
    {
        // (the keys drawn are what one can write now)
        const auto without = NgKeymap::keysOf(u"it"_s, QString(), {u"compose:ralt"_s});
        QCOMPARE(without[2][9].plain.text, u"ò"_s);
        QVERIFY(without[2][9].altGr.text.isEmpty());
        QCOMPARE(NgKeymap::keysOf(u"it"_s, QString(), {u"compose:menu"_s})[2][9].altGr.text, u"@"_s);
        // the digits of another script are not signs one misses
        const QStringList arabic = NgKeymap::lost(u"ara"_s, QString(), {}, {u"compose:ralt"_s});
        for (const QString &sign : arabic) {
            QVERIFY2(!sign.at(0).isDigit(), qPrintable(sign));
        }
    }

    void latinLetters()
    {
        for (const QString &code : {u"it"_s, u"us"_s, u"de"_s, u"fr"_s, u"ch"_s, u"tr"_s, u"pl"_s, u"cz"_s, u"es"_s, u"jp"_s, u"cn"_s}) {
            QVERIFY2(NgKeymap::writesLatin(code, QString()), qPrintable(code));
        }
        QVERIFY(NgKeymap::writesLatin(u"us"_s, u"dvorak"_s));
        for (const QString &code : {u"ru"_s, u"ara"_s, u"gr"_s, u"il"_s, u"ua"_s, u"gone"_s}) {
            QVERIFY2(!NgKeymap::writesLatin(code, QString()), qPrintable(code));
        }
        // (alphabets with no q, w, x, y are Latin all the same)
        const auto all = NgLayouts::readLayouts(u"en"_s);
        for (const auto &layout : all) {
            if (layout.english.contains("Latin, Unicode"_L1) || layout.english.contains("digraphs"_L1)) {
                QVERIFY2(NgKeymap::writesLatin(layout.code, layout.variant), qPrintable(layout.id()));
            } else if (layout.english.contains("Cyrillic"_L1)) {
                QVERIFY2(!NgKeymap::writesLatin(layout.code, layout.variant), qPrintable(layout.id()));
            }
        }
    }

    void lastLatin()
    {
        const Unit it{u"it"_s, {}, {}};
        const Unit us{u"us"_s, {}, {}};
        const Unit ru{u"ru"_s, {}, {}};
        const Unit gr{u"gr"_s, {}, {}};
        const Unit ara{u"ara"_s, {}, {}};
        const Unit ua{u"ua"_s, {}, {}};
        QVERIFY(anyLatin({ru, it}));
        QVERIFY(!anyLatin({ru, gr, ara, ua, it})); // (KWin goes no further than the fourth)
        QVERIFY(losesLatin({it, ru}, {ru}));
        QVERIFY(losesLatin({ru, gr, ara, it, ua}, {ru, gr, ara, ua, it}));
        QVERIFY(!losesLatin({ru, gr, it, ara, ua}, {ru, gr, ara, it, ua}));
        QVERIFY(!losesLatin({us, gr, ara, it, ua}, {us, gr, ara, ua, it}));
        QVERIFY(!losesLatin({ru, gr, ara, ua, it}, {gr, ru, ara, ua, it})); // (there was none already)
        QVERIFY(!losesLatin({}, {}));
    }

    void optionNames()
    {
        QCOMPARE(NgLayouts::optionName(u"grp:nobody_knows"_s), u"grp:nobody_knows"_s);
        QVERIFY(NgLayouts::optionName(u"grp:alt_shift_toggle"_s) != u"grp:alt_shift_toggle"_s);
        // the caps by the names the page gives them
        QVERIFY(!NgLayouts::optionName(u"grp:win_space_toggle"_s).contains("Win"_L1));
        QVERIFY(NgLayouts::optionName(u"grp:win_space_toggle"_s).contains("Meta + "_L1));
    }
};

QTEST_GUILESS_MAIN(KeyboardTest)

#include "keyboardtest.moc"
