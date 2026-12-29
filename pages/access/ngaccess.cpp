/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "ngaccess.h"

#include <KDirWatch>
#include <KPluginFactory>

#include <QCoreApplication>
#include <QDateTime>
#include <QProcess>
#include <QStandardPaths>

using namespace Qt::StringLiterals;
using namespace NgAccess;

K_PLUGIN_CLASS_WITH_JSON(NgAccessPage, "kcm_ngaccess.json")

namespace
{
constexpr int Seconds = 15;
const QString Reading = u"reader"_s;
const QStringList Things{u"zoom"_s, u"lens"_s, u"invert"_s, u"colours"_s, Reading, u"flash"_s, u"sticky"_s, u"slow"_s, u"bounce"_s, u"mouse"_s};
// they change the whole screen at once, or speak
const QStringList Tried{u"zoom"_s, u"lens"_s, u"invert"_s, u"colours"_s, Reading};

QString guardProgram()
{
    // (the program beside this page's own prefix, or where it was installed to)
    const QString found = QStandardPaths::findExecutable(u"ng-settings-access-guard"_s, {QStringLiteral(NG_LIBEXECDIR)});
    return found.isEmpty() ? QStringLiteral(NG_LIBEXECDIR "/ng-settings-access-guard") : found;
}
}

NgAccessPage::NgAccessPage(QObject *parent, const KPluginMetaData &data)
    : KQuickConfigModule(parent, data)
{
    setButtons(NoAdditionalButton);
    m_soon.setSingleShot(true);
    m_soon.setInterval(120);
    connect(&m_soon, &QTimer::timeout, this, [this] {
        readFiles();
        Q_EMIT changed();
    });
    m_look.setInterval(2000);
    connect(&m_look, &QTimer::timeout, this, [this] {
        m_sight.refresh();
        // (the reader has keys of its own, that work from anywhere)
        if (m_orca) {
            m_reader.look();
        }
    });

    connect(&m_sight, &Sight::changed, this, &NgAccessPage::changed);
    connect(&m_sight, &Sight::reached, this, [this] {
        const QMap<QString, bool> wanted = std::exchange(m_wanted, {});
        for (auto [what, on] : wanted.asKeyValueRange()) {
            if (what == Reading) {
                m_wanted.insert(what, on); // (KWin has no part in it)
            } else if (what == "flash"_L1 ? !m_sight.view().loaded.contains(effectOf(what)) : isOn(what) != on) {
                failed(what, on);
            }
        }
        Q_EMIT changed();
    });
    connect(&m_reader, &Reader::changed, this, &NgAccessPage::changed);
    connect(&m_reader, &Reader::done, this, [this] {
        const auto wanted = m_wanted.constFind(Reading);
        if (wanted != m_wanted.cend()) {
            const bool on = *wanted;
            m_wanted.erase(wanted);
            if (m_reader.on() != on) {
                failed(Reading, on);
            } else if (on && m_question.value(u"what"_s) == Reading && !m_question.contains(u"back"_s)) {
                answer("on\n"); // (for the guard to know this start of it from another)
            }
            Q_EMIT changed();
        }
    });

    auto *files = new KDirWatch(this);
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    for (const QString &name : {u"/kwinrc"_s, u"/kaccessrc"_s, u"/kdeglobals"_s, u"/kcminputrc"_s, u"/kglobalshortcutsrc"_s}) {
        files->addFile(folder + name);
    }
    connect(files, &KDirWatch::dirty, &m_soon, qOverload<>(&QTimer::start));
    connect(files, &KDirWatch::created, &m_soon, qOverload<>(&QTimer::start));
    connect(files, &KDirWatch::deleted, &m_soon, qOverload<>(&QTimer::start));
    refresh();
}

NgAccessPage::~NgAccessPage()
{
    // (what nobody has said to keep goes back now: the guard sees this end of the pipe close, and lives on)
    if (m_guard) {
        m_guard->disconnect(this);
        m_guard->closeWriteChannel();
    }
}

// --- what there is to know

void NgAccessPage::refresh()
{
    readFiles();
    m_sight.refresh();
    m_reader.refresh();
}

