/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "history.h"
#include "policy.h"

#include <KConfig>
#include <KConfigGroup>

#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QLockFile>
#include <QSaveFile>
#include <QSocketNotifier>
#include <QStandardPaths>

#include <algorithm>
#include <memory>
#include <vector>

#include <sys/inotify.h>
#include <unistd.h>

using namespace Qt::StringLiterals;

namespace NgHistory
{
namespace
{
constexpr qint64 KeptDays = 90;
constexpr qsizetype MostEntries = 2000;
constexpr qint64 LargestHistory = 8 * 1024 * 1024;
constexpr auto OnlyOwner = QFile::ReadOwner | QFile::WriteOwner;

// a value as ["raw", "options"], null when the key was not there
QJsonValue toJson(const Value &value)
{
    if (!value.present) {
        return QJsonValue(QJsonValue::Null);
    }
    return value.options.isEmpty() ? QJsonArray{value.raw} : QJsonArray{value.raw, value.options};
}

Value valueFromJson(const QJsonValue &json)
{
    Value value;
    if (json.isArray()) {
        value.present = true;
        value.raw = json.toArray().at(0).toString();
        value.options = json.toArray().at(1).toString();
    }
    return value;
}

bool writePrivately(const QString &path, const QByteArray &data)
{
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly) && file.setPermissions(OnlyOwner) && file.write(data) == data.size() && file.commit();
}
}

QJsonObject toJson(const Entry &entry)
{
    QJsonArray changes;
    for (const Change &change : entry.changes) {
        QJsonObject object{{u"file"_s, change.file}, {u"group"_s, change.group}, {u"key"_s, change.key}, {u"before"_s, toJson(change.before)}, {u"after"_s, toJson(change.after)}};
        if (change.companion) {
            object.insert(u"companion"_s, true);
        }
        if (change.tooLong) {
            object.insert(u"tooLong"_s, true);
        }
        changes.append(object);
    }
    QJsonObject object{{u"id"_s, entry.id}, {u"time"_s, entry.time}, {u"changes"_s, changes}};
    if (entry.undoOf != 0) {
        object.insert(u"undoOf"_s, entry.undoOf);
    }
    return object;
}

Entry entryFromJson(const QJsonObject &object)
{
    Entry entry;
    entry.id = object.value("id"_L1).toInteger();
    entry.time = object.value("time"_L1).toInteger();
    entry.undoOf = object.value("undoOf"_L1).toInteger();
    const QJsonArray changes = object.value("changes"_L1).toArray();
    for (const QJsonValue &json : changes) {
        Change change;
        change.file = json["file"_L1].toString();
        change.group = json["group"_L1].toString();
        change.key = json["key"_L1].toString();
        change.before = valueFromJson(json["before"_L1]);
        change.after = valueFromJson(json["after"_L1]);
        change.companion = json["companion"_L1].toBool();
        change.tooLong = json["tooLong"_L1].toBool();
        entry.changes.append(change);
    }
    return entry;
}

QString defaultFolder()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation) + u"/ng-settings/history"_s;
}

QString entriesFile(const QString &folder)
{
    return folder + u"/changes.jsonl"_s;
}

QString snapshotFile(const QString &folder)
{
    return folder + u"/snapshot.json"_s;
}

void removeHistory(const QString &folder)
{
    QFile::remove(entriesFile(folder));
    QFile::remove(snapshotFile(folder));
    QDir().rmdir(folder);
}

