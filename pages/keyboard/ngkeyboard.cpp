/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "ngkeyboard.h"

#include "keymap.h"
#include "layouts.h"

#include <KConfig>
#include <KConfigGroup>
#include <KDirWatch>
#include <KPluginFactory>

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusReply>
#include <QFile>
#include <QKeySequence>
#include <QLocale>
#include <QProcess>
#include <QStandardPaths>

#include <algorithm>
#include <functional>

using namespace Qt::StringLiterals;
using namespace NgKeyRules;

K_PLUGIN_CLASS_WITH_JSON(NgKeyboard, "kcm_ngkeyboard.json")

namespace
{
QString configPath(const QString &file)
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u'/' + file;
}

// the names of the options, one after the other
QString optionNames(const QString &options)
{
    QStringList names;
    const QStringList all = options.split(u',', Qt::SkipEmptyParts);
    for (const QString &one : all) {
        names.append(NgLayouts::optionName(one));
    }
    return names.join(u", "_s);
}

// "Meta+Alt+K" as the caps to press
QStringList capsOf(const QString &shortcut)
{
    const QKeySequence sequence = QKeySequence::fromString(shortcut, QKeySequence::PortableText);
    if (sequence.isEmpty()) {
        return {};
    }
    QStringList caps;
    const Qt::KeyboardModifiers modifiers = sequence[0].keyboardModifiers();
    const QString shift = QLocale().language() == QLocale::Italian ? u"Maiusc"_s : u"Shift"_s;
    for (const auto &[modifier, name] :
         {std::pair(Qt::MetaModifier, u"Meta"_s), std::pair(Qt::ControlModifier, u"Ctrl"_s), std::pair(Qt::AltModifier, u"Alt"_s), std::pair(Qt::ShiftModifier, shift)}) {
        if (modifiers & modifier) {
            caps.append(name);
        }
    }
    caps.append(QKeySequence(sequence[0].key()).toString(QKeySequence::NativeText));
    return caps;
}
}

NgKeyboard::NgKeyboard(QObject *parent, const KPluginMetaData &data)
    : KQuickConfigModule(parent, data)
    , m_system(systemFromEnvironment())
{
    setButtons(NoAdditionalButton);

    connect(&m_kwin, &KWinKeyboard::changed, this, &NgKeyboard::look);
    connect(&m_kwin, &KWinKeyboard::readAgain, this, &NgKeyboard::takeUp);
    connect(&m_kwin, &KWinKeyboard::answered, this, &NgKeyboard::go);
    connect(&m_kwin, &KWinKeyboard::switched, this, [this](int index) {
        // (someone has changed it meanwhile: that is the one that is wanted now)
        if (!m_keep.isEmpty() && idAt(index) != m_keep) {
            m_keep.clear();
        }
    });
    m_keeping.setSingleShot(true);
    m_keeping.setInterval(2500);
    connect(&m_keeping, &QTimer::timeout, this, [this] {
        // (KWin may take longer than this to read again and to answer: it is waited for, but not for ever)
        if (!isBack() && ++m_waited < 6) {
            m_keeping.start();
            return;
        }
        m_keep.clear();
        m_due = false;
        look();
    });
    m_soon.setSingleShot(true);
    m_soon.setInterval(120);
    connect(&m_soon, &QTimer::timeout, this, &NgKeyboard::readFiles);
    // (a slider goes through many values: only where it stops is worth writing)
    m_later.setSingleShot(true);
    m_later.setInterval(200);
    connect(&m_later, &QTimer::timeout, this, &NgKeyboard::flush);
    m_unheard.setSingleShot(true);
    m_unheard.setInterval(4000);
    connect(&m_unheard, &QTimer::timeout, this, [this] {
        // (with one that does not exist KWin has read them, and goes by the computer's own: the page says that already)
        if (m_kwin.state() == "here"_L1 && !m_broken && !heard()) {
            failed(u"layouts"_s, u"unheard"_s);
        }
    });

    auto *files = new KDirWatch(this);
    for (const QString &file : {u"kxkbrc"_s, u"kcminputrc"_s, u"kglobalshortcutsrc"_s}) {
        files->addFile(configPath(file));
    }
    connect(files, &KDirWatch::dirty, &m_soon, qOverload<>(&QTimer::start));
    connect(files, &KDirWatch::created, &m_soon, qOverload<>(&QTimer::start));
    connect(files, &KDirWatch::deleted, &m_soon, qOverload<>(&QTimer::start));

    askLogin();
    refresh();
}