void NgAccessPage::takeSettings()
{
    m_settings = read();
    if (m_settings.animations > 0) {
        m_motion = m_settings.animations;
    }
}

void NgAccessPage::readFiles()
{
    takeSettings();
    const QStringList kwin{u"kwin"_s};
    m_keys = {
        {u"zoomIn"_s, keysOf(kwin, u"view_zoom_in"_s, u"Meta++"_s)},
        {u"zoomOut"_s, keysOf(kwin, u"view_zoom_out"_s, u"Meta+-"_s)},
        {u"zoomReset"_s, keysOf(kwin, u"view_actual_size"_s, u"Meta+0"_s)},
        {u"invert"_s, keysOf(kwin, u"Invert"_s, u"Meta+Ctrl+I"_s)},
        {u"reader"_s, keysOf({u"services"_s, u"org.kde.screenreader.desktop"_s}, u"toggleScreenReader"_s, u"Meta+Alt+S"_s)},
    };
    m_orca = Reader::installed();
    m_voice = Reader::hasVoice();
}

void NgAccessPage::watch(bool seen)
{
    if (seen) {
        refresh();
        m_look.start();
    } else {
        m_look.stop();
    }
}

QString NgAccessPage::state() const
{
    return m_sight.state();
}

bool NgAccessPage::isOn(const QString &what) const
{
    // (seen as asked for from the click)
    if (const auto wanted = m_wanted.constFind(what); wanted != m_wanted.cend()) {
        return *wanted;
    }
    // (on trial, and KWin is starting again: the question stays)
    if (m_question.value(u"what"_s) == what && what != Reading && m_sight.state() != "here"_L1 && !m_question.contains(u"back"_s)) {
        return true;
    }
    const View &view = m_sight.view();
    const bool here = m_sight.state() == "here"_L1;
    if (what == "zoom"_L1 || what == "lens"_L1 || what == "invert"_L1) {
        return view.active.contains(effectOf(what));
    }
    if (what == "colours"_L1) {
        return here ? view.loaded.contains(effectOf(what)) : m_settings.colours;
    }
    if (what == "shake"_L1) {
        return here ? view.loaded.contains(effectOf(what)) : m_settings.shake;
    }
    return what == Reading ? m_reader.on()
        : what == "flash"_L1 ? m_settings.flash
        : what == "sticky"_L1 ? m_settings.sticky
        : what == "slow"_L1 ? m_settings.slow
        : what == "bounce"_L1 ? m_settings.bounce
        : what == "mouse"_L1 ? m_settings.mouse
                             : false;
}

QVariantMap NgAccessPage::values() const
{
    QVariantMap values{
        {u"kind"_s, m_settings.kind},
        {u"strength"_s, m_settings.strength},
        {u"holds"_s, m_settings.holds},
        {u"slowDelay"_s, m_settings.slowDelay},
        {u"bounceDelay"_s, m_settings.bounceDelay},
        {u"animations"_s, qRound(m_settings.animations * 100)},
        {u"pointerSize"_s, m_settings.pointerSize},
        // (not among the "Things": it is on from the start for everybody, and "On now" would always be there)
        {u"shake"_s, isOn(u"shake"_s)},
    };
    for (const QString &what : Things) {
        values.insert(what, isOn(what));
    }
    return values;
}

QString NgAccessPage::why(const QString &what) const
{
    if (what == Reading) {
        return !m_orca ? u"orca"_s : m_reader.state() == "none"_L1 ? u"service"_s : QString();
    }
    if (m_settings.locked.contains(what)) {
        // (zoomed by its keys, which nobody has taken away)
        return what == "zoom"_L1 && m_sight.view().loaded.contains(effectOf(what)) ? QString() : u"locked"_s;
    }
    const QString effect = effectOf(what);
    if (m_sight.state() == "none"_L1 || (m_sight.state() != "here"_L1 && !effect.isEmpty())) {
        return u"session"_s;
    }
    if (!effect.isEmpty() && !m_sight.supports(effect)) {
        return u"missing"_s;
    }
    // (KWin's slow keys keep every key that does not repeat, and Shift, Ctrl and the like never do: the sticky ones,
    // which come after, are never told of them)
    if (what == "sticky"_L1 && m_settings.slow) {
        return u"slow"_s;
    }
    if (what == "slow"_L1) {
        return !m_settings.repeats ? u"repeat"_s : m_settings.sticky && !m_settings.slow ? u"sticky"_s : QString();
    }
    return {};
}