namespace
{
// the entries in the file, oldest first; whole: false when a line was cut short (by a crash, a full disk) and passed over
QList<Entry> readEntries(const QString &folder, bool *whole)
{
    QList<Entry> entries;
    *whole = true;
    QFile file(entriesFile(folder));
    if (!file.open(QIODevice::ReadOnly)) {
        return entries;
    }
    while (!file.atEnd()) {
        const QByteArray line = file.readLine();
        const Entry entry = entryFromJson(QJsonDocument::fromJson(line).object());
        if (entry.id > 0 && !entry.changes.isEmpty()) {
            entries.append(entry);
        } else {
            *whole = false;
        }
        *whole = *whole && line.endsWith('\n');
    }
    return entries;
}

bool writeEntriesTo(const QString &folder, const QList<Entry> &entries)
{
    QByteArray data;
    for (const Entry &entry : entries) {
        data += QJsonDocument(toJson(entry)).toJson(QJsonDocument::Compact) + '\n';
    }
    return writePrivately(entriesFile(folder), data);
}

bool removeOld(QList<Entry> &entries)
{
    const qint64 oldest = QDateTime::currentDateTime().addDays(-KeptDays).toMSecsSinceEpoch();
    return entries.removeIf([oldest](const Entry &entry) {
        return entry.time < oldest;
    }) > 0;
}
}

void forgetOldEntries(const QString &folder)
{
    bool whole = true;
    QList<Entry> entries = readEntries(folder, &whole);
    if (!removeOld(entries)) {
        return;
    }
    if (entries.isEmpty()) {
        removeHistory(folder);
    } else {
        writeEntriesTo(folder, entries);
    }
}

namespace
{
QString themeOf(const Groups &globals, const QString &key)
{
    return globals.value(u"KDE"_s).value(key).raw;
}

// (the font of the title bars is kept among their colours)
bool isColour(const Change &change)
{
    return change.group.startsWith("Color"_L1) || (change.group == "WM"_L1 && change.key != "activeFont"_L1);
}

// Colours taken from the wallpaper change at every new picture, which a slideshow does all day: not the user's doing.
void leaveOutWallpaperColours(QList<Change> &changes, const Groups &was, const Groups &now)
{
    const auto fromWallpaper = [](const Groups &globals) {
        return globals.value(u"General"_s).value(u"accentColorFromWallpaper"_s).raw == "true"_L1;
    };
    const auto of = [](const Groups &globals, const QString &key) {
        return globals.value(u"General"_s).value(key).raw;
    };
    // (Another colour scheme, chosen by hand, does change the colours. "AccentColor" says nothing: Plasma writes only the
    // colours it has worked out.)
    if (!fromWallpaper(was) || !fromWallpaper(now) || of(was, u"ColorScheme"_s) != of(now, u"ColorScheme"_s)) {
        return;
    }
    changes.removeIf([](const Change &change) {
        return change.file == "kdeglobals"_L1
            && (isColour(change) || change.key == "AccentColor"_L1 || change.key == "ColorSchemeHash"_L1);
    });
}

// A theme that follows day and night changes twice a day by itself: that is not the user's doing, and not kept.
void leaveOutAutomaticTheme(QList<Change> &changes, const Groups &was, const Groups &now)
{
    const QString automatic = u"AutomaticLookAndFeel"_s;
    const QString theme = themeOf(now, u"LookAndFeelPackage"_s);
    if (themeOf(was, automatic) != "true"_L1 || themeOf(now, automatic) != "true"_L1 || theme == themeOf(was, u"LookAndFeelPackage"_s)
        || (theme != themeOf(now, u"DefaultLightLookAndFeel"_s) && theme != themeOf(now, u"DefaultDarkLookAndFeel"_s))) {
        return;
    }
    // (only what a theme writes: anything else changed in the same moment stays)
    changes.removeIf([](const Change &change) {
        static const QStringList keys{u"LookAndFeelPackage"_s, u"widgetStyle"_s, u"ColorScheme"_s, u"ColorSchemeHash"_s};
        return change.file.startsWith(Policy::ThemeFolder)
            || (change.file == "kdeglobals"_L1 && (isColour(change) || change.group == "Icons"_L1 || keys.contains(change.key)));
    });
}
}

History::History(const QString &configFolder, const QString &folder, QObject *parent)
    : QObject(parent)
    , m_configFolder(configFolder)
    , m_folder(folder)
{
    m_quiet.setSingleShot(true);
    m_longest.setSingleShot(true);
    setQuietTime(2000, 15000);
    connect(&m_quiet, &QTimer::timeout, this, &History::compare);
    connect(&m_longest, &QTimer::timeout, this, &History::compare);
    m_daily.setInterval(24 * 60 * 60 * 1000);
    m_daily.setTimerType(Qt::VeryCoarseTimer);
    connect(&m_daily, &QTimer::timeout, this, &History::prune);
}

