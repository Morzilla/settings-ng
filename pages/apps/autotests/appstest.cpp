/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// What is written in the lists and what an undo puts back, and which launchers are one app. All in a folder of its own.

#include "associations.h"
#include "uses.h"

#include <QDir>
#include <QLockFile>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using Associations::Steps;
using Associations::Undone;

class AppsTest : public QObject
{
    Q_OBJECT

    QTemporaryDir m_dir;

    QString at(const QString &name)
    {
        return m_dir.filePath(name);
    }
    void put(const QString &name, const QByteArray &text)
    {
        QDir().mkpath(QFileInfo(at(name)).path());
        QFile file(at(name));
        QVERIFY(file.open(QFile::WriteOnly));
        file.write(text);
    }
    QByteArray get(const QString &name)
    {
        QFile file(at(name));
        return file.open(QFile::ReadOnly) ? file.readAll() : QByteArray("(none)");
    }
    void list(const QByteArray &text)
    {
        put(u"config/mimeapps.list"_s, text);
    }
    QByteArray list()
    {
        return get(u"config/mimeapps.list"_s);
    }
    // all of it (the steps stay as they were, to be asked again)
    bool back(Steps steps)
    {
        QStringList types;
        return Associations::undo(steps, types) == Associations::Undone::All;
    }
    KService::Ptr launcher(const QString &file, const QByteArray &rest)
    {
        put("apps/"_L1 + file, "[Desktop Entry]\nType=Application\n" + rest);
        return KService::Ptr(new KService(at("apps/"_L1 + file)));
    }

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(m_dir.isValid());
        qputenv("XDG_CONFIG_HOME", at(u"config"_s).toUtf8());
        qputenv("XDG_CONFIG_DIRS", at(u"system"_s).toUtf8());
        qputenv("XDG_DATA_HOME", at(u"data"_s).toUtf8());
        qputenv("XDG_CACHE_HOME", at(u"cache"_s).toUtf8());
        qputenv("XDG_CURRENT_DESKTOP", "KDE");
    }
    void init()
    {
        for (const auto &name : {u"config"_s, u"system"_s, u"apps"_s}) {
            QDir(at(name)).removeRecursively();
            QDir().mkpath(at(name));
        }
    }

    void nothingThere()
    {
        Steps steps;
        QVERIFY(Associations::prefer({{u"application/pdf"_s, u"a.desktop"_s}}, steps));
        QCOMPARE(list(), "[Default Applications]\napplication/pdf=a.desktop;\n\n[Added Associations]\napplication/pdf=a.desktop;\n");
        QCOMPARE(get(u"config/filetypesrc"_s), "[EmbedSettings]\nembed-application/pdf=false\n");
        QVERIFY(Associations::stands(steps));
        QVERIFY(back(steps));
        QVERIFY(!QFile::exists(at(u"config/mimeapps.list"_s)));
        QVERIFY(!QFile::exists(at(u"config/filetypesrc"_s)));
        QVERIFY(!Associations::stands(steps));
    }

    void theRestStays()
    {
        const QByteArray before =
            "# mine\n[Added Associations]\nimage/png=x.desktop;y.desktop;\n\n[Default Applications]\n# the browser\nx-scheme-handler/http=b.desktop\nimage/png=old.desktop\nweird line\n"
            "image/png=old2.desktop\n[Something Else]\nimage/png=keep.desktop";
        list(before);
        Steps steps;
        QCOMPARE(Associations::chosen(u"image/png"_s), u"old2.desktop"_s);
        QVERIFY(Associations::prefer({{u"image/png"_s, u"y.desktop"_s}}, steps));
        QCOMPARE(list(),
                 "# mine\n[Added Associations]\nimage/png=y.desktop;x.desktop;\n\n[Default Applications]\n# the browser\nx-scheme-handler/http=b.desktop\nweird line\nimage/png=y.desktop;\n"
                 "[Something Else]\nimage/png=keep.desktop\n");
        QCOMPARE(Associations::chosen(u"image/png"_s), u"y.desktop"_s);
        // (to the letter, the line written twice and the missing end of line too)
        QVERIFY(back(steps));
        QCOMPARE(list(), before);
    }

    // a line with an old name of the type would go on deciding
    void otherNames()
    {
        const QString flac = Uses::canonical(u"audio/x-flac"_s);
        const QString other = flac == "audio/flac"_L1 ? u"audio/x-flac"_s : u"audio/flac"_s;
        QCOMPARE(Uses::canonical(other), flac);
        list("[Default Applications]\n" + other.toUtf8() + "=old.desktop;\n");
        QCOMPARE(Associations::chosen(flac), u"old.desktop"_s);
        Steps steps;
        QVERIFY(Associations::prefer({{flac, u"new.desktop"_s}}, steps));
        QVERIFY(list().contains(QByteArray(other.toUtf8() + "=new.desktop;\n")));
        QVERIFY(list().contains(QByteArray(flac.toUtf8() + "=new.desktop;\n")));
    }

    void undoAfterOthers()
    {
        list("[Default Applications]\nimage/png=a.desktop\nimage/jpeg=a.desktop\n");
        Steps steps;
        QVERIFY(Associations::prefer({{u"image/png"_s, u"b.desktop"_s}, {u"image/jpeg"_s, u"b.desktop"_s}}, steps));
        // someone else changes one of the two, and adds something
        QByteArray text = list();
        text.replace("image/png=b.desktop;", "image/png=c.desktop;");
        list(text + "[Mine]\nx=y\n");
        QVERIFY(Associations::stands(steps));
        QStringList types;
        Steps left = steps;
        QCOMPARE(Associations::undo(left, types), Undone::All);
        QCOMPARE(types, QStringList{u"image/jpeg"_s});
        QCOMPARE(Associations::chosen(u"image/png"_s), u"c.desktop"_s);
        QCOMPARE(Associations::chosen(u"image/jpeg"_s), u"a.desktop"_s);
        QVERIFY(list().contains("[Mine]\nx=y\n"));
        QVERIFY(!Associations::stands(steps));
    }

    void undoOneAfterTheOther()
    {
        const QByteArray before = "[Default Applications]\nimage/png=a.desktop\n";
        list(before);
        Steps one, two;
        QVERIFY(Associations::prefer({{u"image/png"_s, u"b.desktop"_s}}, one));
        QVERIFY(Associations::prefer({{u"image/png"_s, u"c.desktop"_s}}, two));
        QVERIFY(back(two));
        QCOMPARE(Associations::chosen(u"image/png"_s), u"b.desktop"_s);
        QVERIFY(back(one));
        QCOMPARE(list(), before);
    }

    void linkAndReadOnly()
    {
        put(u"config/mine/list"_s, "[Default Applications]\nimage/png=a.desktop\n");
        QVERIFY(QFile::link(at(u"config/mine/list"_s), at(u"config/mimeapps.list"_s)));
        Steps steps;
        QVERIFY(Associations::prefer({{u"image/png"_s, u"b.desktop"_s}}, steps));
        QVERIFY(QFileInfo(at(u"config/mimeapps.list"_s)).isSymLink());
        QVERIFY(get(u"config/mine/list"_s).contains("image/png=b.desktop;"));
        QVERIFY(back(steps));
        QVERIFY(QFileInfo(at(u"config/mimeapps.list"_s)).isSymLink());

        QFile::setPermissions(at(u"config/mine/list"_s), QFile::ReadOwner);
        const QByteArray before = list();
        Steps none;
        QVERIFY(!Associations::prefer({{u"image/png"_s, u"b.desktop"_s}}, none));
        QVERIFY(none.isEmpty());
        QCOMPARE(list(), before);
    }

    // the same app chosen anew, elsewhere on the page: it is the newer choice's to take back
    void newerChoiceOfTheSame()
    {
        const QString html = u"text/html"_s, web = u"x-scheme-handler/https"_s;
        list("[Default Applications]\ntext/html=a.desktop;\nx-scheme-handler/https=a.desktop;\n[Added Associations]\ntext/html=c.desktop;a.desktop;\n");
        Steps browser, away, again;
        QVERIFY(Associations::prefer({{web, u"b.desktop"_s}, {html, u"b.desktop"_s}}, browser));
        const QByteArray after = list();
        QVERIFY(Associations::prefer({{html, u"c.desktop"_s}}, away));
        QVERIFY(Associations::prefer({{html, u"b.desktop"_s}}, again));
        QCOMPARE(list(), after); // (to the letter: the bytes prove nothing)
        Associations::forget({&browser, &away, &again});
        const Steps own = Associations::own(browser, away + again);
        QVERIFY(Associations::stands(own));
        QVERIFY(back(own));
        QCOMPARE(Associations::chosen(web), u"a.desktop"_s);
        QCOMPARE(Associations::chosen(html), u"b.desktop"_s);
        // and one after the other they all go back
        QVERIFY(back(again));
        QCOMPARE(Associations::chosen(html), u"c.desktop"_s);
        QVERIFY(back(away));
        QCOMPARE(Associations::chosen(html), u"b.desktop"_s);
    }

    // what the older choice wrote and the newer one found right already stays with the newer one
    void newerChoiceFoundItRight()
    {
        const QString png = u"image/png"_s, jpeg = u"image/jpeg"_s;
        list("[Default Applications]\nimage/png=a.desktop;\nimage/jpeg=a.desktop;\n");
        const QByteArray before = list();
        Steps pictures, kind;
        QVERIFY(Associations::prefer({{png, u"b.desktop"_s}, {jpeg, u"b.desktop"_s}}, pictures));
        QVERIFY(Associations::prefer({{png, u"c.desktop"_s}}, kind));
        QVERIFY(back(Associations::own(pictures, kind)));
        QCOMPARE(Associations::chosen(png), u"c.desktop"_s);
        QCOMPARE(Associations::chosen(jpeg), u"a.desktop"_s);
        QCOMPARE(get(u"config/filetypesrc"_s), "[EmbedSettings]\nembed-image/png=false\n");

        // the newest first, and all is as it was; what it did not write itself is no failure of its own
        list(before);
        QVERIFY(QFile::remove(at(u"config/filetypesrc"_s)));
        pictures.clear();
        kind.clear();
        QVERIFY(Associations::prefer({{png, u"b.desktop"_s}, {jpeg, u"b.desktop"_s}}, pictures));
        QFile::setPermissions(at(u"config/filetypesrc"_s), QFile::ReadOwner);
        QVERIFY(Associations::prefer({{png, u"c.desktop"_s}}, kind));
        QVERIFY(back(kind));
        QFile::setPermissions(at(u"config/filetypesrc"_s), QFile::ReadOwner | QFile::WriteOwner);
        QVERIFY(back(pictures));
        QCOMPARE(list(), before);
        QCOMPARE(get(u"config/filetypesrc"_s), "(none)");

        // the same app for more kinds: the one it had already is its too
        Steps one, all;
        QVERIFY(Associations::prefer({{png, u"b.desktop"_s}}, one));
        QVERIFY(Associations::prefer({{png, u"b.desktop"_s}, {jpeg, u"b.desktop"_s}}, all));
        QVERIFY(!Associations::stands(Associations::own(one, all)));
        QVERIFY(back(all));
        QCOMPARE(Associations::chosen(png), u"b.desktop"_s);
        QCOMPARE(Associations::chosen(jpeg), u"a.desktop"_s);
        QVERIFY(Associations::stands(one));
    }

    void someoneElseChoseTheSame()
    {
        list("[Default Applications]\nimage/png=a.desktop;\nimage/jpeg=a.desktop;\n");
        Steps steps;
        QVERIFY(Associations::prefer({{u"image/png"_s, u"b.desktop"_s}, {u"image/jpeg"_s, u"b.desktop"_s}}, steps));
        const QByteArray after = list();
        Associations::forget({&steps});
        QVERIFY(steps.constFirst().whole);
        list(QByteArray(after).replace("image/png=b.desktop;", "image/png=c.desktop;"));
        Associations::forget({&steps});
        list(after);
        QVERIFY(back(steps));
        QCOMPARE(Associations::chosen(u"image/png"_s), u"b.desktop"_s);
        QCOMPARE(Associations::chosen(u"image/jpeg"_s), u"a.desktop"_s);
    }

    void linkLeadsElsewhere()
    {
        const QByteArray before = "[Default Applications]\nimage/png=a.desktop;\n";
        put(u"config/one"_s, before);
        QVERIFY(QFile::link(at(u"config/one"_s), at(u"config/mimeapps.list"_s)));
        Steps steps;
        QVERIFY(Associations::prefer({{u"image/png"_s, u"b.desktop"_s}}, steps));
        const QByteArray after = list();
        put(u"config/two"_s, after);
        QVERIFY(QFile::remove(at(u"config/mimeapps.list"_s)));
        QVERIFY(QFile::link(at(u"config/two"_s), at(u"config/mimeapps.list"_s)));
        QVERIFY(!Associations::stands(steps));
        back(steps);
        QCOMPARE(get(u"config/two"_s), after);
    }

    // what could not be put back is said, and can be tried again
    void undoneInPart()
    {
        const QString globals = at(u"config/kdeglobals"_s);
        put(u"config/kdeglobals"_s, "[General]\nBrowserApplication=a.desktop\n");
        list("[Default Applications]\nimage/png=a.desktop\n");
        Steps steps;
        QVERIFY(Associations::prefer({{u"image/png"_s, u"b.desktop"_s}}, steps));
        QVERIFY(Associations::write(globals, {{u"General"_s, u"BrowserApplication"_s, Associations::textValue(u"b.desktop"_s)}}, steps));
        QFile::setPermissions(globals, QFile::ReadOwner);
        QStringList types;
        QCOMPARE(Associations::undo(steps, types), Undone::Partly);
        QCOMPARE(types, QStringList{u"image/png"_s});
        QCOMPARE(Associations::chosen(u"image/png"_s), u"a.desktop"_s);
        QCOMPARE(steps.size(), 1);
        QVERIFY(Associations::stands(steps));
        QCOMPARE(Associations::undo(steps, types), Undone::Nothing);
        QFile::setPermissions(globals, QFile::ReadOwner | QFile::WriteOwner);
        QCOMPARE(Associations::undo(steps, types), Undone::All);
        QCOMPARE(get(u"config/kdeglobals"_s), "[General]\nBrowserApplication=a.desktop\n");
    }

    void someoneIsWriting()
    {
        QLockFile lock(at(u"config/mimeapps.list.lock"_s));
        QVERIFY(lock.lock());
        Steps steps;
        QVERIFY(!Associations::prefer({{u"image/png"_s, u"b.desktop"_s}}, steps));
        QCOMPARE(list(), "(none)");
        lock.unlock();
        QVERIFY(Associations::prefer({{u"image/png"_s, u"b.desktop"_s}}, steps));
        QVERIFY(lock.lock());
        QStringList types;
        QCOMPARE(Associations::undo(steps, types), Undone::Nothing);
        QVERIFY(Associations::stands(steps));
    }

    void markedByTheUser()
    {
        const QByteArray before = "[General]\nBrowserApplication[$i]=a.desktop\n";
        put(u"config/kdeglobals"_s, before);
        Steps steps;
        QVERIFY(Associations::write(at(u"config/kdeglobals"_s), {{u"General"_s, u"BrowserApplication"_s, Associations::textValue(u"b.desktop"_s)}}, steps));
        QVERIFY(steps.isEmpty());
        QCOMPARE(get(u"config/kdeglobals"_s), before);
    }

    void fixedByWhoManages()
    {
        put(u"system/mimeapps.list"_s, "[Default Applications]\nimage/png[$i]=a.desktop\nimage/jpeg=a.desktop\n");
        QCOMPARE(Associations::locked({u"image/png"_s, u"image/jpeg"_s}), QStringList{u"image/png"_s});
        put(u"system/mimeapps.list"_s, "[Default Applications][$i]\nimage/png=a.desktop\n");
        QCOMPARE(Associations::locked({u"image/png"_s, u"image/jpeg"_s}).size(), 2);
    }

    void anotherList()
    {
        put(u"config/kde-mimeapps.list"_s, "[Default Applications]\nimage/png=k.desktop\n");
        QCOMPARE(Associations::overruledBy(u"image/png"_s), u"kde-mimeapps.list"_s);
        QCOMPARE(Associations::overruledBy(u"image/jpeg"_s), QString());
    }

    void values()
    {
        QCOMPARE(Associations::textValue(u" a\\b "_s).raw, u"\\sa\\\\b\\s"_s);
        Steps steps;
        put(u"config/kdeglobals"_s, "[General]\nfont[$d]\n");
        QVERIFY(Associations::write(at(u"config/kdeglobals"_s), {{u"General"_s, u"TerminalService"_s, Associations::textValue(u"t.desktop"_s)}}, steps));
        QCOMPARE(get(u"config/kdeglobals"_s), "[General]\nfont[$d]\nTerminalService=t.desktop\n");
        QVERIFY(back(steps));
        QCOMPARE(get(u"config/kdeglobals"_s), "[General]\nfont[$d]\n");
    }

    void launchersOfOneApp()
    {
        const auto okular = launcher(u"org.kde.okular.desktop"_s, "Name=Okular\nExec=okular %U\n");
        const auto pdf = launcher(u"okular_pdf.desktop"_s, "Name=Okular\nExec=okular %U\nNoDisplay=true\nMimeType=application/pdf;\n");
        const auto helper = launcher(u"helper.desktop"_s, "Name=Helper\nExec=helper\nNoDisplay=true\nMimeType=application/pdf;\n");
        const auto flatpak = launcher(u"org.example.okular.desktop"_s, "Name=Okular\nExec=/usr/bin/flatpak run org.kde.okular @@u %U @@\nX-Flatpak=org.kde.okular\nMimeType=application/pdf;\n");
        const auto apps = Uses::apps({okular, pdf, helper, flatpak});
        QCOMPARE(apps.size(), 3);
        QCOMPARE(apps[0].id(), okular->storageId());
        QVERIFY(apps[0].has(pdf));
        QCOMPARE(apps[0].faceFor(u"application/pdf"_s)->entryPath(), pdf->entryPath());
        QCOMPARE(Uses::program(flatpak), u"org.kde.okular"_s);
        QCOMPARE(Uses::origin(flatpak), u"flatpak"_s);
        QVERIFY(!apps[1].hidden);
        QVERIFY(apps[2].hidden);
    }

    // two of the same name, one in /opt and one of the system
    void twoInstalled()
    {
        for (const auto &name : {u"apps/one/viewer"_s, u"apps/two/viewer"_s}) {
            put(name, "#!/bin/sh\n");
            QFile::setPermissions(at(name), QFile::ReadOwner | QFile::ExeOwner);
        }
        QVERIFY(QDir().mkpath(at(u"apps/three"_s)));
        QVERIFY(QFile::link(at(u"apps/one/viewer"_s), at(u"apps/three/viewer"_s)));
        const auto exec = [this](const QString &folder) {
            return QByteArray("Name=Viewer\nExec=" + at("apps/"_L1 + folder + "/viewer"_L1).toUtf8() + " %U\n");
        };
        const auto seen = launcher(u"viewer.desktop"_s, exec(u"one"_s));
        const auto other = launcher(u"viewer-two.desktop"_s, exec(u"two"_s) + "NoDisplay=true\nMimeType=application/pdf;\n");
        const auto linked = launcher(u"viewer-three.desktop"_s, exec(u"three"_s) + "NoDisplay=true\nMimeType=image/png;\n");
        const auto apps = Uses::apps({seen, other, linked});
        QCOMPARE(apps.size(), 2);
        QVERIFY(apps[0].has(linked));
        QVERIFY(!apps[0].has(other));
        QVERIFY(!apps[0].faceFor(u"application/pdf"_s));
    }

    void kindsOfKinds()
    {
        const auto editor = launcher(u"e.desktop"_s, "Name=E\nExec=env A=b /opt/x/editor %U\nMimeType=text/plain;application/octet-stream;x-scheme-handler/mailto;\n");
        QVERIFY(Uses::supports(editor, u"text/markdown"_s));
        QVERIFY(!Uses::supports(editor, u"image/png"_s)); // (though every file is a kind of octet-stream)
        QVERIFY(Uses::supports(editor, u"x-scheme-handler/mailto"_s));
        QCOMPARE(Uses::program(editor), u"editor"_s);
        QCOMPARE(Uses::nameOfGone(u"org.kde.kate.desktop"_s), u"kate"_s);
        QCOMPARE(Uses::nameOfGone(u"vlc.desktop"_s), u"vlc"_s);
    }

    void everyUse()
    {
        for (const auto &use : Uses::all()) {
            QVERIFY2(!use.types.isEmpty() || use.id == "terminal"_L1, qPrintable(use.id));
            for (const auto &type : use.types) {
                QCOMPARE(Uses::canonical(type.name), type.name);
            }
        }
        QCOMPARE(Uses::find(u"video"_s)->types.constFirst().name, u"video/mp4"_s);
    }
};

QTEST_GUILESS_MAIN(AppsTest)
#include "appstest.moc"