QVariantMap NgAccessPage::cannot() const
{
    QVariantMap all;
    for (const QString &what : Things + QStringList{u"shake"_s}) {
        if (const QString reason = why(what); !reason.isEmpty()) {
            all.insert(what, reason);
        }
    }
    for (const QString &what : {u"kind"_s, u"slowDelay"_s, u"bounceDelay"_s, u"animations"_s}) {
        if (m_settings.locked.contains(what)) {
            all.insert(what, u"locked"_s);
        }
    }
    return all;
}

QStringList NgAccessPage::on() const
{
    QStringList all;
    for (const QString &what : Things) {
        if (isOn(what)) {
            all.append(what);
        }
    }
    if (m_settings.animations <= 0) {
        all.append(u"still"_s);
    }
    return all;
}

QStringList NgAccessPage::busy() const
{
    return m_wanted.keys();
}

QVariantMap NgAccessPage::keys() const
{
    return m_keys;
}

bool NgAccessPage::voice() const
{
    return m_voice;
}

bool NgAccessPage::repeats() const
{
    return m_settings.repeats;
}

QVariantMap NgAccessPage::question() const
{
    return m_question;
}

QVariantMap NgAccessPage::trouble() const
{
    return m_trouble;
}

// --- what one asks for

bool NgAccessPage::write(const QString &what, const QList<Entry> &entries)
{
    const bool done = NgAccess::write(entries);
    takeSettings();
    setTrouble(done ? QString() : what, done ? QString() : u"write"_s);
    if (!done) {
        Q_EMIT settle();
    }
    Q_EMIT changed();
    return done;
}

void NgAccessPage::turn(const QString &what, bool on)
{
    if (what == "still"_L1) {
        write(what, animationsEntry(on ? 0 : m_motion));
        return;
    }
    const bool asked = m_question.value(u"what"_s) == what;
    if (!on && asked) {
        takeBack();
        return;
    }
    // (off always, whatever the reason for which it could not be turned on now)
    if (isOn(what) == on || (on && (!why(what).isEmpty() || (Tried.contains(what) && !m_question.isEmpty())))) {
        Q_EMIT settle();
        return;
    }
    // (the lens takes the place of the zoom: what is asked about one is about both)
    const QString pair = m_question.value(u"what"_s).toString();
    if ((what == "zoom"_L1 && pair == "lens"_L1) || (what == "lens"_L1 && pair == "zoom"_L1)) {
        takeBack();
        return;
    }
    if (on && Tried.contains(what)) {
        ask(what);
    } else {
        carryOut(what, on);
    }
}

void NgAccessPage::carryOut(const QString &what, bool on)
{
    if (what == Reading) {
        setTrouble({}, {});
        m_wanted.insert(what, on);
        m_reader.set(on);
        noteLate();
        Q_EMIT changed();
        return;
    }
    // (the zoom comes and goes by its keys: if they are at work there is nothing to write)
    const QStringList &loaded = m_sight.view().loaded;
    const bool ready = what == "zoom"_L1 && (!on || (loaded.contains(effectOf(what)) && !loaded.contains(effectOf(u"lens"_s))));
    QList<Entry> entries = ready ? QList<Entry>() : entriesFor(what, on);
    if (const int kind = std::exchange(m_kind, -1); kind >= 0 && what == "colours"_L1 && on) {
        if (!sayKind(kind)) {
            return;
        }
        entries += kindEntry(kind);
    }
    const bool onTrial = on && m_question.value(u"what"_s) == what;
    if (onTrial && !entries.isEmpty()) {
        entries += trialNote(what);
    }
    if (what == "sticky"_L1 && !on && m_settings.holds && !m_settings.locked.contains(u"holds"_s) && m_sight.state() == "here"_L1) {
        const Kept holds = keepHolds();
        write(what, stickyOff());
        m_sight.settle();
        putBack({holds});
        takeSettings();
        return;
    }
    const bool written = write(what, entries);
    noteLate();
    if (!written) {
        if (m_question.value(u"what"_s) == what) {
            answer("back\n");
        }
        return;
    }
    if (const Want want = wantFor(what, on); m_sight.state() == "here"_L1 && (!want.loaded.isEmpty() || !want.active.isEmpty())) {
        m_wanted.insert(what, on);
        // (nothing more is done once the guard is giving it back)
        const double left = m_question.value(u"until"_s).toDouble() - QDateTime::currentMSecsSinceEpoch();
        m_sight.reach(want, m_settings.zoomStep, onTrial ? int(qBound(0.0, left, 5000.0)) : 5000);
    }
    Q_EMIT changed();
}