History::~History()
{
    if (m_inotify >= 0) {
        ::close(m_inotify);
    }
}

void History::setTellers(const Asker &before, const Teller &after)
{
    m_before = before;
    m_after = after;
}

void History::setHolders(const HoldersOf &holders)
{
    m_holders = holders;
}

void History::setQuietTime(int quiet, int longest)
{
    m_quiet.setInterval(quiet);
    m_longest.setInterval(longest);
}

bool History::start()
{
    if (!QDir().mkpath(m_folder) || !QFile::setPermissions(m_folder, OnlyOwner | QFile::ExeOwner)) {
        qWarning() << "the history's folder cannot be made:" << m_folder;
        return false;
    }
    loadEntries();
    prune();
    loadSnapshot();
    m_inotify = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
    if (m_inotify < 0) {
        qWarning() << "the configuration folder cannot be watched";
        return false;
    }
    m_notifier = new QSocketNotifier(m_inotify, QSocketNotifier::Read, this);
    connect(m_notifier, &QSocketNotifier::activated, this, &History::readEvents);
    watch();
    if (m_watches.isEmpty()) {
        return false;
    }
    m_daily.start();
    // (what changed while the service was not running, between a logout and a login: noted now)
    compareAs(0, true);
    return true;
}

QString History::pathOf(const QString &file) const
{
    return m_configFolder + u'/' + file;
}

// The folders are watched, not the files: KConfig writes a file beside and renames it over the old one, and a watch
// on the old one would see nothing after that. A file that is a link is written where the link leads: that folder is
// watched too.
void History::watch()
{
    QHash<QString, QStringList> folders;
    const QString themeFolder = QString(Policy::ThemeFolder).chopped(1);
    folders[m_configFolder].append(themeFolder);
    const QStringList files = Policy::files();
    for (const QString &file : files) {
        const QFileInfo info(pathOf(file));
        if (info.dir().exists()) {
            folders[info.path()].append(info.fileName());
        }
        const QString target = info.canonicalFilePath();
        if (!target.isEmpty() && target != info.filePath()) {
            const QFileInfo real(target);
            folders[real.path()].append(real.fileName());
        }
    }
    QHash<int, QStringList> watches;
    for (auto it = folders.cbegin(); it != folders.cend(); ++it) {
        // (the same folder by another name gives the same number: its names are added)
        const int id = inotify_add_watch(m_inotify, QFile::encodeName(it.key()).constData(), IN_CLOSE_WRITE | IN_MOVED_TO | IN_MOVED_FROM | IN_CREATE | IN_DELETE | IN_ONLYDIR);
        if (id >= 0) {
            watches[id] += it.value();
        } else {
            qWarning() << "not watched:" << it.key();
        }
    }
    for (auto it = m_watches.cbegin(); it != m_watches.cend(); ++it) {
        if (!watches.contains(it.key())) {
            inotify_rm_watch(m_inotify, it.key());
        }
    }
    m_watches = watches;
}

void History::readEvents()
{
    alignas(inotify_event) char buffer[16 * 1024];
    bool ours = false;
    bool folders = false;
    while (true) {
        const ssize_t size = ::read(m_inotify, buffer, sizeof(buffer));
        if (size <= 0) {
            break;
        }
        for (ssize_t at = 0; at < size;) {
            const auto *event = reinterpret_cast<const inotify_event *>(buffer + at);
            at += sizeof(inotify_event) + event->len;
            if (event->mask & IN_Q_OVERFLOW) {
                ours = true;
                folders = true;
                continue;
            }
            if (event->len == 0) {
                continue;
            }
            const QString name = QFile::decodeName(event->name);
            if (m_watches.value(event->wd).contains(name)) {
                ours = true;
                // (a link may lead elsewhere now, the theme's folder may be new)
                folders = folders || (event->mask & (IN_CREATE | IN_MOVED_TO | IN_ISDIR));
            }
        }
    }
    if (folders) {
        watch();
    }
    if (ours) {
        wake();
    }
}

