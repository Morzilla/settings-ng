/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "commands.h"
#include "entries.h"
#include "parts.h"
#include "sessionrules.h"
#include "units.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTest>

#include <unistd.h>

#include <algorithm>

using namespace Qt::StringLiterals;
using namespace NgSession;

// All of it in a folder of its own: what starts by itself on the computer it runs on is neither read nor written
class SessionTest : public QObject
{
    Q_OBJECT

    QTemporaryDir m_folder;

    QString at(const QString &name) const
    {
        return m_folder.path() + u'/' + name;
    }
    QString mine(const QString &id) const
    {
        return at("config/autostart/"_L1 + id + ".desktop"_L1);
    }
    void put(const QString &path, const QByteArray &text, QFile::Permissions permissions = QFile::ReadOwner | QFile::WriteOwner | QFile::ReadGroup | QFile::ReadOther)
    {
        QVERIFY(QDir().mkpath(QFileInfo(path).path()));
        QFile file(path);
        QVERIFY(file.open(QFile::WriteOnly));
        file.write(text);
        file.setPermissions(permissions);
    }
    static QByteArray get(const QString &path)
    {
        QFile file(path);
        return file.open(QFile::ReadOnly) ? file.readAll() : QByteArray();
    }
    void own(const QString &id, const QByteArray &lines)
    {
        put(mine(id), "[Desktop Entry]\nType=Application\n" + lines);
    }
    void system(const QString &id, const QByteArray &lines)
    {
        put(at("etc/autostart/"_L1 + id + ".desktop"_L1), "[Desktop Entry]\nType=Application\n" + lines);
    }
    static Entry of(const QString &id)
    {
        const QList<Entry> all = entries();
        const auto found = std::ranges::find_if(all, [&id](const Entry &entry) {
            return entry.id == id;
        });
        return found != all.end() ? *found : Entry();
    }

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(m_folder.isValid());
        qputenv("HOME", m_folder.path().toUtf8());
        qputenv("XDG_CONFIG_HOME", at(u"config"_s).toUtf8());
        qputenv("XDG_CONFIG_DIRS", at(u"etc"_s).toUtf8());
        qputenv("XDG_STATE_HOME", at(u"state"_s).toUtf8());
        qputenv("XDG_DATA_HOME", at(u"data"_s).toUtf8());
        qputenv("XDG_CACHE_HOME", at(u"cache"_s).toUtf8());
        qputenv("XDG_CURRENT_DESKTOP", "KDE");
    }
    void init()
    {
        for (const char *name : {"config", "etc", "state", "data"}) {
            QDir(at(QString::fromLatin1(name))).removeRecursively();
            QVERIFY(QDir().mkpath(at(QString::fromLatin1(name))));
        }
    }

    void words_data()
    {
        QTest::addColumn<QString>("line");
        QTest::addColumn<QStringList>("words");
        QTest::newRow("plain") << u"one two  three"_s << QStringList{u"one"_s, u"two"_s, u"three"_s};
        QTest::newRow("quotes") << u"\"/opt/My App/run\" 'a b' \"\""_s << QStringList{u"/opt/My App/run"_s, u"a b"_s, u""_s};
        QTest::newRow("escapes") << u"\"a\\\"b\" c\\ d"_s << QStringList{u"a\"b"_s, u"c d"_s};
        QTest::newRow("empty") << u"   "_s << QStringList{};
    }
    void words()
    {
        QFETCH(QString, line);
        QTEST(wordsOf(line), "words");
    }
    void quoting()
    {
        for (const QString &word : {u"plain"_s, u"with space"_s, u"q\"uote"_s, u"it's"_s, u"back\\slash"_s, u"100%"_s, u"日本語"_s}) {
            const auto line = quoted(word);
            QVERIFY(line);
            QCOMPARE(wordsOf(QString(*line).replace("%%"_L1, "%"_L1)), QStringList{word});
        }
        QVERIFY(!quoted(u"$HOME"_s));
        QVERIFY(!quoted(u"`date`"_s));
        QCOMPARE(shown(u"app %U --at 50%%"_s), u"app --at 50%"_s);
        QCOMPARE(shown(u"app --open %f"_s), u"app --open"_s);
    }
    void programs()
    {
        QCOMPARE(programOf(u"env A=1 -u B kate %U"_s).flatpak, QString());
        QCOMPARE(programOf(u"env A=1 kate %U"_s).name, u"kate"_s);
        QCOMPARE(programOf(u"env -u XDG_ACTIVATION_TOKEN --chdir /tmp A=1 kate"_s).name, u"kate"_s);
        QCOMPARE(programOf(u"env --unset=A -i kate"_s).name, u"kate"_s);
        QCOMPARE(programOf(u"\"/opt/My App/run\" -x"_s).name, u"/opt/My App/run"_s);
        QCOMPARE(programOf(u"/usr/bin/flatpak run --branch=stable --command=x org.example.App//stable @@u %U @@"_s).flatpak, u"org.example.App"_s);
        QCOMPARE(programOf(u""_s).name, QString());
        QVERIFY(isThere({.name = u"sh"_s, .flatpak = {}}));
        QVERIFY(!isThere({.name = u"no-such-program-here"_s, .flatpak = {}}));
        QVERIFY(!isThere({.name = u"~/run.sh"_s, .flatpak = {}}));
    }
    void sameCommands_data()
    {
        QTest::addColumn<QString>("line");
        QTest::addColumn<QString>("launcher");
        QTest::addColumn<bool>("same");
        QTest::newRow("the same") << u"sh"_s << u"sh"_s << true;
        QTest::newRow("codes") << u"sh"_s << u"sh %U"_s << true;
        QTest::newRow("with its folder") << u"/usr/bin/sh"_s << u"sh"_s << true;
        QTest::newRow("a command") << u"konsole -e /usr/bin/true --delete"_s << u"konsole"_s << false;
        QTest::newRow("another") << u"kate"_s << u"konsole"_s << false;
        QTest::newRow("nothing") << u""_s << u""_s << false;
        const QString flat = u"/usr/bin/flatpak run --branch=stable --arch=x86_64 --command=app --file-forwarding org.example.App @@u %U @@"_s;
        QTest::newRow("flatpak") << u"flatpak run org.example.App"_s << flat << true;
        QTest::newRow("flatpak, branch") << u"flatpak run org.example.App//stable"_s << flat << true;
        QTest::newRow("flatpak, words") << u"flatpak run org.example.App --delete"_s << flat << false;
        QTest::newRow("flatpak, command") << u"flatpak run --command=sh org.example.App"_s << flat << false;
    }
    void sameCommands()
    {
        QFETCH(QString, line);
        QFETCH(QString, launcher);
        QTEST(sameAs(line, launcher), "same");
    }
    void delays()
    {
        QCOMPARE(*delayed(u"kate %U"_s, 10), u"sh -c \"sleep 10; exec kate\""_s);
        QCOMPARE(*delayed(u"\"/opt/My App/run\" -x"_s, 5), u"sh -c \"sleep 5; exec '/opt/My App/run' -x\""_s);
        QVERIFY(!delayed(u""_s, 5));
        QVERIFY(!delayed(u"echo \"it's\""_s, 5));
        QVERIFY(!delayed(u"echo \"\\$HOME\""_s, 5));
    }
    void typed()
    {
        put(at(u"data/my run.sh"_s), "#!/bin/sh\ntrue\n", QFile::ReadOwner | QFile::WriteOwner);
        put(at(u"data/list.sh"_s), "true\n");
        put(at(u"data/photo.png"_s), QByteArray("\x89PNG\0", 5));
        QCOMPARE(fromTyped(u"  "_s).problem, u"empty"_s);
        QCOMPARE(fromTyped(u"sh \"open"_s).problem, u"quotes"_s);
        QCOMPARE(fromTyped(u"no-such-program-here -x"_s).problem, u"missing"_s);
        QCOMPARE(fromTyped(u"no-such-program-here -x"_s).program, u"no-such-program-here"_s);
        QCOMPARE(fromTyped(u"true $USER"_s).problem, u"dollar"_s);
        QCOMPARE(fromTyped(at(u"data/photo.png"_s)).problem, u"not"_s);
        QCOMPARE(fromTyped(u"true"_s).exec, u"true"_s);
        QCOMPARE(fromTyped(u"true &"_s).exec, u"true"_s);
        QCOMPARE(fromTyped(u"true done\\&"_s).problem, QString());
        QCOMPARE(wordsOf(fromTyped(u"true done\\&"_s).exec), (QStringList{u"true"_s, u"done&"_s}));
        QCOMPARE(wordsOf(fromTyped(u"true back\\\\&"_s).exec), (QStringList{u"true"_s, u"back\\"_s}));
        QCOMPARE(fromTyped(u"true 'a b' c"_s).exec, u"true \"a b\" c"_s);
        QCOMPARE(fromTyped(u"true && true"_s).exec, u"sh -c \"true && true\""_s);
        QVERIFY(fromTyped(u"true && true"_s).shell);
        QVERIFY(!fromTyped(u"true"_s).shell);
        // (with more than one, the first is looked for)
        QCOMPARE(fromTyped(u"no-such-program-here --x | other"_s).problem, u"missing"_s);
        QCOMPARE(fromTyped(u"no-such-program-here --x | other"_s).program, u"no-such-program-here"_s);
        QCOMPARE(fromTyped(u"A=1 no-such-program-here > /dev/null"_s).problem, u"missing"_s);
        QCOMPARE(fromTyped(u"/no/such/file && true"_s).problem, u"missing"_s);
        QCOMPARE(fromTyped(u"\"data/photo.png\" ; true"_s).problem, u"not"_s);
        QCOMPARE(fromTyped(u"\"data/my run.sh\" > /dev/null"_s).problem, u"permission"_s);
        QCOMPARE(fromTyped(u"\"data/my run.sh\" > /dev/null"_s).file, at(u"data/my run.sh"_s));
        for (const QString &fine : {u"cd / && true"_s, u"A='b c' sleep 1 > /dev/null"_s, u"(sleep 1; true)"_s, u"if true; then true; fi"_s, u"sleep 1|cat"_s}) {
            QCOMPARE(fromTyped(fine).problem, QString());
        }
        const Typed script = fromTyped(u"\"$HOME/data/my run.sh\" 1"_s);
        QCOMPARE(script.problem, u"permission"_s);
        QCOMPARE(script.file, at(u"data/my run.sh"_s));
        QCOMPARE(wordsOf(script.exec), (QStringList{script.file, u"1"_s}));
        // (a list of commands that does not say who reads them)
        QCOMPARE(wordsOf(fromTyped(u"~/data/list.sh"_s).exec), (QStringList{u"sh"_s, at(u"data/list.sh"_s)}));
    }

    void nothing()
    {
        QVERIFY(entries().isEmpty());
        QVERIFY(names().isEmpty());
        QCOMPARE(scripts().before, 0);
    }
    void problems_data()
    {
        QTest::addColumn<QByteArray>("lines");
        QTest::addColumn<QString>("problem");
        QTest::addColumn<bool>("on");
        QTest::newRow("fine") << QByteArray("Exec=true\n") << u""_s << true;
        QTest::newRow("hidden") << QByteArray("Exec=true\nHidden=true\n") << u""_s << false;
        QTest::newRow("hidden, as systemd reads it") << QByteArray("Exec=true\nHidden=1\n") << u""_s << false;
        QTest::newRow("gone") << QByteArray("Exec=no-such-program-here\n") << u"gone"_s << true;
        QTest::newRow("tried") << QByteArray("Exec=true\nTryExec=no-such-program-here\n") << u"gone"_s << true;
        QTest::newRow("nothing") << QByteArray("Name=Nothing\n") << u"nothing"_s << true;
        QTest::newRow("elsewhere") << QByteArray("Exec=true\nOnlyShowIn=GNOME;Unity;\n") << u"elsewhere"_s << true;
        QTest::newRow("not here") << QByteArray("Exec=true\nNotShowIn=KDE;\n") << u"elsewhere"_s << true;
        QTest::newRow("here") << QByteArray("Exec=true\nOnlyShowIn=GNOME;KDE;\n") << u""_s << true;
        QTest::newRow("flatpak gone") << QByteArray("Exec=/usr/bin/env flatpak run no.such.App\n") << (isThere({.name = u"flatpak"_s, .flatpak = u"no.such.App"_s}) ? u""_s : u"gone"_s) << true;
        QTest::newRow("condition") << QByteArray("Exec=true\nX-KDE-autostart-condition=somerc:General:Autostart:false\n") << u"condition"_s << true;
    }
    void problems()
    {
        QFETCH(QByteArray, lines);
        own(u"one"_s, lines);
        QTEST(of(u"one"_s).problem, "problem");
        QTEST(of(u"one"_s).on, "on");
        QVERIFY(of(u"one"_s).own());
    }
    void terminal()
    {
        own(u"one"_s, "Exec=true\nTerminal=true\n");
        QCOMPARE(of(u"one"_s).problem, withSystemd() ? u"terminal"_s : QString());
        // (Plasma opens one, when it is Plasma that starts it)
        put(at(u"config/startkderc"_s), "[General]\nsystemdBoot=false\n");
        QCOMPARE(of(u"one"_s).problem, QString());
    }
    void noName()
    {
        own(u"bare"_s, "Exec=/usr/bin/true --x\n");
        QCOMPARE(of(u"bare"_s).name, u"true"_s);
        QVERIFY(!of(u"bare"_s).icon.isEmpty());
        QVERIFY(::symlink("/no/such/file", QFile::encodeName(mine(u"lost"_s)).constData()) == 0);
        QCOMPARE(of(u"lost"_s).problem, u"gone"_s);
        Steps done;
        QVERIFY(remove(of(u"lost"_s), done));
        QVERIFY(of(u"lost"_s).id.isEmpty());
        QVERIFY(undo(done));
        QCOMPARE(QFileInfo(mine(u"lost"_s)).readSymLink(), u"/no/such/file"_s);
    }

    void turnOwn()
    {
        const QByteArray text = "# mine\n[Desktop Entry]\nType=Application\nExec=true\nX-Odd[it]=x\\sy\n\n[Other]\nKey=1\n";
        put(mine(u"one"_s), text, QFile::ReadOwner | QFile::WriteOwner);
        Steps off, on;
        QVERIFY(turn(of(u"one"_s), false, off));
        QVERIFY(!of(u"one"_s).on);
        QVERIFY(get(mine(u"one"_s)).contains("# mine\n"));
        QVERIFY(get(mine(u"one"_s)).contains("[Other]\nKey=1\n"));
        QVERIFY(turn(of(u"one"_s), true, on));
        QCOMPARE(get(mine(u"one"_s)), text);
        QVERIFY(undo(on));
        QVERIFY(undo(off));
        QCOMPARE(get(mine(u"one"_s)), text);
        QVERIFY(!(QFile::permissions(mine(u"one"_s)) & QFile::ReadOther));
    }
    void turnSystem()
    {
        system(u"part"_s, "Exec=true\nName=Part\n");
        QVERIFY(!of(u"part"_s).own());
        Steps off, on;
        QVERIFY(turn(of(u"part"_s), false, off));
        QVERIFY(!of(u"part"_s).on);
        QVERIFY(!of(u"part"_s).changed);
        QVERIFY(!remove(of(u"part"_s), off));
        QVERIFY(turn(of(u"part"_s), true, on));
        QVERIFY(!QFileInfo::exists(mine(u"part"_s)));
        QVERIFY(of(u"part"_s).on);
        QVERIFY(undo(on));
        QVERIFY(!of(u"part"_s).on);
        QVERIFY(undo(off));
        QVERIFY(!QFileInfo::exists(mine(u"part"_s)));
    }
    void restoreSystem()
    {
        system(u"part"_s, "Exec=true\nName=Part\n");
        own(u"part"_s, "Exec=true --mine\nName=Part\n");
        const QByteArray text = get(mine(u"part"_s));
        QVERIFY(of(u"part"_s).changed);
        Steps done;
        QVERIFY(turn(of(u"part"_s), false, done));
        // (what the user wrote is kept)
        QVERIFY(turn(of(u"part"_s), true, done));
        QCOMPARE(get(mine(u"part"_s)), text);
        Steps back;
        QVERIFY(restore(of(u"part"_s), back));
        QVERIFY(!of(u"part"_s).changed);
        QVERIFY(undo(back));
        QCOMPARE(get(mine(u"part"_s)), text);
    }
    void onlyOff_data()
    {
        QTest::addColumn<QByteArray>("users");
        QTest::newRow("two lines") << QByteArray("[Desktop Entry]\nHidden=true\n");
        QTest::newRow("ours, of an older version") << QByteArray("[Desktop Entry]\nType=Application\nExec=/no/such/program\nName=Old\nHidden=true\nX-NG-Off=true\n");
        QTest::newRow("ours, that would still start") << QByteArray("[Desktop Entry]\nType=Application\nExec=true --old\nName=Old\nHidden=true\nX-NG-Off=true\n");
        QTest::newRow("empty") << QByteArray();
    }
    void onlyOff()
    {
        QFETCH(QByteArray, users);
        system(u"part"_s, "Exec=true\nName=Part\n");
        put(mine(u"part"_s), users);
        const Entry part = of(u"part"_s);
        QCOMPARE(part.name, u"Part"_s);
        QCOMPARE(part.exec, u"true"_s);
        QVERIFY(!part.on && !part.changed && part.problem.isEmpty());
        Steps done;
        QVERIFY(turn(part, true, done));
        QVERIFY(!QFileInfo::exists(mine(u"part"_s)));
        QVERIFY(of(u"part"_s).on);
        QVERIFY(undo(done));
        QCOMPARE(get(mine(u"part"_s)), users);
    }
    void maskedByLink()
    {
        system(u"part"_s, "Exec=true\nName=Part\n");
        QVERIFY(QDir().mkpath(at(u"config/autostart"_s)));
        QVERIFY(QFile::link(u"/dev/null"_s, mine(u"part"_s)));
        QVERIFY(!of(u"part"_s).on);
        Steps done;
        QVERIFY(turn(of(u"part"_s), true, done));
        QVERIFY(of(u"part"_s).on);
        QVERIFY(undo(done));
        QVERIFY(QFileInfo(mine(u"part"_s)).isSymLink());
    }
    void offAcrossAnUpdate()
    {
        system(u"part"_s, "Exec=true\nName=Part\n");
        Steps done;
        QVERIFY(turn(of(u"part"_s), false, done));
        system(u"part"_s, "Exec=true --new\nName=Part\nName[it]=Parte\n");
        QVERIFY(!of(u"part"_s).on && !of(u"part"_s).changed);
        QVERIFY(turn(of(u"part"_s), true, done));
        QVERIFY(!QFileInfo::exists(mine(u"part"_s)));
        QCOMPARE(of(u"part"_s).exec, u"true --new"_s);
    }
    void brokenOverride()
    {
        system(u"part"_s, "Exec=true\nName=Part\n");
        own(u"part"_s, "Exec=/no/such/program\nName=Part\n");
        QCOMPARE(of(u"part"_s).problem, u"gone"_s);
        QVERIFY(of(u"part"_s).changed);
        Steps done;
        QVERIFY(restore(of(u"part"_s), done));
        QVERIFY(of(u"part"_s).on && of(u"part"_s).problem.isEmpty());
        // (off and on again it is still the user's)
        own(u"part"_s, "Exec=/no/such/program --mine\nName=Part\n");
        const QByteArray text = get(mine(u"part"_s));
        QVERIFY(turn(of(u"part"_s), false, done));
        QVERIFY(!of(u"part"_s).on && of(u"part"_s).changed);
        QVERIFY(turn(of(u"part"_s), true, done));
        QCOMPARE(get(mine(u"part"_s)), text);
    }
    void idleParts()
    {
        const QString root = at(u"data/root"_s);
        // (nothing known of the computer: they are listed)
        QVERIFY(!idleHere(u"vmware-user"_s, root));
        QVERIFY(idleHere(u"liveinst-setup"_s, root));
        put(root + "/dev/mapper/live-base"_L1, "");
        QVERIFY(!idleHere(u"liveinst-setup"_s, root));
        put(root + "/sys/class/dmi/id/sys_vendor"_L1, "LENOVO\n");
        QVERIFY(idleHere(u"vmware-user"_s, root) && idleHere(u"vboxclient"_s, root) && idleHere(u"spice-vdagent"_s, root));
        put(root + "/sys/class/dmi/id/sys_vendor"_L1, "VMware, Inc.\n");
        QVERIFY(!idleHere(u"vmware-user"_s, root) && idleHere(u"vboxclient"_s, root));
        put(root + "/sys/class/dmi/id/sys_vendor"_L1, "innotek GmbH\n");
        put(root + "/sys/class/dmi/id/product_name"_L1, "VirtualBox\n");
        QVERIFY(!idleHere(u"vboxclient"_s, root) && idleHere(u"vmware-user"_s, root));
        QVERIFY(!idleHere(u"org.kde.plasmashell"_s, root));
    }
    void systemOnesThatDoNotStart()
    {
        system(u"elsewhere"_s, "Exec=true\nOnlyShowIn=GNOME;\n");
        system(u"off"_s, "Exec=true\nHidden=true\n");
        system(u"gone"_s, "Exec=no-such-program-here\n");
        QVERIFY(entries().isEmpty());
        QCOMPARE(names().size(), 3);
    }

    void linkToLauncher()
    {
        put(at(u"data/applications/app.desktop"_s), "[Desktop Entry]\nType=Application\nExec=true\nName=App\n");
        const QByteArray launcher = get(at(u"data/applications/app.desktop"_s));
        QVERIFY(QDir().mkpath(at(u"config/autostart"_s)));
        QVERIFY(QFile::link(at(u"data/applications/app.desktop"_s), mine(u"app"_s)));
        Steps done;
        QVERIFY(turn(of(u"app"_s), false, done));
        QVERIFY(!of(u"app"_s).on);
        // (the menus read that one: it is not touched)
        QCOMPARE(get(at(u"data/applications/app.desktop"_s)), launcher);
        QVERIFY(undo(done));
        QVERIFY(QFileInfo(mine(u"app"_s)).isSymLink());
        done.clear();
        QVERIFY(remove(of(u"app"_s), done));
        QCOMPARE(get(at(u"data/applications/app.desktop"_s)), launcher);
        QVERIFY(undo(done));
        QCOMPARE(QFileInfo(mine(u"app"_s)).symLinkTarget(), at(u"data/applications/app.desktop"_s));
    }
    void linkToALauncherThatIsALink()
    {
        put(at(u"data/dots/app.desktop"_s), "[Desktop Entry]\nType=Application\nExec=true\nName=App\n", QFile::ReadOwner | QFile::WriteOwner);
        QVERIFY(QDir().mkpath(at(u"config/autostart"_s)) && QDir().mkpath(at(u"data/applications"_s)));
        QVERIFY(QFile::link(at(u"data/dots/app.desktop"_s), at(u"data/applications/app.desktop"_s)));
        QVERIFY(QFile::link(at(u"data/applications/app.desktop"_s), mine(u"app"_s)));
        Steps done;
        QVERIFY(turn(of(u"app"_s), false, done));
        QVERIFY(!of(u"app"_s).on);
        QVERIFY(!get(at(u"data/dots/app.desktop"_s)).contains("Hidden"));
        // (what nobody else could read stays so in its copy)
        QVERIFY(!QFileInfo(mine(u"app"_s)).isSymLink());
        QVERIFY(!(QFile::permissions(mine(u"app"_s)) & (QFile::ReadOther | QFile::ReadGroup)));
        QVERIFY(undo(done));
        QVERIFY(QFileInfo(mine(u"app"_s)).isSymLink());
        QString id;
        QVERIFY(addLauncher(at(u"data/dots/app.desktop"_s), id, done));
        QVERIFY(!(QFile::permissions(mine(id)) & QFile::ReadOther));
    }
    void linkToMyFiles()
    {
        put(at(u"data/dots/app.desktop"_s), "[Desktop Entry]\nType=Application\nExec=true\nName=App\n");
        QVERIFY(QDir().mkpath(at(u"config/autostart"_s)));
        QVERIFY(QFile::link(at(u"data/dots/app.desktop"_s), mine(u"app"_s)));
        Steps done;
        QVERIFY(turn(of(u"app"_s), false, done));
        QVERIFY(QFileInfo(mine(u"app"_s)).isSymLink());
        QVERIFY(get(at(u"data/dots/app.desktop"_s)).contains("Hidden=true"));
        QVERIFY(undo(done));
        QVERIFY(!get(at(u"data/dots/app.desktop"_s)).contains("Hidden"));
    }

    void wait()
    {
        own(u"one"_s, "Name=One\nExec=true \"a b\" %U\n");
        const QByteArray text = get(mine(u"one"_s));
        Steps done;
        QVERIFY(setWait(of(u"one"_s), 30, done));
        QCOMPARE(of(u"one"_s).wait, 30);
        QCOMPARE(of(u"one"_s).exec, u"true \"a b\" %U"_s);
        QVERIFY(setWait(of(u"one"_s), 60, done));
        QCOMPARE(of(u"one"_s).wait, 60);
        QVERIFY(setWait(of(u"one"_s), 0, done));
        QCOMPARE(get(mine(u"one"_s)), text);
        QVERIFY(setWait(of(u"one"_s), 10, done));
        // the command written by somebody else since is the one that counts
        own(u"one"_s, "Name=One\nExec=true other\nX-NG-Exec=true\nX-NG-Wait=10\n");
        QCOMPARE(of(u"one"_s).wait, 0);
        QCOMPARE(of(u"one"_s).exec, u"true other"_s);
    }

    void waitWithItsName()
    {
        own(u"one"_s, "Name=One\nExec=true --title %c\n");
        put(at(u"config/startkderc"_s), "[General]\nsystemdBoot=false\n");
        Steps done;
        QVERIFY(!of(u"one"_s).waits);
        QVERIFY(!setWait(of(u"one"_s), 10, done));
        own(u"one"_s, "Name=One\nExec=true 100%%c %U\n");
        QVERIFY(of(u"one"_s).waits);
    }

    void add()
    {
        put(at(u"data/applications/app.desktop"_s), "[Desktop Entry]\nType=Application\nExec=true\nName=App\nHidden=false\n");
        Steps done;
        QString id;
        QVERIFY(addLauncher(at(u"data/applications/app.desktop"_s), id, done));
        QCOMPARE(id, u"app"_s);
        QVERIFY(of(id).on);
        QVERIFY(addCommand(u"Mio script: «prova» 100%"_s, u"true \"a \\\\ b\""_s, {}, id, done));
        QCOMPARE(of(id).name, u"Mio script: «prova» 100%"_s);
        QCOMPARE(of(id).exec, u"true \"a \\\\ b\""_s);
        QString other;
        QVERIFY(addCommand(u"日本語"_s, u"true"_s, {}, other, done));
        QCOMPARE(other, u"command"_s);
        QVERIFY(addCommand(u"日本語"_s, u"true"_s, {}, other, done));
        QCOMPARE(other, u"command-2"_s);
        QVERIFY(undo(done));
        QVERIFY(entries().isEmpty());
    }
    void allowed()
    {
        put(at(u"data/run.sh"_s), "#!/bin/sh\ntrue\n", QFile::ReadOwner | QFile::WriteOwner);
        own(u"run"_s, "Exec=" + QFile::encodeName(at(u"data/run.sh"_s)) + '\n');
        QCOMPARE(of(u"run"_s).problem, u"permission"_s);
        Steps done;
        QVERIFY(allow(at(u"data/run.sh"_s), done));
        QCOMPARE(of(u"run"_s).problem, QString());
        QVERIFY(undo(done));
        QCOMPARE(of(u"run"_s).problem, u"permission"_s);
    }
    void allowedAndReplaced()
    {
        constexpr auto Mine = QFile::ReadOwner | QFile::WriteOwner;
        put(at(u"data/run.sh"_s), "#!/bin/sh\ntrue\n", Mine);
        Steps done;
        QVERIFY(allow(at(u"data/run.sh"_s), done));
        QVERIFY(stands(done.constFirst()));
        // (another file with the same name and the same rights)
        put(at(u"data/other.sh"_s), "#!/bin/sh\nfalse\n", Mine | QFile::ExeOwner);
        QVERIFY(QFile::rename(at(u"data/run.sh"_s), at(u"data/old.sh"_s)));
        QVERIFY(QFile::rename(at(u"data/other.sh"_s), at(u"data/run.sh"_s)));
        QVERIFY(!stands(done.constFirst()));
        QVERIFY(!undo(done));
        QVERIFY(QFileInfo(at(u"data/run.sh"_s)).isExecutable());
    }
    void allowedThroughALink()
    {
        put(at(u"data/repo/run.sh"_s), "#!/bin/sh\ntrue\n", QFile::ReadOwner | QFile::WriteOwner);
        QVERIFY(QFile::link(at(u"data/repo/run.sh"_s), at(u"data/run.sh"_s)));
        Steps done;
        QVERIFY(allow(at(u"data/run.sh"_s), done));
        QVERIFY(QFileInfo(at(u"data/run.sh"_s)).isSymLink());
        QVERIFY(QFileInfo(at(u"data/repo/run.sh"_s)).isExecutable());
        QVERIFY(undo(done));
        QVERIFY(!QFileInfo(at(u"data/repo/run.sh"_s)).isExecutable());
        QVERIFY(!allow(at(u"data/none"_s), done));
    }
    void allowedLarge()
    {
        put(at(u"data/big"_s), "\x7f" "ELF" + QByteArray(1500000, 'x'), QFile::ReadOwner | QFile::WriteOwner);
        Steps done;
        QVERIFY(allow(at(u"data/big"_s), done));
        QCOMPARE(done.size(), 1);
        QVERIFY(stands(done.constFirst()));
        QVERIFY(undo(done));
        QVERIFY(!QFileInfo(at(u"data/big"_s)).isExecutable());
        QVERIFY(!stands(done.constFirst()));
    }
    void changedOutside()
    {
        own(u"one"_s, "Exec=true\n");
        Steps done;
        QVERIFY(turn(of(u"one"_s), false, done));
        own(u"one"_s, "Exec=true --theirs\n");
        QVERIFY(!undo(done));
        QVERIFY(get(mine(u"one"_s)).contains("--theirs"));
    }
    void readOnly()
    {
        if (::geteuid() == 0) {
            QSKIP("root may write everywhere");
        }
        own(u"one"_s, "Exec=true\n");
        const Entry entry = of(u"one"_s);
        QFile::setPermissions(folder(), QFile::ReadOwner | QFile::ExeOwner);
        Steps done;
        QString id;
        const bool turned = turn(entry, false, done), removed = remove(entry, done), added = addCommand(u"x"_s, u"true"_s, {}, id, done);
        QFile::setPermissions(folder(), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        QVERIFY(!turned && !removed && !added);
        QVERIFY(done.isEmpty());
        QCOMPARE(entries().size(), 1);
    }

    void sessionRules()
    {
        QCOMPARE(rules().mode, u"previous"_s);
        QVERIFY(rules().ask);
        put(at(u"etc/ksmserverrc"_s), "[General]\nloginMode=default\n");
        QCOMPARE(rules().mode, u"empty"_s);
        KeyStep mode, ask, never;
        QVERIFY(setMode(u"previous"_s, mode));
        QCOMPARE(rules().mode, u"previous"_s);
        // (a word that KDE's page would leave out, as it takes it for the usual one)
        QVERIFY(get(at(u"config/ksmserverrc"_s)).contains("loginMode=restorePreviousLogout"));
        QVERIFY(setAsk(false, ask));
        QVERIFY(!rules().ask);
        QVERIFY(setNever({u"a.desktop"_s, u"b.desktop"_s}, never));
        QCOMPARE(rules().never, (QStringList{u"a.desktop"_s, u"b.desktop"_s}));
        QVERIFY(undo(never));
        QVERIFY(undo(ask));
        QVERIFY(undo(mode));
        QCOMPARE(rules().mode, u"empty"_s);
        QVERIFY(rules().ask);
        QVERIFY(!get(at(u"config/ksmserverrc"_s)).contains("loginMode"));
        QVERIFY(!setMode(u"other"_s, mode));
    }
    void neverByBothNames()
    {
        const ProgramOf program = [](const QString &app) {
            return app == "org.kde.kate.desktop"_L1 || app == "kate-new.desktop"_L1 ? u"kate"_s : QString();
        };
        const QString kate = u"org.kde.kate.desktop"_s;
        const QStringList list = withNever({u"x.desktop"_s}, kate, program);
        QCOMPARE(list, (QStringList{u"x.desktop"_s, kate, u"kate"_s}));
        QCOMPARE(appsIn(list, program), (QStringList{u"x.desktop"_s, kate}));
        QVERIFY(isNever(list, kate, program) && isNever({u"Kate"_s}, kate, program) && !isNever({u"x.desktop"_s}, kate, program));
        QCOMPARE(withoutNever(list, kate, program), QStringList{u"x.desktop"_s});
        // (another app of the list has the same program)
        QCOMPARE(withoutNever(withNever(list, u"kate-new.desktop"_s, program), kate, program), (QStringList{u"x.desktop"_s, u"kate"_s, u"kate-new.desktop"_s}));
        QCOMPARE(withNever({}, u"flat.desktop"_s, program), QStringList{u"flat.desktop"_s});
        QCOMPARE(appsIn({u"kate"_s}, program), QStringList{u"kate"_s});
    }
    void sessionLocked()
    {
        put(at(u"etc/ksmserverrc"_s), "[General]\nloginMode[$i]=emptySession\nexcludeApps=x.desktop:y.desktop\n");
        QVERIFY(rules().modeLocked);
        QVERIFY(!rules().askLocked);
        QCOMPARE(rules().never.size(), 2);
        KeyStep step;
        QVERIFY(!setMode(u"previous"_s, step));
        QVERIFY(setAsk(false, step));
        put(at(u"config/ksmserverrc"_s), "[General]\nconfirmLogout=true\n");
        QVERIFY(!stands(step));
    }
    void savedSession()
    {
        QVERIFY(saved().apps.isEmpty());
        put(savedFile(), "[1]\nappId=org.kde.kate.desktop\n\n[2]\nappId=org.kde.dolphin.desktop\n\n[3]\nappId=org.kde.kate.desktop\n");
        QCOMPARE(saved().apps, (QStringList{u"org.kde.dolphin.desktop"_s, u"org.kde.kate.desktop"_s}));
    }

    void units()
    {
        const QList<Unit> all{{u"app-slack@autostart.service"_s, u"active"_s}, {u"app-flatpak-org.telegram.desktop-123.scope"_s, u"active"_s},
                              {u"app-brave\\x2dbrowser@5b1.service"_s, u"active"_s}, {u"app-old\\x2done@autostart.service"_s, u"failed"_s}};
        QVERIFY(isOpen(all, {u"slack"_s}));
        QVERIFY(isOpen(all, {u"org.telegram.desktop"_s}));
        QVERIFY(isOpen(all, {u"nope"_s, u"brave-browser"_s}));
        QVERIFY(!isOpen(all, {u"brave"_s, u""_s}));
        QVERIFY(!isOpen(all, {u"old-one"_s}));
        QVERIFY(hasFailed(all, u"old-one"_s));
        QVERIFY(isRunning(all, u"slack"_s));
        QVERIFY(!isRunning(all, u"org.telegram.desktop"_s) && !isRunning(all, u"old-one"_s));
        QCOMPARE(autostartUnit(u"old-one"_s), u"app-old\\x2done@autostart.service"_s);
    }
};

QTEST_GUILESS_MAIN(SessionTest)
#include "sessiontest.moc"