NgKeyboard::~NgKeyboard()
{
    flush();
}

// --- what there is to know

void NgKeyboard::refresh()
{
    m_kwin.ask();
    readRest();
    readFiles();
}

void NgKeyboard::readFiles()
{
    m_settings = read(m_system);
    // (what has been chosen a moment ago is not in the file yet)
    for (auto one = m_toWrite.cbegin(); one != m_toWrite.cend(); ++one) {
        if (one.key() == "RepeatDelay"_L1) {
            m_settings.delay = one.value().toInt();
        } else {
            m_settings.rate = one.value().toDouble();
        }
    }
    const Words said = words();
    if (said != m_words) {
        // (changed elsewhere: to put back what was there before would undo that too)
        m_words = said;
        m_undo.clear();
    }
    const KConfig shortcuts(u"kglobalshortcutsrc"_s, KConfig::NoGlobals);
    const QStringList next = shortcuts.group(u"KDE Keyboard Layout Switcher"_s).readEntry("Switch to Next Keyboard Layout", QStringList{u"Meta+Alt+K"_s});
    const QString first = next.value(0).section(u'\t', 0, 0);
    m_nextKeys = first == "none"_L1 ? QStringList() : capsOf(first);
    look();
}

bool NgKeyboard::sameLayouts()
{
    const QList<Unit> seen = m_units;
    readFiles();
    return m_units == seen;
}

void NgKeyboard::readRest()
{
    QFile panels(configPath(u"plasma-org.kde.plasma.desktop-appletsrc"_s));
    m_panelButton = false;
    if (panels.open(QIODevice::ReadOnly)) {
        while (!panels.atEnd() && !m_panelButton) {
            m_panelButton = panels.readLine().trimmed() == "plugin=org.kde.plasma.keyboardlayout";
        }
    }
}

// (Plasma's login screen, like SDDM's, goes by the computer's own keyboard, not by the user's)
void NgKeyboard::askLogin()
{
    QDBusMessage message =
        QDBusMessage::createMethodCall(u"org.freedesktop.locale1"_s, u"/org/freedesktop/locale1"_s, u"org.freedesktop.DBus.Properties"_s, u"GetAll"_s);
    message.setArguments({u"org.freedesktop.locale1"_s});
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(message, 8000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        watcher->deleteLater();
        const QDBusReply<QVariantMap> reply(watcher->reply());
        if (!reply.isValid()) {
            return;
        }
        const QVariantMap values = reply.value();
        m_login = unitsFrom(values.value(u"X11Layout"_s).toString(), values.value(u"X11Variant"_s).toString()).value(0);
        // (a session that was not told: the same words, from who knows them)
        if (m_system.layouts.isEmpty()) {
            m_system.layouts = values.value(u"X11Layout"_s).toString();
            m_system.variants = values.value(u"X11Variant"_s).toString();
        }
        look();
    });
}

QList<Unit> NgKeyboard::computers() const
{
    const QList<Unit> told = unitsFrom(m_system.layouts, m_system.variants);
    const auto now = m_kwin.layouts();
    if (now.isEmpty()) {
        return told.isEmpty() ? QList<Unit>{{u"us"_s, {}, {}}} : told;
    }
    // KWin knows best: by the names it gives, that also tell the variant
    QList<Unit> units;
    for (qsizetype i = 0; i < now.size(); ++i) {
        Unit unit{now[i].code, {}, now[i].label};
        const Unit same = told.value(i); // (KWin may have more of them)
        const QString likely = same.layout == now[i].code ? same.variant : QString();
        unit.variant = NgLayouts::variantOf(NgLayouts::layouts(), now[i].code, now[i].name, likely);
        units.append(unit);
    }
    return units;
}