void History::wake()
{
    m_quiet.start();
    if (!m_longest.isActive()) {
        m_longest.start();
    }
}

Groups History::read(const QString &file, bool *ok) const
{
    ConfigFile config(pathOf(file));
    *ok = config.load();
    Groups kept;
    if (*ok) {
        const Groups all = config.groups();
        for (auto group = all.cbegin(); group != all.cend(); ++group) {
            for (auto key = group->cbegin(); key != group->cend(); ++key) {
                if (Policy::kindOf(file, group.key(), key.key()) != Policy::Noise) {
                    kept[group.key()].insert(key.key(), key.value());
                }
            }
        }
    }
    return kept;
}

bool History::compare()
{
    return compareAs(0, false);
}

bool History::compareAs(qint64 undoOf, bool atStart)
{
    m_quiet.stop();
    m_longest.stop();

    QList<Change> found;
    bool moved = false; // (the snapshot, even when nothing in it is worth an entry)
    qint64 time = 0;
    const Groups globalsBefore = m_snapshot.value(u"kdeglobals"_s);
    const QStringList files = Policy::files();
    for (const QString &file : files) {
        bool ok = false;
        const Groups now = read(file, &ok);
        if (!ok) {
            continue; // (it cannot be read at the moment: as it was)
        }
        if (atStart && !m_snapshot.contains(file)) {
            m_snapshot.insert(file, now); // (the first time: what is there is where it begins)
            moved = true;
            continue;
        }
        const Groups was = m_snapshot.value(file);
        if (now == was) {
            continue;
        }
        moved = true;
        QList<Change> settings;
        QList<Change> companions;
        QStringList groupNames = was.keys() + now.keys();
        groupNames.removeDuplicates();
        for (const QString &group : std::as_const(groupNames)) {
            const Keys before = was.value(group);
            const Keys after = now.value(group);
            QStringList keys = before.keys() + after.keys();
            keys.removeDuplicates();
            for (const QString &key : std::as_const(keys)) {
                Change change{file, group, key, before.value(key), after.value(key)};
                if (Policy::isSame(file, group, change.before, change.after)) {
                    continue;
                }
                if (change.before.raw.size() > Policy::LongestValue || change.after.raw.size() > Policy::LongestValue) {
                    change.tooLong = true;
                    change.before.raw.clear();
                    change.after.raw.clear();
                }
                change.companion = Policy::kindOf(file, group, key) == Policy::Companion;
                (change.companion ? companions : settings).append(change);
            }
        }
        if (!settings.isEmpty()) {
            found += settings + companions;
            time = qMax(time, QFileInfo(ConfigFile::resolved(pathOf(file))).lastModified().toMSecsSinceEpoch());
        }
        m_snapshot.insert(file, now);
    }
    leaveOutAutomaticTheme(found, globalsBefore, m_snapshot.value(u"kdeglobals"_s));
    leaveOutWallpaperColours(found, globalsBefore, m_snapshot.value(u"kdeglobals"_s));
    if (!found.isEmpty()) {
        const qint64 present = QDateTime::currentMSecsSinceEpoch();
        // (at the start, when the file was written; not in the future, whatever its date says)
        record(found, atStart && time > 0 ? qMin(time, present) : present, undoOf);
    }
    if (moved) {
        saveSnapshot();
        Q_EMIT changed();
    }
    return !found.isEmpty();
}

