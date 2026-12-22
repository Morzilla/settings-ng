/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "lookundo.h"
#include "policy.h"

#include <QColor>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>

#include <algorithm>
#include <memory>
#include <vector>

using namespace Qt::StringLiterals;
using namespace NgHistory;

namespace
{
constexpr qsizetype MostSteps = 12;
constexpr qint64 KeptFor = 24 * 60 * 60 * 1000; // (after a day the look is simply one's own)

const QString Note = Policy::ThemeFolder + u"package"_s;

// what a theme can change, and Breeze NG's own settings
const QStringList &files()
{
    static const QStringList list = [] {
        QStringList names{u"breezengrc"_s};
        for (const auto &name : {"kdeglobals"_L1, "kwinrc"_L1, "plasmarc"_L1, "kcminputrc"_L1, "ksplashrc"_L1}) {
            names << QString(name) << Policy::ThemeFolder + name;
        }
        return names;
    }();
    return list;
}

// The groups that a colour scheme writes whole: they go back whole, whatever happened to them since (a colour taken
// from the wallpaper changes by itself with it)
bool isColour(const QString &file, const QString &group)
{
    return Policy::baseName(file) == "kdeglobals"_L1 && (group.startsWith("Color"_L1) || group == "WM"_L1);
}

// what a theme writes besides the colours; "driven": in the user's own file too, so that a value found there says nothing
// of what the user has chosen since
struct Line {
    const char *file;
    const char *group;
    const char *key;
    bool driven = false;
};
constexpr Line lookLines[] = {
    {"kdeglobals", "KDE", "LookAndFeelPackage", true},
    {"kdeglobals", "KDE", "AutomaticLookAndFeel", true},
    {"kdeglobals", "KDE", "DefaultLightLookAndFeel", true},
    {"kdeglobals", "KDE", "DefaultDarkLookAndFeel", true},
    {"kdeglobals", "KDE", "contrast", true},
    {"kdeglobals", "KDE", "frameContrast", true},
    {"kdeglobals", "General", "ColorScheme", true},
    {"kdeglobals", "General", "ColorSchemeHash", true},
    {"kdeglobals", "General", "AccentColor", true},
    {"kdeglobals", "General", "accentColorFromWallpaper", true},
    {"kdeglobals", "General", "font"},
    {"kdeglobals", "General", "fixed"},
    {"kdeglobals", "General", "smallestReadableFont"},
    {"kdeglobals", "General", "toolBarFont"},
    {"kdeglobals", "General", "menuFont"},
    {"kdeglobals", "KDE", "widgetStyle"},
    {"kdeglobals", "Icons", "Theme"},
    {"kwinrc", "org.kde.kdecoration2", "library"},
    {"kwinrc", "org.kde.kdecoration2", "theme"},
    {"plasmarc", "Theme", "name"},
    {"kcminputrc", "Mouse", "cursorTheme"},
    {"ksplashrc", "KSplash", "Theme"},
    {"ksplashrc", "KSplash", "Engine"},
};

// chosen by the user after a step that kept the line as it was: it stays
bool isChosenSince(const Change &change, const Value &now)
{
    if (change.before != change.after || !now.present || change.file.startsWith(Policy::ThemeFolder) || isColour(change.file, change.group)) {
        return false;
    }
    return std::none_of(std::begin(lookLines), std::end(lookLines), [&change](const Line &line) {
        return line.driven && change.file == QLatin1String(line.file) && change.group == QLatin1String(line.group) && change.key == QLatin1String(line.key);
    });
}

QString readNote(const QString &path, bool *there)
{
    QFile file(path);
    *there = file.open(QIODevice::ReadOnly);
    return *there ? QString::fromUtf8(file.readAll()) : QString();
}

bool isPlain(const QVariant &value)
{
    switch (value.typeId()) {
    case QMetaType::QString:
    case QMetaType::QStringList:
    case QMetaType::Bool:
    case QMetaType::Int:
    case QMetaType::UInt:
    case QMetaType::LongLong:
    case QMetaType::Double:
    case QMetaType::QColor:
        return true;
    default:
        return false;
    }
}

// Only what can be sent back as it was. Without a setting it is not that wallpaper any more: nothing is promised then;
// a picture is itself with its file alone
LookUndo::Wallpapers plain(const LookUndo::Wallpapers &wallpapers)
{
    LookUndo::Wallpapers result;
    for (auto it = wallpapers.cbegin(); it != wallpapers.cend(); ++it) {
        QVariantMap kept;
        for (auto entry = it->cbegin(); entry != it->cend(); ++entry) {
            if (isPlain(entry.value())) {
                kept.insert(entry.key(), entry.value());
            }
        }
        if (kept.size() == it->size() || kept.contains(u"Image"_s)) {
            result.insert(it.key(), kept);
        }
    }
    return result;
}

QJsonObject wallpapersToJson(const LookUndo::Wallpapers &wallpapers)
{
    QJsonObject object;
    for (auto it = wallpapers.cbegin(); it != wallpapers.cend(); ++it) {
        QJsonObject wallpaper;
        for (auto entry = it->cbegin(); entry != it->cend(); ++entry) {
            wallpaper.insert(entry.key(), entry->typeId() == QMetaType::QColor ? QJsonValue(QJsonObject{{u"rgba"_s, qint64(entry->value<QColor>().rgba())}}) : QJsonValue::fromVariant(*entry));
        }
        object.insert(QString::number(it.key()), wallpaper);
    }
    return object;
}

LookUndo::Wallpapers wallpapersFromJson(const QJsonObject &object)
{
    LookUndo::Wallpapers wallpapers;
    for (auto it = object.begin(); it != object.end(); ++it) {
        QVariantMap wallpaper;
        const QJsonObject values = it.value().toObject();
        for (auto entry = values.begin(); entry != values.end(); ++entry) {
            wallpaper.insert(entry.key(), entry->isObject() ? QVariant(QColor::fromRgba(QRgb((*entry)["rgba"_L1].toInteger())))
                                              : entry->isArray() ? QVariant(entry->toVariant().toStringList()) // (Plasma takes no other list)
                                                                 : entry->toVariant());
        }
        wallpapers.insert(it.key().toInt(), wallpaper);
    }
    return wallpapers;
}

bool canBeWritten(const QString &path)
{
    const QFileInfo file(ConfigFile::resolved(path));
    return QFileInfo(file.path()).isWritable() && (!file.exists() || file.isWritable());
}

// One of the files of an undo. All of them are written beside first, which is where a full disk or a file that may not
// be written show up; then they take their places, one after the other
struct Put {
    QString path;
    std::optional<QByteArray> before; // none: it was not there
    std::optional<QByteArray> after; // none: it goes
    std::unique_ptr<QSaveFile> file;