QString NgKeyboard::nameOf(const Unit &unit) const
{
    const auto *layout = NgLayouts::find(NgLayouts::layouts(), unit.layout, unit.variant);
    if (layout) {
        return layout->name;
    }
    const auto *plain = NgLayouts::find(NgLayouts::layouts(), unit.layout, QString());
    return plain ? plain->name + u" ("_s + unit.variant + u')' : unit.id();
}

bool NgKeyboard::isAt(int place, const Unit &unit) const
{
    const auto now = m_kwin.layouts().value(place);
    return !unit.layout.isEmpty() && now.code == unit.layout && NgLayouts::variantOf(NgLayouts::layouts(), now.code, now.name, unit.variant) == unit.variant;
}

int NgKeyboard::placeOf(const QString &id) const
{
    const auto one = std::find_if(m_units.cbegin(), m_units.cend(), [&id](const Unit &unit) {
        return unit.id() == id;
    });
    if (one == m_units.cend()) {
        return -1;
    }
    if (heard()) {
        const int place = int(one - m_units.cbegin());
        return place < Most ? place : -1;
    }
    for (int place = 0; place < m_kwin.layouts().size(); ++place) {
        if (isAt(place, *one)) {
            return place;
        }
    }
    return -1;
}

QString NgKeyboard::idAt(int place) const
{
    // (while it is asked what it has read, what it said before does not count)
    if (m_kwin.isReading() || heard()) {
        return m_units.value(place).id();
    }
    const auto one = std::find_if(m_units.cbegin(), m_units.cend(), [this, place](const Unit &unit) {
        return isAt(place, unit);
    });
    return one == m_units.cend() ? QString() : one->id();
}

bool NgKeyboard::heard() const
{
    const auto now = m_kwin.layouts();
    const qsizetype most = qMin<qsizetype>(m_units.size(), Most);
    if (now.size() != most) {
        return false;
    }
    for (qsizetype i = 0; i < most; ++i) {
        if (!isAt(int(i), m_units[i])) {
            return false;
        }
    }
    return true;
}

void NgKeyboard::look()
{
    m_units = m_settings.units.isEmpty() ? computers() : m_settings.units;
    if (m_kwin.state() == "none"_L1) {
        m_wanted.clear(); // (it is too late for a click of then)
    }

    // one that does not exist is enough for KWin to go by none of them
    m_broken = false;
    QVariantList layouts;
    for (qsizetype i = 0; i < m_units.size(); ++i) {
        const Unit &unit = m_units[i];
        const auto *layout = NgLayouts::find(NgLayouts::layouts(), unit.layout, unit.variant);
        const bool missing = !NgKeymap::exists(unit.layout, unit.variant);
        m_broken = m_broken || (missing && i < Most);
        layouts.append(QVariantMap{
            {u"id"_s, unit.id()},
            {u"code"_s, unit.layout},
            {u"variant"_s, unit.variant},
            {u"label"_s, unit.label.isEmpty() ? unit.layout.toUpper().left(4) : unit.label},
            {u"name"_s, nameOf(unit)},
            {u"note"_s, layout ? layout->note : QString()},
            {u"broken"_s, missing},
            {u"spare"_s, i >= Most},
        });
    }
    m_layouts = layouts;

    const bool here = m_kwin.state() == "here"_L1;
    m_instead.clear();
    m_current = -1;
    if (m_broken && here && !m_kwin.layouts().isEmpty()) {
        const auto now = m_kwin.layouts().value(m_kwin.current());
        const auto *layout = NgLayouts::named(NgLayouts::layouts(), now.code, now.name);
        m_instead = layout ? layout->name : now.name;
    } else if (!m_keep.isEmpty()) {
        // (while KWin reads again the mark stays where it was)
        const auto kept = std::find_if(m_units.cbegin(), m_units.cend(), [this](const Unit &unit) {
            return unit.id() == m_keep;
        });
        m_current = kept == m_units.cend() ? -1 : int(kept - m_units.cbegin());
    } else if (here && heard()) {
        m_current = m_kwin.current();
    }

    // (the same work at every news only if the languages are others)
    QStringList ids;
    for (const Unit &unit : std::as_const(m_units)) {
        ids.append(unit.id());
    }
    const QStringList others = withGroup(m_settings.options, u"compose"_s, QString());
    if (const QString now = ids.join(u',') + u' ' + others.join(u','); now != m_altGrOf) {
        m_altGrOf = now;
        m_lost.clear();
        const QStringList with = others + QStringList{u"compose:ralt"_s};
        for (const Unit &unit : std::as_const(m_units)) {
            m_lost.append(NgKeymap::lost(unit.layout, unit.variant, others, with));
        }
    }
    qsizetype whose = m_current;
    if (m_lost.value(whose).isEmpty()) {
        whose = std::find_if(m_lost.cbegin(), m_lost.cend(), [](const QStringList &signs) { return !signs.isEmpty(); }) - m_lost.cbegin();
    }
    m_altGrSigns = m_lost.value(whose);
    m_altGrName = m_altGrSigns.isEmpty() ? QString() : nameOf(m_units[whose]);

    if (m_error.value(u"what"_s) == "unheard"_L1 && here && (m_broken || heard())) {
        m_error.clear();
    }
    Q_EMIT changed();
}