void History::record(const QList<Change> &changes, qint64 time, qint64 undoOf)
{
    Entry entry;
    entry.id = m_entries.isEmpty() ? 1 : m_entries.constLast().id + 1;
    entry.time = time;
    entry.undoOf = undoOf;
    entry.changes = changes;
    m_entries.append(entry);

    QFile file(entriesFile(m_folder));
    if (file.open(QIODevice::ReadWrite | QIODevice::Append, OnlyOwner)) {
        file.setPermissions(OnlyOwner);
        // (the last line was cut short, by a disk that was full: this one is not to be lost with it)
        if (file.size() > 0 && file.seek(file.size() - 1) && file.read(1) != "\n") {
            file.write("\n");
        }
        file.write(QJsonDocument(toJson(entry)).toJson(QJsonDocument::Compact) + '\n');
        file.close();
    } else {
        qWarning() << "the history cannot be written:" << file.errorString();
    }
    if (m_entries.size() > MostEntries || QFileInfo(entriesFile(m_folder)).size() > LargestHistory) {
        prune();
    }
}

void History::loadEntries()
{
    bool whole = true;
    m_entries = readEntries(m_folder, &whole);
    if (!whole) {
        writeEntries(); // (or the next entry would be written on the line cut short, and lost with it)
    }
}

bool History::writeEntries() const
{
    return writeEntriesTo(m_folder, m_entries);
}

void History::prune()
{
    const qsizetype before = m_entries.size();
    removeOld(m_entries);
    // (a tenth less than the limit, so as not to do it at every change)
    if (m_entries.size() > MostEntries) {
        m_entries.remove(0, m_entries.size() - MostEntries * 9 / 10);
    }
    if (m_entries.size() != before) {
        writeEntries();
    }
    while (m_entries.size() > 1 && QFileInfo(entriesFile(m_folder)).size() > LargestHistory) {
        m_entries.remove(0, qMax(qsizetype(1), m_entries.size() / 10));
        if (!writeEntries()) {
            break;
        }
    }
    if (m_entries.size() != before) {
        Q_EMIT changed();
    }
}

void History::loadSnapshot()
{
    m_snapshot.clear();
    QFile file(snapshotFile(m_folder));
    if (!file.open(QIODevice::ReadOnly)) {
        return;
    }
    const QJsonObject files = QJsonDocument::fromJson(file.readAll()).object();
    for (auto it = files.constBegin(); it != files.constEnd(); ++it) {
        Groups groups;
        const QJsonObject json = it->toObject();
        for (auto group = json.constBegin(); group != json.constEnd(); ++group) {
            const QJsonObject keys = group->toObject();
            for (auto key = keys.constBegin(); key != keys.constEnd(); ++key) {
                groups[group.key()].insert(key.key(), valueFromJson(*key));
            }
        }
        m_snapshot.insert(it.key(), groups);
    }
}

void History::saveSnapshot() const
{
    QJsonObject files;
    for (auto it = m_snapshot.cbegin(); it != m_snapshot.cend(); ++it) {
        QJsonObject groups;
        for (auto group = it->cbegin(); group != it->cend(); ++group) {
            QJsonObject keys;
            for (auto key = group->cbegin(); key != group->cend(); ++key) {
                keys.insert(key.key(), toJson(key.value()));
            }
            groups.insert(group.key(), keys);
        }
        files.insert(it.key(), groups);
    }
    if (!writePrivately(snapshotFile(m_folder), QJsonDocument(files).toJson(QJsonDocument::Compact))) {
        qWarning() << "the snapshot cannot be written";
    }
}

Value History::current(const Change &change) const
{
    return m_snapshot.value(change.file).value(change.group).value(change.key);
}

int History::count() const
{
    return m_entries.size();
}

namespace
{
// What the page "Accessibility" had on trial went back by itself, nobody having said to keep it: to undo that would turn
// it on for good, and without asking. Its note goes with it, and only then together with it.
bool wasOnTrial(const Entry &entry, const Change &change)
{
    return change.file == "kwinrc"_L1 && std::any_of(entry.changes.cbegin(), entry.changes.cend(), [](const Change &other) {
        return Policy::isTrialNote(other.file, other.group, other.key) && other.before.present && !other.after.present;
    });
}
}