    static std::unique_ptr<QSaveFile> written(const QString &path, const QByteArray &data)
    {
        const QString target = ConfigFile::resolved(path);
        const bool isNew = !QFile::exists(target);
        auto file = std::make_unique<QSaveFile>(target);
        if (!file->open(QIODevice::WriteOnly)) {
            return nullptr;
        }
        if (isNew) {
            file->setPermissions(QFile::ReadOwner | QFile::WriteOwner);
        }
        return file->write(data) == data.size() && file->flush() ? std::move(file) : nullptr;
    }
    bool prepare()
    {
        QFile old(path);
        if (old.exists()) {
            if (!old.open(QIODevice::ReadOnly)) {
                return false;
            }
            before = old.readAll();
        }
        if (!canBeWritten(path)) {
            return false;
        }
        if (after) {
            file = written(path, *after);
        }
        return !after || file;
    }
    bool commit()
    {
        return after ? file->commit() : !QFile::exists(path) || QFile::remove(path);
    }
    bool takeBack() const
    {
        if (!before) {
            return !QFile::exists(path) || QFile::remove(path);
        }
        const auto old = written(path, *before);
        return old && old->commit();
    }
};
}

LookUndo::LookUndo(const QString &configFolder, const QString &store)
    : m_folder(configFolder)
    , m_store(store)
{
    load();
}

LookUndo LookUndo::ofUser()
{
    return LookUndo(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation),
                    QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation) + u"/ng-settings/look-undo.json"_s);
}

void LookUndo::reload()
{
    // (what could not be written is only here)
    if ((m_kept || save()) && QFileInfo::exists(m_store)) {
        load();
    }
}

QString LookUndo::pathOf(const QString &file) const
{
    return m_folder + u'/' + file;
}