QString NgKeyboard::currentId() const
{
    return m_units.value(m_current).id();
}

void NgKeyboard::keep(const QString &id)
{
    m_keep = id;
    m_waited = 0;
    m_keeping.start();
}

bool NgKeyboard::isBack() const
{
    if (m_due || m_kwin.isReading()) {
        return false;
    }
    // (one that was taken away, or that KWin does not take, is not waited for)
    const int place = placeOf(m_keep);
    return m_broken || (heard() && (place < 0 || place == m_kwin.current()));
}

void NgKeyboard::takeUp()
{
    if (!heard()) {
        return;
    }
    m_due = false;
    if (m_keep.isEmpty()) {
        return;
    }
    if (m_wanted == m_keep) {
        m_wanted.clear();
    }
    const int place = placeOf(m_keep);
    // (more changes may follow, and at each it starts again from the first: it is not forgotten yet)
    if (place >= 0 && place != m_kwin.current()) {
        m_kwin.use(place);
    }
}

void NgKeyboard::go()
{
    if (m_wanted.isEmpty()) {
        return;
    }
    const QString id = std::exchange(m_wanted, QString());
    const int place = placeOf(id);
    if (place >= 0) {
        m_kwin.use(place);
    } else if (m_due) {
        // (KWin has not read of it yet: when it has, it goes there)
        keep(id);
        look();
    }
}

// --- what one asks for

void NgKeyboard::failed(const QString &place, const QString &what)
{
    m_error = {{u"place"_s, place}, {u"what"_s, what}};
    Q_EMIT changed();
    Q_EMIT settle();
}

bool NgKeyboard::change(const QString &place, const QString &what, const QString &name, const std::function<bool()> &how)
{
    const Undo step{place, what, name, words(), m_keep.isEmpty() ? currentId() : m_keep};
    if (!how()) {
        // (if the file is not as it was all the same, "readFiles" shows how it is, and there is nothing to undo any more)
        readFiles();
        failed(place, u"write"_s);
        return false;
    }
    m_words = words();
    m_error.clear();
    if (m_words != step.before) {
        m_undo.append(step);
        m_due = true;
        keep(step.inUse);
        m_unheard.start();
    }
    readFiles();
    return true;
}

bool NgKeyboard::changeUnits(const QString &what, const QString &name, const QList<Unit> &units)
{
    return change(u"layouts"_s, what, name, [&units] {
        return writeUnits(units);
    });
}

