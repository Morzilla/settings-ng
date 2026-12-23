/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "reader.h"
#include "settings.h"
#include "sight.h"

#include <QDBusMessage>
#include <QDBusVariant>
#include <QFile>
#include <QJSEngine>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

#include <unistd.h>

using namespace Qt::StringLiterals;
using namespace NgAccess;

class AccessTest : public QObject
{
    Q_OBJECT

    QTemporaryDir m_folder;

    void put(const QString &name, const QByteArray &text)
    {
        QFile file(m_folder.path() + u'/' + name);
        QVERIFY(file.open(QFile::WriteOnly));
        file.write(text);
    }
    QByteArray get(const QString &name)
    {
        QFile file(m_folder.path() + u'/' + name);
        return file.open(QFile::ReadOnly) ? file.readAll() : QByteArray();
    }

    // KWin, as much of it as matters: what the keys do depends on what is loaded
    static void follow(View &view, const Step &step, bool deaf)
    {
        switch (step.kind) {
        case Step::Load:
            view.loaded.append(step.name);
            break;
        case Step::Unload:
            view.loaded.removeAll(step.name);
            view.active.removeAll(step.name);
            break;
        case Step::Press:
            if (deaf) {
                break;
            }
            if (step.name == "Invert"_L1 && view.loaded.contains(u"invert"_s)) {
                view.active.removeAll(u"invert"_s) || (view.active.append(u"invert"_s), true);
            } else if (step.name == "view_zoom_in"_L1) {
                view.active.append(view.loaded.contains(u"zoom"_s) ? u"zoom"_s : u"magnifier"_s);
            } else if (step.name == "view_actual_size"_L1) {
                if (view.loaded.contains(u"magnifier"_s)) {
                    view.active.removeAll(u"magnifier"_s) || (view.active.append(u"magnifier"_s), true);
                }
                view.active.removeAll(u"zoom"_s);
            }
            break;
        case Step::None:
            break;
        }
    }
    static bool arrives(View &view, const Want &want, bool deaf = false)
    {
        for (int i = 0; i < 12; ++i) {
            const Step step = nextStep(want, view, 1.2, deaf);
            if (step.kind == Step::None) {
                return true;
            }
            follow(view, step, deaf);
        }
        return false;
    }

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(m_folder.isValid());
        qputenv("XDG_CONFIG_HOME", m_folder.path().toUtf8());
        qputenv("XDG_CONFIG_DIRS", (m_folder.path() + u"/system"_s).toUtf8());
        qputenv("DBUS_SESSION_BUS_ADDRESS", "unix:path=/nowhere");
    }

    void cleanup()
    {
        for (const QString &name : {u"kwinrc"_s, u"kaccessrc"_s, u"kdeglobals"_s, u"kcminputrc"_s, u"kglobalshortcutsrc"_s}) {
            QFile::setPermissions(m_folder.path() + u'/' + name, QFile::ReadOwner | QFile::WriteOwner);
            QFile::remove(m_folder.path() + u'/' + name);
        }
    }

    void nothingSet()
    {
        const Settings now = read();
        QVERIFY(now.zoom && now.shake && now.repeats);
        QVERIFY(!now.lens && !now.invert && !now.colours && !now.flash && !now.sticky && !now.slow && !now.bounce && !now.mouse);
        QCOMPARE(now.animations, 1.0);
        QCOMPARE(now.slowDelay, 500);
        QVERIFY(now.locked.isEmpty());
        QVERIFY(get(u"kwinrc"_s).isEmpty()); // (reading writes nothing)
    }

    void roundTrip_data()
    {
        QTest::addColumn<QString>("what");
        for (const char *what : {"lens", "invert", "colours", "shake", "flash", "sticky", "slow", "bounce", "mouse"}) {
            QTest::newRow(what) << QString::fromLatin1(what);
        }
    }
    void roundTrip()
    {
        QFETCH(QString, what);
        const auto value = [&what] {
            const Settings now = read();
            return what == "lens"_L1 ? now.lens : what == "invert"_L1 ? now.invert : what == "colours"_L1 ? now.colours : what == "shake"_L1 ? now.shake : what == "flash"_L1 ? now.flash
                : what == "sticky"_L1 ? now.sticky : what == "slow"_L1 ? now.slow : what == "bounce"_L1 ? now.bounce : now.mouse;
        };
        put(u"kwinrc"_s, "[Windows]\nPlacement=Smart\n");
        put(u"kaccessrc"_s, "[ScreenReader]\nSystemdManaged=true\n");
        for (const bool on : {true, false, true}) {
            QVERIFY(write(entriesFor(what, on)));
            QCOMPARE(value(), on);
        }
        // (the rest of the files is as it was)
        QVERIFY(get(u"kwinrc"_s).contains("Placement=Smart"));
        QVERIFY(get(u"kaccessrc"_s).contains("SystemdManaged=true"));
    }

    void delaysAndTheRest()
    {
        QVERIFY(write(delayEntry(u"slow"_s, 1000)));
        QVERIFY(write(delayEntry(u"bounce"_s, 200)));
        QVERIFY(write(animationsEntry(0.5)));
        QVERIFY(write(kindEntry(2)));
        const Settings now = read();
        QCOMPARE(now.slowDelay, 1000);
        QCOMPARE(now.bounceDelay, 200);
        QCOMPARE(now.animations, 0.5);
        QCOMPARE(now.kind, 2);
        QVERIFY(write(animationsEntry(1)));
        QVERIFY(!get(u"kdeglobals"_s).contains("AnimationDurationFactor")); // (KDE's own: not written)
    }

    void putBackExactly()
    {
        const QByteArray before = "[Plugins]\nmagnifierEnabled=false\n\n[Windows]\nPlacement=Smart\n";
        put(u"kwinrc"_s, before);
        const QList<Kept> kept = keep(u"lens"_s);
        QVERIFY(write(entriesFor(u"lens"_s, true)));
        QVERIFY(get(u"kwinrc"_s) != before);
        QVERIFY(putBack(kept));
        QCOMPARE(get(u"kwinrc"_s).trimmed(), before.trimmed());
    }

    void putBackWhatComesAlong()
    {
        // (the kind the user had chosen, and how large the zoom starts)
        const QByteArray before = "[Effect-colorblindnesscorrection]\nMode=1\n\n[Effect-zoom]\nZoomFactor=1.3\n";
        put(u"kwinrc"_s, before);
        QList<Kept> kept = keep(u"colours"_s);
        tryKind(kept, 3);
        QVERIFY(write(entriesFor(u"colours"_s, true) + QList<Entry>{trialNote(u"colours"_s)} + kindEntry(3)));
        QCOMPARE(read().kind, 3);
        QVERIFY(putBack(kept));
        QCOMPARE(get(u"kwinrc"_s).trimmed(), before.trimmed());
        for (const QString &what : {u"zoom"_s, u"lens"_s}) {
            kept = keep(what);
            QVERIFY(write(entriesFor(what, true) + QList<Entry>{{u"kwinrc"_s, u"Effect-zoom"_s, u"InitialZoom"_s, u"2"_s}}));
            QVERIFY(putBack(kept));
            QCOMPARE(get(u"kwinrc"_s).trimmed(), before.trimmed());
        }
    }

    void putBackOnlyWhatWasTried()
    {
        // (another kind, chosen elsewhere meanwhile, stays; what was tried goes back)
        put(u"kwinrc"_s, "[Effect-colorblindnesscorrection]\nMode=1\n");
        QList<Kept> kept = keep(u"colours"_s);
        for (const int kind : {3, 0}) {
            tryKind(kept, kind);
            QVERIFY(write(entriesFor(u"colours"_s, true) + kindEntry(kind)));
        }
        QVERIFY(write(kindEntry(2)));
        QVERIFY(putBack(kept));
        QVERIFY(!read().colours);
        QCOMPARE(read().kind, 2);
        QVERIFY(write(entriesFor(u"colours"_s, true) + kindEntry(0))); // (KDE's own: tried, and not in the file)
        QVERIFY(putBack(kept));
        QCOMPARE(read().kind, 1);

        // (the lens turned off by someone else, who said so in the file: that stays, and how large it is too)
        const QList<Entry> size{{u"kwinrc"_s, u"Effect-zoom"_s, u"InitialZoom"_s, u"3"_s}};
        put(u"kwinrc"_s, "[Windows]\nPlacement=Smart\n");
        kept = keep(u"lens"_s);
        QVERIFY(write(entriesFor(u"lens"_s, true)));
        QVERIFY(write(QList<Entry>{{u"kwinrc"_s, u"Plugins"_s, u"magnifierEnabled"_s, u"false"_s}} + size));
        QVERIFY(putBack(kept));
        QVERIFY(get(u"kwinrc"_s).contains("magnifierEnabled=false") && get(u"kwinrc"_s).contains("InitialZoom=3"));
        QVERIFY(read().zoom);

        // (what KWin writes as it leaves, once all is back, goes back again)
        put(u"kwinrc"_s, "[Windows]\nPlacement=Smart\n");
        kept = keep(u"lens"_s);
        QVERIFY(write(entriesFor(u"lens"_s, true)));
        QVERIFY(putBack(kept));
        QVERIFY(write(size));
        QVERIFY(putBack(kept));
        QCOMPARE(get(u"kwinrc"_s).trimmed(), QByteArray("[Windows]\nPlacement=Smart"));
    }

    void noteOfTheTrial()
    {
        const QByteArray before = "[Windows]\nPlacement=Smart\n";
        put(u"kwinrc"_s, before);
        const Entry note = trialNote(u"invert"_s);
        QVERIFY(write({note})); // (left by one that ended badly)
        const QList<Kept> kept = keep(u"invert"_s);
        QVERIFY(write(entriesFor(u"invert"_s, true) + QList<Entry>{note}));
        QVERIFY(putBack(kept));
        QCOMPARE(get(u"kwinrc"_s).trimmed(), before.trimmed());
        QVERIFY(write(entriesFor(u"invert"_s, true) + QList<Entry>{note}));
        forgetTrial();
        QVERIFY(read().invert && !get(u"kwinrc"_s).contains("OnTrial"));
    }

    void silenced()
    {
        // (the sound comes back only if it was the page that took it away)
        put(u"kaccessrc"_s, "[Bell]\nSystemBell=false\n");
        QVERIFY(write(entriesFor(u"flash"_s, true)));
        QVERIFY(write(entriesFor(u"flash"_s, false)));
        QCOMPARE(get(u"kaccessrc"_s).trimmed(), QByteArray("[Bell]\nSystemBell=false"));
        put(u"kaccessrc"_s, "[Bell]\nArtsBell=true\n");
        QVERIFY(write(entriesFor(u"flash"_s, true)));
        QVERIFY(get(u"kaccessrc"_s).contains("SystemBell=false"));
        QVERIFY(write(entriesFor(u"flash"_s, false)));
        QCOMPARE(get(u"kaccessrc"_s).trimmed(), QByteArray("[Bell]\nArtsBell=true"));
    }

    void heldKeys()
    {
        put(u"kaccessrc"_s, "[Keyboard]\nStickyKeys=true\n");
        QVERIFY(read().holds);
        const Kept holds = keepHolds();
        QVERIFY(write(stickyOff()));
        QVERIFY(!read().sticky && !read().holds);
        QVERIFY(putBack({holds}));
        QVERIFY(!read().sticky && read().holds);
        QVERIFY(!get(u"kaccessrc"_s).contains("StickyKeysLatch"));
    }

    void lockedAndReadOnly()
    {
        QDir(m_folder.path()).mkpath(u"system"_s);
        put(u"system/kaccessrc"_s, "[Keyboard]\nStickyKeys[$i]=true\n");
        QVERIFY(read().sticky);
        QCOMPARE(read().locked, QStringList{u"sticky"_s});
        QVERIFY(!write(entriesFor(u"sticky"_s, false)));
        // (fixed, and still what it is)
        for (const bool holds : {true, false}) {
            put(u"system/kaccessrc"_s, holds ? "[Keyboard]\nStickyKeysLatch[$i]=true\n" : "[Keyboard]\nStickyKeysLatch[$i]=false\n");
            QCOMPARE(read().holds, holds);
            QCOMPARE(read().locked, QStringList{u"holds"_s});
        }
        QFile::remove(m_folder.path() + u"/system/kaccessrc"_s);

        if (geteuid() == 0) {
            return;
        }
        put(u"kaccessrc"_s, "[Keyboard]\nStickyKeys=false\n");
        QFile::setPermissions(m_folder.path() + u"/kaccessrc"_s, QFile::ReadOwner);
        QVERIFY(!write(entriesFor(u"sticky"_s, true)));
        QVERIFY(!read().sticky);
    }

    void shortcuts()
    {
        const QStringList kwin{u"kwin"_s};
        QCOMPARE(keysOf(kwin, u"view_zoom_in"_s, u"Meta++"_s), (QStringList{u"Meta"_s, u"+"_s}));
        put(u"kglobalshortcutsrc"_s, "[kwin]\nview_zoom_in=Meta+F5\\tMeta+=,Meta++,Zoom In\nview_zoom_out=none,Meta+-,Zoom Out\nInvert=,Meta+Ctrl+I,Invert\n"
                                     "[services][org.kde.screenreader.desktop]\ntoggleScreenReader=Meta+Alt+R\n");
        QCOMPARE(keysOf(kwin, u"view_zoom_in"_s, u"Meta++"_s), (QStringList{u"Meta"_s, u"F5"_s}));
        QCOMPARE(keysOf(kwin, u"view_zoom_out"_s, u"Meta+-"_s), QStringList());
        QCOMPARE(keysOf(kwin, u"Invert"_s, u"Meta+Ctrl+I"_s), QStringList());
        QCOMPARE(keysOf({u"services"_s, u"org.kde.screenreader.desktop"_s}, u"toggleScreenReader"_s, u"Meta+Alt+S"_s), (QStringList{u"Meta"_s, u"Alt"_s, u"R"_s}));
    }

    void thereAndBack_data()
    {
        QTest::addColumn<QString>("what");
        QTest::addColumn<QStringList>("loaded");
        QTest::addColumn<QStringList>("active");
        const QStringList usual{u"zoom"_s, u"shakecursor"_s, u"systembell"_s};
        const QStringList lens{u"magnifier"_s, u"shakecursor"_s};
        for (const char *what : {"zoom", "lens", "invert", "colours"}) {
            QTest::addRow("%s from nothing", what) << QString::fromLatin1(what) << usual << QStringList();
            QTest::addRow("%s from the lens", what) << QString::fromLatin1(what) << lens << QStringList{u"magnifier"_s};
            QTest::addRow("%s from the zoom", what) << QString::fromLatin1(what) << usual << QStringList{u"zoom"_s};
        }
    }
    void thereAndBack()
    {
        QFETCH(QString, what);
        QFETCH(QStringList, loaded);
        QFETCH(QStringList, active);
        View view{{}, loaded, active};
        const Want before = asNow(what, view);
        QVERIFY(arrives(view, wantFor(what, true)));
        QVERIFY(view.loaded.contains(effectOf(what)));
        QVERIFY(!(view.loaded.contains(u"zoom"_s) && view.loaded.contains(u"magnifier"_s)));
        QVERIFY(arrives(view, before));
        view.loaded.sort();
        loaded.sort();
        QCOMPARE(view.loaded, loaded);
        QCOMPARE(view.active, active);
    }

    void deafKeys()
    {
        // (the keys do nothing: what can be turned off without them is)
        View view{{}, {u"magnifier"_s}, {u"magnifier"_s}};
        QVERIFY(arrives(view, wantFor(u"lens"_s, false), true));
        QVERIFY(!view.loaded.contains(u"magnifier"_s));
        View zoomed{{}, {u"zoom"_s}, {}};
        QVERIFY(!arrives(zoomed, wantFor(u"zoom"_s, true), true));
        QCOMPARE(zoomed.loaded, QStringList{u"zoom"_s}); // (not taken away and put back again and again)
    }

    void sizes()
    {
        // (as KWin says it; from any size, the presses that come nearest to it)
        QCOMPARE(sizeIn(u"zoom:\nzoomFactor: 1.2\ntargetZoom: 2.48832\n"_s), 2.48832);
        QCOMPARE(sizeIn(u"zoom:\nzoomFactor: 1.2\n"_s), 0.0);
        QCOMPARE(pressesFor(1, 2.48832, 1.2), 5);
        QCOMPARE(pressesFor(1, 2.6, 1.2), 5);
        QCOMPARE(pressesFor(3, 2, 1.2), -2);
        QCOMPARE(pressesFor(2, 2.05, 1.2), 0);
        QCOMPARE(pressesFor(0, 2, 1.2), 0); // (it does not say)
        QCOMPARE(pressesFor(1, 3, 1), 0);
        Want want{{{u"zoom"_s, true}}, {{u"zoom"_s, true}}};
        const View view{{}, {u"zoom"_s}, {}};
        QCOMPARE(nextStep(want, view, 1.2).times, 3);
        want.sizes.insert(u"zoom"_s, 2.5);
        QCOMPARE(nextStep(want, view, 1.2), (Step{Step::Press, u"view_zoom_in"_s, 5}));
    }

    void readerRuns()
    {
        const QDBusMessage call = QDBusMessage::createMethodCall(u"a.b"_s, u"/"_s, u"a.b"_s, u"Get"_s);
        const auto said = [&call](const QString &state) {
            return Reader::runs(call.createReply(QVariant::fromValue(QDBusVariant(state))));
        };
        QCOMPARE(said(u"active"_s), Reader::Yes);
        QCOMPARE(said(u"activating"_s), Reader::Yes);
        QCOMPARE(said(u"deactivating"_s), Reader::Ending);
        QCOMPARE(said(u"inactive"_s), Reader::No);
        QCOMPARE(said(u"failed"_s), Reader::No);
        QCOMPARE(said(u""_s), Reader::Unknown);
        // (no systemd at all is an answer; one that does not answer is not)
        QCOMPARE(Reader::runs(call.createErrorReply(QDBusError::ServiceUnknown, u""_s)), Reader::No);
        QCOMPARE(Reader::runs(call.createErrorReply(QDBusError::NoReply, u""_s)), Reader::Unknown);
        QCOMPARE(Reader::runs(call.createErrorReply(QDBusError::AccessDenied, u""_s)), Reader::Unknown);
    }

    // (nobody answers on this bus: it is told in its time all the same, though it is asked again and again)
    void reachEnds()
    {
        Sight sight;
        QList<bool> ends;
        connect(&sight, &Sight::reached, this, [&ends](bool done) {
            ends.append(done);
        });
        sight.reach(wantFor(u"invert"_s, true), 1.2, 200);
        for (int i = 0; i < 10; ++i) {
            sight.refresh();
        }
        QTRY_COMPARE_WITH_TIMEOUT(ends, QList<bool>{false}, 2000);
        QTest::qWait(300);
        QCOMPARE(ends.size(), 1);
        QVERIFY(!sight.reaching());
    }

    void voices()
    {
        QTemporaryDir folder;
        QVERIFY(!Reader::hasVoice({folder.path()}));
        QFile module(folder.path() + u"/sd_espeak-ng"_s);
        QVERIFY(module.open(QFile::WriteOnly));
        module.close();
        module.setPermissions(QFile::ReadOwner | QFile::ExeOwner);
        QVERIFY(Reader::hasVoice({folder.path()}));
    }

    void colours()
    {
        QJSEngine engine;
        const QJSValue module = engine.importModule(QStringLiteral(COLOURS_FILE));
        QVERIFY2(!module.isError(), qPrintable(module.toString()));
        const auto sample = [&](const QList<double> &colour, int kind, int active) {
            const QJSValue seen = module.property(u"sample"_s).call({engine.toScriptValue(colour), kind, 1.0, active});
            return QList<double>{seen.property(0).toNumber(), seen.property(1).toNumber(), seen.property(2).toNumber()};
        };
        for (int kind = 0; kind < 4; ++kind) {
            // (greys stay grey: nothing else on the screen changes colour)
            const QList<double> grey = sample({0.5, 0.5, 0.5}, kind, -1);
            for (const double part : grey) {
                QVERIFY2(qAbs(part - 0.5) < 0.03, qPrintable(QString::number(kind) + u": "_s + QString::number(part)));
            }
            // (each does something to a red)
            QVERIFY(sample({0.8, 0.2, 0.2}, kind, -1) != (QList<double>{0.8, 0.2, 0.2}));
        }
        // (the one at work already is not applied twice)
        const QList<double> same = sample({0.5, 0.45, 0.4}, 1, 1);
        QVERIFY(qAbs(same[0] - 0.5) < 0.01 && qAbs(same[1] - 0.45) < 0.01 && qAbs(same[2] - 0.4) < 0.01);
    }
};

QTEST_GUILESS_MAIN(AccessTest)
#include "accesstest.moc"