LookUndo::Shot LookUndo::shot() const
{
    Shot shot;
    for (const QString &name : files()) {
        ConfigFile file(pathOf(name));
        if (QFileInfo::exists(pathOf(name)) && file.load()) {
            shot.files.insert(name, file.groups());
        }
    }
    shot.note = readNote(pathOf(Note), &shot.noted);
    return shot;
}

QVariantMap LookUndo::marks(const Shot &shot)
{
    // (the user's value, else the theme's)
    const auto value = [&shot](const QString &group, const QString &key) {
        const Value own = shot.files.value(u"kdeglobals"_s).value(group).value(key);
        return own.present && !own.deleted() ? own.raw : shot.files.value(Policy::ThemeFolder + u"kdeglobals"_s).value(group).value(key).raw;
    };
    QVariantMap map;
    const QString automatic = value(u"KDE"_s, u"AutomaticLookAndFeel"_s);
    const QString wallpaper = value(u"General"_s, u"accentColorFromWallpaper"_s);
    map.insert(u"automatic"_s, value(u"KDE"_s, u"AutomaticLookAndFeel"_s) == "true"_L1);
    map.insert(u"wallpaper"_s, value(u"General"_s, u"accentColorFromWallpaper"_s) == "true"_L1);
    map.insert(u"theme"_s, value(u"KDE"_s, u"LookAndFeelPackage"_s));
    map.insert(u"scheme"_s, value(u"General"_s, u"ColorScheme"_s));
    map.insert(u"accent"_s, value(u"General"_s, u"AccentColor"_s));
    return map;
}

namespace
{
bool fits(const QVariantMap &marks, const QVariantMap &now)
{
    for (auto it = marks.cbegin(); it != marks.cend(); ++it) {
        if (now.value(it.key()) != *it) {
            return false;
        }
    }
    return true;
}
}

bool LookUndo::begin(Pending pending)
{
    if (m_pending) {
        return false;
    }
    pending.before = shot();
    pending.time = QDateTime::currentMSecsSinceEpoch();
    const auto screens = pending.wallpapers.size();
    pending.wallpapers = plain(pending.wallpapers);
    pending.unknown = pending.unknown || pending.wallpapers.size() < screens;
    for (const Owed &owed : std::as_const(m_owed)) {
        // (the one there now is not the one to come back to)
        if (pending.layout && owed.activity == pending.activity) {
            pending.wallpapers.insert(owed.screen, owed.wallpaper);
        }
    }
    m_pending = pending;
    if (!save()) {
        m_pending.reset();
        return false;
    }
    return true;
}

const std::optional<LookUndo::Pending> &LookUndo::pending() const
{
    return m_pending;
}

void LookUndo::drop()
{
    m_pending.reset();
    save();
}

QVariantMap LookUndo::expectedOf(const QString &theme, const QString &scheme)
{
    if (theme.isEmpty()) {
        return {{u"automatic"_s, true}};
    }
    QVariantMap expected{{u"automatic"_s, false}, {u"theme"_s, theme}};
    if (!scheme.isEmpty()) {
        expected.insert(u"scheme"_s, scheme);
    }
    return expected;
}

bool LookUndo::isDone(const Pending &pending, const Shot &now)
{
    return QDateTime::currentMSecsSinceEpoch() - pending.time < KeptFor && fits(pending.expected, marks(now));
}