void NgKeyboard::use(int index)
{
    if (index < 0 || index >= m_units.size() || index >= Most || index == m_current || !m_instead.isEmpty()) {
        return;
    }
    m_wanted = m_units[index].id();
    if (!m_keep.isEmpty()) {
        keep(m_wanted);
        look();
    }
    // (it may still have them in the order of before: where this one is, is asked first)
    m_kwin.ask();
}

bool NgKeyboard::add(const QString &code, const QString &variant)
{
    // (the file may have changed a moment ago)
    readFiles();
    const Unit unit{code, variant, {}};
    const bool there = std::any_of(m_units.cbegin(), m_units.cend(), [&unit](const Unit &one) {
        return one.id() == unit.id();
    });
    if (there || m_units.size() >= Most || !NgKeymap::exists(code, variant)) {
        return false;
    }
    return changeUnits(u"added"_s, nameOf(unit), m_units + QList{unit});
}

bool NgKeyboard::remove(int index)
{
    if (!sameLayouts() || index < 0 || index >= m_units.size() || m_units.size() < 2) {
        return false;
    }
    QList<Unit> units = m_units;
    const Unit gone = units.takeAt(index);
    return changeUnits(u"removed"_s, nameOf(gone), units);
}

bool NgKeyboard::isOnlyLatin(int index) const
{
    if (index < 0 || index >= m_units.size()) {
        return false;
    }
    QList<Unit> units = m_units;
    units.removeAt(index);
    return losesLatin(m_units, units);
}

bool NgKeyboard::isLatinLostMoving(int from, int to) const
{
    if (from < 0 || to < 0 || from >= m_units.size() || to >= m_units.size()) {
        return false;
    }
    QList<Unit> units = m_units;
    units.move(from, to);
    return losesLatin(m_units, units);
}

Unit NgKeyboard::latin() const
{
    const QList<Unit> own = unitsFrom(m_system.layouts, m_system.variants) + QList{m_login};
    const auto one = std::find_if(own.cbegin(), own.cend(), [](const Unit &unit) {
        return NgKeymap::writesLatin(unit.layout, unit.variant);
    });
    return one == own.cend() ? Unit{u"us"_s, {}, {}} : *one;
}

bool NgKeyboard::addLatin()
{
    const Unit unit = latin();
    return add(unit.layout, unit.variant);
}

bool NgKeyboard::move(int from, int to)
{
    if (!sameLayouts() || from == to || from < 0 || to < 0 || from >= m_units.size() || to >= m_units.size()) {
        return false;
    }
    QList<Unit> units = m_units;
    units.move(from, to);
    return changeUnits(u"moved"_s, nameOf(m_units[from]), units);
}

bool NgKeyboard::mend()
{
    readFiles();
    QList<Unit> units;
    QStringList gone;
    for (const Unit &unit : std::as_const(m_units)) {
        if (NgKeymap::exists(unit.layout, unit.variant)) {
            units.append(unit);
        } else {
            gone.append(nameOf(unit));
        }
    }
    if (gone.isEmpty()) {
        return false;
    }
    return changeUnits(u"removed"_s, gone.join(u", "_s), units.isEmpty() ? computers() : units);
}

bool NgKeyboard::setSwitchKeys(const QString &option)
{
    // (the others are written with it: as they are now, that may have changed a moment ago)
    readFiles();
    if (option == switchKeys()) {
        return true;
    }
    return change(u"switch"_s, u"keys"_s, {}, [&] {
        return writeOptions(withGroup(m_settings.options, u"grp"_s, option), m_system);
    });
}

bool NgKeyboard::setSwitchMode(const QString &mode)
{
    readFiles();
    if (mode == m_settings.switchMode) {
        return true;
    }
    return change(u"mode"_s, u"mode"_s, {}, [&] {
        return writeSwitchMode(mode);
    });
}