void NgAccessPage::failed(const QString &what, bool wanted)
{
    if (m_question.value(u"what"_s) == what) {
        // (the guard has seen how things were before)
        answer("back\n");
    } else if (what != Reading) {
        // (what the files say is what there is)
        NgAccess::write(entriesFor(what, !wanted));
        takeSettings();
    }
    setTrouble(what, u"failed"_s);
    Q_EMIT settle();
}

void NgAccessPage::setKind(int kind)
{
    const QString colours = u"colours"_s;
    if (m_question.contains(u"back"_s)) {
        return; // (it would be written over what is being put back)
    }
    if (!isOn(colours)) {
        // (written only once the guard has seen the one there was)
        if (m_question.value(u"what"_s) != colours) {
            turn(colours, true);
        }
        m_kind = m_question.value(u"what"_s) == colours && m_question.value(u"until"_s).toDouble() == 0 ? kind : -1;
        return;
    }
    if (kind == m_settings.kind) {
        return;
    }
    const bool onTrial = m_question.value(u"what"_s) == colours;
    if (onTrial && (!inTime() || !sayKind(kind))) {
        Q_EMIT settle(); // (it is going back)
        return;
    }
    const bool written = write(colours, kindEntry(kind));
    noteLate();
    if (!written) {
        return;
    }
    m_sight.reconfigure(effectOf(colours));
    if (onTrial) {
        answer("again\n"); // (time to look at this one too)
    }
}

void NgAccessPage::setDelay(const QString &what, int milliseconds)
{
    write(what, delayEntry(what, milliseconds));
}

void NgAccessPage::setAnimations(int hundredths)
{
    write(u"still"_s, animationsEntry(hundredths / 100.0));
}

void NgAccessPage::zoom(bool more)
{
    m_sight.press(more ? u"view_zoom_in"_s : u"view_zoom_out"_s);
    QTimer::singleShot(500, &m_sight, &Sight::refresh);
}

void NgAccessPage::ring()
{
    m_sight.ring();
}

// --- on trial

void NgAccessPage::ask(const QString &what)
{
    setTrouble({}, {});
    m_kept = NgAccess::keep(what);
    m_before = m_sight.now(what);
    m_late = false;
    m_question = {{u"what"_s, what}, {u"until"_s, 0.0}};
    auto *guard = new QProcess(this);
    m_guard = guard;
    guard->setProcessChannelMode(QProcess::ForwardedErrorChannel);
    connect(guard, &QProcess::errorOccurred, this, [this, guard](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart && m_guard == guard) {
            guard->deleteLater();
            ended(2);
        }
    });
    connect(guard, &QProcess::readyReadStandardOutput, this, [this, guard, what] {
        const QList<QByteArray> lines = guard->readAllStandardOutput().split('\n');
        for (const QByteArray &said : lines) {
            if (m_guard != guard || m_question.contains(u"back"_s) || !said.startsWith("ready ")) {
                continue;
            }
            const double until = said.mid(6).trimmed().toDouble();
            if (until <= QDateTime::currentMSecsSinceEpoch()) {
                continue; // (this page stood still meanwhile: the guard is giving it back already)
            }
            const bool first = m_question.value(u"until"_s).toDouble() == 0;
            m_question.insert(u"until"_s, until);
            Q_EMIT questionChanged();
            if (first) {
                carryOut(what, true);
            }
        }
    });
    connect(guard, &QProcess::finished, this, [this, guard](int code, QProcess::ExitStatus status) {
        guard->deleteLater();
        if (m_guard == guard) {
            ended(status == QProcess::NormalExit ? code : 1);
        }
    });
    guard->start(guardProgram(), {what, QString::number(Seconds)});
    Q_EMIT questionChanged();
    Q_EMIT changed();
}