bool LookUndo::record(const QString &kind, const QString &name, const Shot &before, const Shot &after, const Wallpapers &wallpapers, bool layout,
                      const QStringList &replaced, const QString &activity, bool unknown)
{
    const bool wasPending = m_pending.has_value();
    m_pending.reset();
    Step step;
    step.kind = kind;
    step.name = name;
    step.time = QDateTime::currentMSecsSinceEpoch();
    step.marks = marks(after);
    step.whole = step.marks.value(u"automatic"_s).toBool() && !marks(before).value(u"automatic"_s).toBool();
    if (step.whole) {
        // (the hour changes them, and the way back is the same)
        step.marks.remove(u"theme"_s);
        step.marks.remove(u"scheme"_s);
    }
    if (step.marks.value(u"wallpaper"_s).toBool()) {
        step.marks.remove(u"accent"_s);
    }
    step.note = before.note;
    step.noted = before.noted;
    step.layout = layout;
    step.replaced = replaced;
    step.wallpapers = plain(wallpapers);
    step.activity = activity;
    step.unknown = unknown;
    for (const QString &file : files()) {
        const Groups was = before.files.value(file);
        const Groups now = after.files.value(file);
        if (!before.files.contains(file) && after.files.contains(file)) {
            step.newFiles.append(file);
        }
        QStringList groups = was.keys() + now.keys();
        groups.removeDuplicates();
        const bool colours = std::any_of(groups.cbegin(), groups.cend(), [&](const QString &group) {
            return isColour(file, group) && was.value(group) != now.value(group);
        });
        for (const QString &group : std::as_const(groups)) {
            const Keys keysWas = was.value(group);
            const Keys keysNow = now.value(group);
            QStringList keys = keysWas.keys() + keysNow.keys();
            keys.removeDuplicates();
            for (const QString &key : std::as_const(keys)) {
                const Value one = keysWas.value(key);
                const Value other = keysNow.value(key);
                if ((one != other && Policy::kindOf(file, group, key) != Policy::Noise) || ((colours || step.whole) && isColour(file, group))
                    || (step.whole && file.startsWith(Policy::ThemeFolder))) {
                    step.changes.append({.file = file, .group = group, .key = key, .before = one, .after = other});
                }
            }
        }
    }
    if (step.whole) {
        for (const Line &line : lookLines) {
            const QString file = QString::fromLatin1(line.file);
            const QString group = QString::fromLatin1(line.group);
            const QString key = QString::fromLatin1(line.key);
            const Value value = before.files.value(file).value(group).value(key);
            if (value == after.files.value(file).value(group).value(key)) {
                step.changes.append({.file = file, .group = group, .key = key, .before = value, .after = value});
            }
        }
    }
    if (step.changes.isEmpty() && step.wallpapers.isEmpty() && before.note == after.note) {
        if (wasPending) {
            save();
        }
        return false;
    }
    m_half = false; // (the way back begins from this change now)
    // (one colour after the other is one choice: back is before the first)
    if (kind == "accent"_L1 && !m_steps.isEmpty() && m_steps.constLast().kind == kind) {
        Step &last = m_steps.last();
        for (const Change &change : std::as_const(step.changes)) {
            const auto known = std::find_if(last.changes.begin(), last.changes.end(), [&change](const Change &other) {
                return other.file == change.file && other.group == change.group && other.key == change.key;
            });
            if (known == last.changes.end()) {
                last.changes.append(change);
            } else {
                known->after = change.after;
            }
        }
        last.name = step.name;
        last.time = step.time;
        last.marks = step.marks;
        if (std::none_of(last.changes.cbegin(), last.changes.cend(), [](const Change &change) {
                return change.before != change.after;
            })) {
            m_steps.removeLast(); // (back to the first by hand)
        }
    } else {
        m_steps.append(step);
        if (m_steps.size() > MostSteps) {
            m_steps.removeFirst();
        }
    }
    save();
    return true;
}

const QList<LookUndo::Step> &LookUndo::steps() const
{
    return m_steps;
}

void LookUndo::prune(const Shot &now)
{
    // (a change half way looks like one made elsewhere, and so does an undo)
    if (m_steps.isEmpty() || m_pending || m_half) {
        return;
    }
    const QVariantMap marked = marks(now);
    const qint64 oldest = QDateTime::currentMSecsSinceEpoch() - KeptFor;
    // (the hour has changed the theme: what came after the automatic change was turned on is over, but not that)
    for (qsizetype i = m_steps.size() - 1; i >= 0; --i) {
        const Step &step = m_steps.at(i);
        if ((step.whole || i == m_steps.size() - 1) && step.time > oldest && fits(step.marks, marked)) {
            if (i < m_steps.size() - 1) {
                m_steps.resize(i + 1);
                save();
            }
            return;
        }
    }
    m_steps.clear();
    save();
}