bool NgKeyboard::setComposeKey(const QString &option)
{
    readFiles();
    if (option == composeKey()) {
        return true;
    }
    return change(u"compose"_s, u"compose"_s, {}, [&] {
        return writeOptions(withGroup(m_settings.options, u"compose"_s, option), m_system);
    });
}

bool NgKeyboard::setCapsLock(const QString &what)
{
    readFiles();
    if (what == capsLock()) {
        return true;
    }
    return change(u"caps"_s, u"caps"_s, {}, [&] {
        return writeOptions(withCapsLock(m_settings.options, what), m_system);
    });
}

bool NgKeyboard::undo()
{
    // (if the file is not as this page left it any more, there is nothing to undo: "readFiles" sees to it)
    readFiles();
    if (m_undo.isEmpty()) {
        return false;
    }
    const Undo step = m_undo.takeLast();
    if (!putBack(step.before)) {
        m_undo.append(step);
        failed(step.place, u"write"_s);
        return false;
    }
    m_words = words();
    m_error.clear();
    m_due = true;
    keep(step.inUse);
    m_unheard.start();
    readFiles();
    return true;
}

bool NgKeyboard::writeHeld(const QString &place, const QString &key, const QString &value)
{
    m_error.clear();
    const bool done = NgKeyRules::writeHeld({{key, value}});
    readFiles();
    if (!done) {
        failed(place, u"write"_s);
    }
    return done;
}

bool NgKeyboard::setHeld(const QString &held)
{
    return writeHeld(u"held"_s, u"KeyRepeat"_s, held);
}

bool NgKeyboard::setNumLock(int numLock)
{
    return writeHeld(u"numLock"_s, u"NumLock"_s, QString::number(numLock));
}

void NgKeyboard::setDelay(int delay)
{
    m_toWrite.insert(u"RepeatDelay"_s, QString::number(delay));
    m_settings.delay = delay;
    m_later.start();
    Q_EMIT changed();
}

void NgKeyboard::setRate(double rate)
{
    m_toWrite.insert(u"RepeatRate"_s, QString::number(rate));
    m_settings.rate = rate;
    m_later.start();
    Q_EMIT changed();
}

bool NgKeyboard::flush()
{
    m_later.stop();
    if (m_toWrite.isEmpty()) {
        return true;
    }
    const bool done = NgKeyRules::writeHeld(std::exchange(m_toWrite, {}));
    if (done) {
        if (m_error.value(u"place"_s) == "held"_L1) {
            m_error.clear();
            Q_EMIT changed();
        }
    } else {
        readFiles();
        failed(u"held"_s, u"write"_s);
    }
    return done;
}

void NgKeyboard::dismissError()
{
    m_error.clear();
    Q_EMIT changed();
}

void NgKeyboard::openPage(const QString &pluginId)
{
    flush();
    // the program is unique: started again with a page, the window that is open shows it
    QProcess::startDetached(QCoreApplication::applicationFilePath(), {pluginId});
}

// --- for the page

QVariantList NgKeyboard::find(const QString &text) const
{
    const QLocale locale = QLocale::system();
    const auto found =
        NgLayouts::search(NgLayouts::layouts(), text, QLocale::languageToCode(locale.language()), QLocale::territoryToCode(locale.territory()), text.trimmed().isEmpty() ? 7 : 40);
    QVariantList list;
    for (const NgLayouts::Layout *layout : found) {
        const bool there = std::any_of(m_units.cbegin(), m_units.cend(), [layout](const Unit &unit) {
            return unit.id() == layout->id();
        });
        // (nobody looks for what he has, unless he says its name)
        if (there && text.trimmed().isEmpty()) {
            continue;
        }
        list.append(QVariantMap{
            {u"id"_s, layout->id()},
            {u"code"_s, layout->code},
            {u"variant"_s, layout->variant},
            {u"name"_s, layout->name},
            {u"note"_s, layout->note},
            {u"there"_s, there},
        });
    }
    return list;
}