QJsonArray History::entries(int limit) const
{
    QJsonArray list;
    for (auto entry = m_entries.crbegin(); entry != m_entries.crend() && list.size() < limit; ++entry) {
        bool now = true;
        bool back = true;
        bool undoable = false;
        for (const Change &change : entry->changes) {
            if (change.companion || change.tooLong) {
                continue;
            }
            undoable = undoable || !wasOnTrial(*entry, change);
            const Value value = current(change);
            now = now && Policy::isSame(change.file, change.group, value, change.after);
            back = back && Policy::isSame(change.file, change.group, value, change.before);
        }
        QJsonObject object = toJson(*entry);
        object.insert(u"state"_s, now ? u"now"_s : back ? u"back"_s : u"changed"_s);
        object.insert(u"undoable"_s, undoable);
        list.append(object);
    }
    return list;
}

namespace
{
// locked by the system's own files, which KConfig reads under the user's
bool isLocked(const KConfig &config, const Change &change)
{
    const QStringList names = change.group.split(GroupSeparator);
    KConfigGroup group = config.group(names.constFirst());
    for (const QString &name : names.mid(1)) {
        group = group.group(name);
    }
    return config.isImmutable() || group.isEntryImmutable(change.key);
}
}

QJsonObject History::undo(qint64 id, bool force)
{
    // (what is still waiting for its quiet time is an entry of its own, not a part of the undo)
    compare();

    const auto entry = std::find_if(m_entries.cbegin(), m_entries.cend(), [id](const Entry &candidate) {
        return candidate.id == id;
    });
    if (entry == m_entries.cend()) {
        return {{u"result"_s, u"unknown"_s}};
    }

    QStringList names;
    for (const Change &change : entry->changes) {
        if (!names.contains(change.file)) {
            names.append(change.file);
        }
    }
    names.sort();
    // nobody writes the files meanwhile (KConfig takes the same locks)
    std::vector<std::unique_ptr<QLockFile>> locks;
    QHash<QString, ConfigFile> files;
    const auto lockAndRead = [&] {
        files.clear();
        for (const QString &name : std::as_const(names)) {
            const QString path = pathOf(name);
            if (!QFileInfo(path).dir().exists() && !QDir().mkpath(QFileInfo(path).path())) {
                return false;
            }
            auto lock = std::make_unique<QLockFile>(ConfigFile::resolved(path) + u".lock"_s);
            if (!lock->tryLock(3000)) {
                return false;
            }
            locks.push_back(std::move(lock));
            ConfigFile file(path);
            if (!file.load()) {
                return false;
            }
            files.insert(name, file);
        }
        return true;
    };
    if (!lockAndRead()) {
        return {{u"result"_s, u"failed"_s}};
    }
    QHash<QString, std::shared_ptr<KConfig>> cascades;
    const bool standard = m_configFolder == QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    for (const QString &name : std::as_const(names)) {
        if (!name.startsWith(Policy::ThemeFolder)) {
            // (by its name alone KConfig finds the system's files too)
            cascades.insert(name, std::make_shared<KConfig>(standard ? name : pathOf(name), KConfig::CascadeConfig));
        }
    }

    QList<Change> todo;
    QJsonArray changed;
    int immutable = 0;
    int refused = 0;
    for (const Change &change : entry->changes) {
        const ConfigFile &file = *files.constFind(change.file);
        const Value now = file.value(change.group, change.key);
        if (Policy::isSame(change.file, change.group, now, change.before)) {
            continue;
        }
        if (change.tooLong || wasOnTrial(*entry, change)) {
            ++refused;
            continue;
        }
        const auto cascade = cascades.value(change.file);
        if (file.isImmutable(change.group, change.key) || (cascade && isLocked(*cascade, change))) {
            immutable += change.companion ? 0 : 1;
            continue;
        }
        if (!Policy::isSame(change.file, change.group, now, change.after)) {
            if (change.companion) {
                continue;
            }
            changed.append(QJsonObject{{u"file"_s, change.file}, {u"group"_s, change.group}, {u"key"_s, change.key}, {u"now"_s, toJson(now)}, {u"before"_s, toJson(change.before)}, {u"after"_s, toJson(change.after)}});
        }
        Change back = change;
        back.after = Policy::toPutBack(change.file, change.group, change.before, now);
        back.before = now;
        todo.append(back);
    }
    const bool shortcuts = std::any_of(todo.cbegin(), todo.cend(), [](const Change &back) {
        return back.file == "kglobalshortcutsrc"_L1;
    });
    if (shortcuts) {
        // Without the locks: the shortcuts are held by KWin, which writes them half a second after a change. Were it
        // waiting for a file of ours while we wait for its answer, the whole screen would stand still.
        locks.clear();
    }
    if (!force) {
        // (a key given meanwhile to another action would be taken from it: the user is asked first)
        QJsonArray taken;
        const std::optional<QList<Holder>> holders = shortcuts && m_holders ? m_holders(todo) : QList<Holder>();
        if (!holders) {
            return {{u"result"_s, u"failed"_s}}; // (whose keys they are is not known: none is taken without asking)
        }
        for (const Holder &holder : *holders) {
            taken.append(QJsonObject{{u"key"_s, holder.key}, {u"action"_s, holder.action}, {u"program"_s, holder.program}});
        }
        if (!changed.isEmpty() || !taken.isEmpty()) {
            return {{u"result"_s, u"changed"_s}, {u"changed"_s, changed}, {u"taken"_s, taken}};
        }
    }
    if (todo.isEmpty()) {
        return {{u"result"_s, immutable > 0 ? u"immutable"_s : refused > 0 ? u"failed"_s : u"nothing"_s}};
    }
    if (shortcuts && !m_before) {
        if (!lockAndRead()) {
            return {{u"result"_s, u"failed"_s}};
        }
    } else if (shortcuts) {
        if (!m_before(todo, force)) {
            return {{u"result"_s, u"failed"_s}};
        }
        if (!lockAndRead()) {
            return {{u"result"_s, u"partly"_s}}; // (the shortcuts went back, and KWin writes them by itself)
        }
        // (what somebody else wrote in that moment stays; the shortcuts are what we have just asked for)
        refused += todo.removeIf([&files](const Change &back) {
            return back.file != "kglobalshortcutsrc"_L1 && files.constFind(back.file)->value(back.group, back.key) != back.before;
        });
    }
    QStringList written;
    for (const Change &back : std::as_const(todo)) {
        files.find(back.file)->setValue(back.group, back.key, back.after);
        if (!written.contains(back.file)) {
            written.append(back.file);
        }
    }
    bool whole = true;
    for (const QString &name : std::as_const(written)) {
        if (!files.constFind(name)->save()) {
            whole = false;
            todo.removeIf([&name](const Change &back) {
                return back.file == name;
            });
        }
    }
    // the theme's own note of which one it is, a name and nothing else: Plasma compares it at the next login
    for (const Change &back : std::as_const(todo)) {
        if (back.file == "kdeglobals"_L1 && back.key == "LookAndFeelPackage"_L1 && back.after.present) {
            QFile note(pathOf(Policy::ThemeFolder + "package"_L1));
            if (note.exists() && note.open(QIODevice::ReadWrite) && note.readAll().trimmed() == back.before.raw.toUtf8()) {
                note.resize(0);
                note.seek(0);
                note.write(back.after.raw.toUtf8());
            }
        }
    }
    locks.clear();
    if (todo.isEmpty()) {
        // (the shortcuts did go back, even if their file could not be written: KWin has them)
        return {{u"result"_s, m_before && shortcuts ? u"partly"_s : u"failed"_s}};
    }
    if (m_after) {
        m_after(todo);
    }
    compareAs(id, false);
    const bool partly = !whole || immutable > 0 || refused > 0;
    return {{u"result"_s, partly ? u"partly"_s : u"done"_s}, {u"immutable"_s, immutable}};
}

void History::clear()
{
    m_entries.clear();
    QFile::remove(entriesFile(m_folder));
    Q_EMIT changed();
}
}

#include "moc_history.cpp"