LookUndo::Outcome LookUndo::undo(int count, QList<Change> *changes)
{
    count = std::min<int>(count, m_steps.size());
    if (count < 1) {
        return Outcome::Nothing;
    }
    // from the newest to the oldest: what each key was before all of them
    struct Place {
        QString group;
        QString key;
        bool operator==(const Place &other) const = default;
    };
    QHash<QString, QList<std::pair<Place, Value>>> wanted;
    const Shot now = shot();
    QStringList newFiles;
    QList<Owed> owed;
    bool colours = false;
    bool automatic = false;
    for (qsizetype i = m_steps.size() - 1; i >= m_steps.size() - count; --i) {
        const Step &step = m_steps.at(i);
        automatic = automatic || step.whole;
        for (const Change &change : step.changes) {
            if (isChosenSince(change, now.files.value(change.file).value(change.group).value(change.key))) {
                continue;
            }
            auto &list = wanted[change.file];
            const Place place{change.group, change.key};
            const auto known = std::find_if(list.begin(), list.end(), [&place](const auto &entry) {
                return entry.first == place;
            });
            if (known == list.end()) {
                list.append({place, change.before});
            } else {
                known->second = change.before;
            }
            colours = colours || (change.file == "kdeglobals"_L1 && isColour(change.file, change.group));
        }
        for (auto it = step.wallpapers.cbegin(); it != step.wallpapers.cend(); ++it) {
            const Owed older{.activity = step.activity, .screen = it.key(), .wallpaper = it.value()};
            owed.removeIf([&older](const Owed &newer) {
                return newer.activity == older.activity && newer.screen == older.screen;
            });
            owed.append(older);
        }
        newFiles += step.newFiles;
    }

    if (automatic) {
        // (the files where the theme of the hour has written since: they are its own, and go back whole)
        for (const QString &name : files()) {
            if (name.startsWith(Policy::ThemeFolder)) {
                wanted[name];
            }
        }
    }

    const auto giveUp = [changes] {
        changes->clear();
        return Outcome::Nothing;
    };
    // nobody writes the files meanwhile (KConfig takes the same locks)
    std::vector<std::unique_ptr<QLockFile>> locks;
    QHash<QString, ConfigFile> open;
    QStringList names = wanted.keys();
    names.sort();
    for (const QString &name : std::as_const(names)) {
        const QString path = pathOf(name);
        QDir().mkpath(QFileInfo(path).path());
        auto lock = std::make_unique<QLockFile>(ConfigFile::resolved(path) + u".lock"_s);
        ConfigFile file(path);
        if (!lock->tryLock(2000) || !file.load()) {
            return giveUp();
        }
        locks.push_back(std::move(lock));
        open.insert(name, file);
    }
    QStringList touched;
    for (const QString &name : std::as_const(names)) {
        ConfigFile &file = *open.find(name);
        const auto put = [&](const QString &group, const QString &key, const Value &value) {
            const Value current = file.value(group, key);
            if (current != value && !file.isImmutable(group, key)) {
                changes->append({.file = name, .group = group, .key = key, .before = current, .after = value});
                file.setValue(group, key, value);
                if (!touched.contains(name)) {
                    touched.append(name);
                }
            }
        };
        const auto &list = std::as_const(wanted)[name];
        for (const auto &[place, value] : list) {
            put(place.group, place.key, value);
        }
        const bool theThemes = automatic && name.startsWith(Policy::ThemeFolder);
        if ((colours && name == "kdeglobals"_L1) || theThemes) {
            // (what came after, which these did not have)
            const Groups groups = file.groups();
            for (auto group = groups.cbegin(); group != groups.cend(); ++group) {
                if (!theThemes && !isColour(name, group.key())) {
                    continue;
                }
                for (auto key = group->cbegin(); key != group->cend(); ++key) {
                    const Place place{group.key(), key.key()};
                    if (std::none_of(list.cbegin(), list.cend(), [&place](const auto &entry) {
                            return entry.first == place;
                        })) {
                        put(place.group, place.key, Value());
                    }
                }
            }
        }
    }
    std::vector<Put> puts;
    for (const QString &name : std::as_const(touched)) {
        const ConfigFile &file = *open.constFind(name);
        const bool goes = (newFiles.contains(name) || (automatic && name.startsWith(Policy::ThemeFolder))) && file.groups().isEmpty();
        puts.push_back({.path = pathOf(name), .before = {}, .after = goes ? std::nullopt : std::optional(file.text()), .file = {}});
    }
    const Step &oldest = m_steps.at(m_steps.size() - count);
    if (oldest.noted != now.noted || oldest.note != now.note) {
        QDir().mkpath(QFileInfo(pathOf(Note)).path());
        puts.push_back({.path = pathOf(Note), .before = {}, .after = oldest.noted ? std::optional(oldest.note.toUtf8()) : std::nullopt, .file = {}});
    }
    if (!std::all_of(puts.begin(), puts.end(), [](Put &put) {
            return put.prepare();
        })) {
        return giveUp();
    }
    // (noted before the first: if the program or the computer stops here, the page still offers to finish it)
    const bool wasHalf = std::exchange(m_half, true);
    save();
    const auto failed = std::find_if_not(puts.begin(), puts.end(), [](Put &put) {
        return put.commit();
    });
    if (failed != puts.end()) {
        bool back = true;
        for (auto put = puts.begin(); put != failed; ++put) {
            back = put->takeBack() && back;
        }
        m_half = wasHalf || !back;
        save();
        return back ? giveUp() : Outcome::Half;
    }
    m_half = false;
    m_steps.resize(m_steps.size() - count);
    for (const Owed &wallpaper : std::as_const(owed)) {
        m_owed.removeIf([&wallpaper](const Owed &known) {
            return known.activity == wallpaper.activity && known.screen == wallpaper.screen;
        });
        m_owed.append(wallpaper);
    }
    save();
    return Outcome::Done;
}