QVariantList NgKeyboard::keys(const QString &code, const QString &variant) const
{
    const QString id = NgLayouts::Layout::idOf(code, variant) + u' ' + options();
    if (const auto known = m_keys.constFind(id); known != m_keys.constEnd()) {
        return *known;
    }
    const auto map = [](const NgKeymap::Sign &sign) {
        return QVariantMap{{u"text"_s, sign.text}, {u"waits"_s, sign.waits}};
    };
    QVariantList rows;
    const auto all = NgKeymap::keysOf(code, variant, m_settings.options);
    for (const auto &row : all) {
        QVariantList keys;
        for (const NgKeymap::Key &key : row) {
            keys.append(QVariantMap{{u"code"_s, key.code},
                                    {u"plain"_s, map(key.plain)},
                                    {u"shift"_s, map(key.shift)},
                                    {u"altGr"_s, map(key.altGr)},
                                    {u"altGrShift"_s, map(key.altGrShift)}});
        }
        rows.append(QVariant(keys));
    }
    m_keys.insert(id, rows);
    return rows;
}

QString NgKeyboard::state() const
{
    return m_kwin.state();
}

QVariantList NgKeyboard::layouts() const
{
    return m_layouts;
}

int NgKeyboard::current() const
{
    return m_current;
}

bool NgKeyboard::fromSystem() const
{
    return m_settings.units.isEmpty();
}

int NgKeyboard::most() const
{
    return Most;
}

QString NgKeyboard::instead() const
{
    return m_instead;
}

bool NgKeyboard::noLatin() const
{
    return !m_broken && !m_units.isEmpty() && !anyLatin(m_units);
}

QString NgKeyboard::latinName() const
{
    return nameOf(latin());
}

QString NgKeyboard::options() const
{
    return m_settings.options.join(u',');
}

QString NgKeyboard::loginName() const
{
    return m_login.layout.isEmpty() || m_units.isEmpty() || m_units.constFirst().id() == m_login.id() ? QString() : nameOf(m_login);
}

QString NgKeyboard::switchKeys() const
{
    return inGroup(m_settings.options, u"grp"_s);
}

QString NgKeyboard::switchKeysName() const
{
    return optionNames(switchKeys());
}

QString NgKeyboard::composeKey() const
{
    return inGroup(m_settings.options, u"compose"_s);
}

QString NgKeyboard::composeKeyName() const
{
    return optionNames(composeKey());
}

QString NgKeyboard::capsLock() const
{
    return NgKeyRules::capsLock(m_settings.options);
}

QString NgKeyboard::capsLockName() const
{
    return optionNames(capsLock());
}

QString NgKeyboard::capsLockTakenBy() const
{
    return NgKeyRules::capsLockTakenBy(m_settings.options);
}

QStringList NgKeyboard::altGrSigns() const
{
    return m_altGrSigns;
}

QString NgKeyboard::altGrName() const
{
    return m_altGrName;
}

QString NgKeyboard::switchMode() const
{
    return m_settings.switchMode;
}

QStringList NgKeyboard::nextKeys() const
{
    return m_nextKeys;
}

bool NgKeyboard::panelButton() const
{
    return m_panelButton;
}

QString NgKeyboard::held() const
{
    return m_settings.held;
}

int NgKeyboard::delay() const
{
    return m_settings.delay;
}

double NgKeyboard::rate() const
{
    return m_settings.rate;
}

int NgKeyboard::numLock() const
{
    return m_settings.numLock;
}

QStringList NgKeyboard::locked() const
{
    return m_settings.locked;
}

QVariantMap NgKeyboard::error() const
{
    return m_error;
}

QVariantMap NgKeyboard::undoable() const
{
    if (m_undo.isEmpty()) {
        return {};
    }
    const Undo &last = m_undo.constLast();
    return {{u"place"_s, last.place}, {u"what"_s, last.what}, {u"name"_s, last.name}, {u"count"_s, m_undo.size()}};
}

#include "moc_ngkeyboard.cpp"
#include "ngkeyboard.moc"