bool NgAccessPage::inTime() const
{
    return m_question.value(u"until"_s).toDouble() > QDateTime::currentMSecsSinceEpoch() && !m_question.contains(u"back"_s);
}

// after something was written: the time may have ended in that very moment
void NgAccessPage::noteLate()
{
    m_late = m_late || (m_question.value(u"until"_s).toDouble() > 0 && !inTime());
}

// tells the guard which kind is about to be written, for it to know it again. False: it is too late
bool NgAccessPage::sayKind(int kind)
{
    tryKind(m_kept, kind);
    answer("kind " + QByteArray::number(kind) + '\n');
    return inTime(); // (the guard may have ended while it was being told)
}

void NgAccessPage::answer(const QByteArray &word)
{
    if (m_guard) {
        if (word == "back\n") {
            // (nothing more from this side: the guard has the last word)
            m_sight.stop();
            m_wanted.clear();
            m_question.insert(u"back"_s, true);
            Q_EMIT questionChanged();
        }
        m_guard->write(word);
        // (at once: the page may be closed the next moment)
        m_guard->waitForBytesWritten(300);
    }
}

void NgAccessPage::keep()
{
    // (at the last moment it is too late: the guard is giving it back. And too early while it is not all there: should it
    // fail, the guard is the one that knows how things were)
    if (inTime() && !m_wanted.contains(m_question.value(u"what"_s).toString())) {
        m_question.insert(u"kept"_s, true);
        answer("keep\n");
        Q_EMIT questionChanged();
    }
}

void NgAccessPage::takeBack()
{
    if (!m_question.isEmpty() && !m_question.contains(u"back"_s)) {
        m_question.insert(u"asked"_s, true);
        answer("back\n");
        Q_EMIT settle();
        Q_EMIT changed();
    }
}

// the guard is gone: 0, all is back; 3, it is kept; 4, the reader is on by someone else's doing; anything else, it could not do it
void NgAccessPage::ended(int code)
{
    const QVariantMap question = std::exchange(m_question, {});
    const QString what = question.value(u"what"_s).toString();
    const QList<Kept> kept = std::exchange(m_kept, {});
    const Want before = std::exchange(m_before, {});
    const bool late = std::exchange(m_late, false);
    m_guard = nullptr;
    m_kind = -1;
    if (code != 3) {
        m_sight.stop();
        m_wanted.clear();
        const bool never = question.value(u"until"_s).toDouble() == 0;
        if (code == 4) {
            // (nothing to ask: the switch shows it in a moment)
        } else if (never && !question.contains(u"asked"_s)) {
            setTrouble(what, u"failed"_s);
        } else {
            if (!never && (code != 0 || late)) {
                // (it ended before its time, or before the last thing written here: this page does it)
                if (what == Reading) {
                    carryOut(what, false);
                } else {
                    putBack(kept);
                    takeSettings();
                    m_sight.reach(before, m_settings.zoomStep);
                }
            }
            if (code == 0 && !question.contains(u"back"_s)) {
                setTrouble(what, u"time"_s);
            }
        }
        Q_EMIT settle();
    }
    Q_EMIT questionChanged();
    refresh();
}

void NgAccessPage::dismiss()
{
    setTrouble({}, {});
}

void NgAccessPage::setTrouble(const QString &what, const QString &why)
{
    const QVariantMap trouble = why.isEmpty() ? QVariantMap() : QVariantMap{{u"what"_s, what}, {u"why"_s, why}};
    if (trouble != m_trouble) {
        m_trouble = trouble;
        Q_EMIT troubleChanged();
    }
}

void NgAccessPage::openPage(const QString &pluginId, const QString &argument)
{
    // the program is unique: started again with a page, the window that is open shows it
    QProcess::startDetached(QCoreApplication::applicationFilePath(), argument.isEmpty() ? QStringList{pluginId} : QStringList{u"--args"_s, argument, pluginId});
}

ComputerParts *NgAccessPage::parts() const
{
    return ComputerParts::self();
}

#include "moc_ngaccess.cpp"
#include "ngaccess.moc"