bool LookUndo::isHalf() const
{
    return m_half;
}

const QList<LookUndo::Owed> &LookUndo::owed() const
{
    return m_owed;
}

void LookUndo::settle(const Owed &owed)
{
    if (m_owed.removeOne(owed)) {
        save();
    }
}

void LookUndo::forget()
{
    m_steps.clear();
    m_pending.reset();
    m_owed.clear();
    m_half = false;
    save();
}

bool LookUndo::isKept() const
{
    return m_kept;
}

bool LookUndo::save()
{
    m_kept = write();
    return m_kept;
}

bool LookUndo::write() const
{
    if (m_steps.isEmpty() && !m_pending && m_owed.isEmpty()) {
        return !QFile::exists(m_store) || QFile::remove(m_store);
    }
    QJsonArray list;
    for (const Step &step : m_steps) {
        QJsonObject object{
            {u"kind"_s, step.kind},
            {u"name"_s, step.name},
            {u"entry"_s, toJson(Entry{.id = 0, .time = step.time, .undoOf = 0, .changes = step.changes})},
            {u"marks"_s, QJsonObject::fromVariantMap(step.marks)},
            {u"newFiles"_s, QJsonArray::fromStringList(step.newFiles)},
            {u"wallpapers"_s, wallpapersToJson(step.wallpapers)},
            {u"activity"_s, step.activity},
            {u"unknown"_s, step.unknown},
            {u"layout"_s, step.layout},
            {u"whole"_s, step.whole},
            {u"replaced"_s, QJsonArray::fromStringList(step.replaced)},
        };
        if (step.noted) {
            object.insert(u"note"_s, step.note);
        }
        list.append(object);
    }
    QJsonArray owed;
    for (const Owed &wallpaper : m_owed) {
        owed.append(QJsonObject{{u"activity"_s, wallpaper.activity}, {u"wallpapers"_s, wallpapersToJson({{wallpaper.screen, wallpaper.wallpaper}})}});
    }
    QJsonObject all{{u"steps"_s, list}, {u"owed"_s, owed}, {u"half"_s, m_half}};
    if (m_pending) {
        // (the lines as they were, in the same words as a step's)
        Entry entry{.id = 0, .time = m_pending->time, .undoOf = 0, .changes = {}};
        for (auto file = m_pending->before.files.cbegin(); file != m_pending->before.files.cend(); ++file) {
            for (auto group = file->cbegin(); group != file->cend(); ++group) {
                for (auto key = group->cbegin(); key != group->cend(); ++key) {
                    if (Policy::kindOf(file.key(), group.key(), key.key()) != Policy::Noise || isColour(file.key(), group.key())) {
                        entry.changes.append({.file = file.key(), .group = group.key(), .key = key.key(), .before = *key, .after = {}});
                    }
                }
            }
        }
        QJsonObject own;
        for (auto it = m_pending->own.cbegin(); it != m_pending->own.cend(); ++it) {
            own.insert(it.key(), *it);
        }
        QJsonObject object{
            {u"kind"_s, m_pending->kind},
            {u"name"_s, m_pending->name},
            {u"entry"_s, toJson(entry)},
            {u"files"_s, QJsonArray::fromStringList(m_pending->before.files.keys())},
            {u"wallpapers"_s, wallpapersToJson(m_pending->wallpapers)},
            {u"activity"_s, m_pending->activity},
            {u"unknown"_s, m_pending->unknown},
            {u"layout"_s, m_pending->layout},
            {u"own"_s, own},
            {u"expected"_s, QJsonObject::fromVariantMap(m_pending->expected)},
        };
        if (m_pending->before.noted) {
            object.insert(u"note"_s, m_pending->before.note);
        }
        all.insert(u"pending"_s, object);
    }
    QDir().mkpath(QFileInfo(m_store).path());
    QSaveFile file(m_store);
    const QByteArray data = QJsonDocument(all).toJson(QJsonDocument::Compact);
    return file.open(QIODevice::WriteOnly) && file.setPermissions(QFile::ReadOwner | QFile::WriteOwner) && file.write(data) == data.size() && file.commit();
}

void LookUndo::load()
{
    m_steps.clear();
    m_pending.reset();
    m_owed.clear();
    m_half = false;
    QFile file(m_store);
    if (file.size() > 8 * 1024 * 1024 || !file.open(QIODevice::ReadOnly)) {
        return;
    }
    const QJsonObject all = QJsonDocument::fromJson(file.readAll()).object();
    m_half = all["half"_L1].toBool();
    const QJsonArray owed = all["owed"_L1].toArray();
    for (const QJsonValue &json : owed) {
        const Wallpapers wallpapers = wallpapersFromJson(json["wallpapers"_L1].toObject());
        for (auto it = wallpapers.cbegin(); it != wallpapers.cend(); ++it) {
            m_owed.append({.activity = json["activity"_L1].toString(), .screen = it.key(), .wallpaper = *it});
        }
    }
    const QJsonArray list = all["steps"_L1].toArray();
    for (const QJsonValue &json : list) {
        Step step;
        step.kind = json["kind"_L1].toString();
        step.name = json["name"_L1].toString();
        const Entry entry = entryFromJson(json["entry"_L1].toObject());
        step.time = entry.time;
        // (written back by name: only to the files that are ours to touch)
        for (const Change &change : entry.changes) {
            if (files().contains(change.file)) {
                step.changes.append(change);
            }
        }
        step.marks = json["marks"_L1].toObject().toVariantMap();
        const QJsonArray newFiles = json["newFiles"_L1].toArray();
        for (const QJsonValue &name : newFiles) {
            step.newFiles.append(name.toString());
        }
        step.noted = json["note"_L1].isString();
        step.note = json["note"_L1].toString();
        step.wallpapers = wallpapersFromJson(json["wallpapers"_L1].toObject());
        step.activity = json["activity"_L1].toString();
        step.unknown = json["unknown"_L1].toBool();
        step.layout = json["layout"_L1].toBool();
        step.whole = json["whole"_L1].toBool();
        step.replaced = json["replaced"_L1].toVariant().toStringList();
        m_steps.append(step);
    }
    if (const QJsonObject json = all["pending"_L1].toObject(); !json.isEmpty()) {
        Pending pending;
        pending.kind = json["kind"_L1].toString();
        pending.name = json["name"_L1].toString();
        const Entry entry = entryFromJson(json["entry"_L1].toObject());
        pending.time = entry.time;
        const QStringList there = json["files"_L1].toVariant().toStringList();
        for (const QString &name : there) {
            if (files().contains(name)) {
                pending.before.files.insert(name, {});
            }
        }
        for (const Change &change : entry.changes) {
            if (files().contains(change.file)) {
                pending.before.files[change.file][change.group].insert(change.key, change.before);
            }
        }
        pending.before.noted = json["note"_L1].isString();
        pending.before.note = json["note"_L1].toString();
        pending.wallpapers = wallpapersFromJson(json["wallpapers"_L1].toObject());
        pending.activity = json["activity"_L1].toString();
        pending.unknown = json["unknown"_L1].toBool();
        pending.layout = json["layout"_L1].toBool();
        const QVariantMap own = json["own"_L1].toObject().toVariantMap();
        for (auto it = own.cbegin(); it != own.cend(); ++it) {
            pending.own.insert(it.key(), it->toString());
        }
        pending.expected = json["expected"_L1].toObject().toVariantMap();
        m_pending = pending;
    }
}
