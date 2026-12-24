/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "entries.h"
#include "commands.h"
#include "configfile.h"
#include "parts.h"

#include <KConfig>
#include <KConfigGroup>
#include <KDesktopFile>
#include <KService>

#include <QCollator>
#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QLocale>
#include <QMap>
#include <QRegularExpression>
#include <QStandardPaths>

#include <algorithm>

using namespace Qt::StringLiterals;
using NgHistory::ConfigFile;
using NgHistory::Value;

namespace NgSession
{
namespace
{
const QString Main = u"Desktop Entry"_s;
const QString Hidden = u"Hidden"_s;
const QString Exec = u"Exec"_s;
// (what the command was before a wait was put in front of it, and how long that is)
const QString Kept = u"X-NG-Exec"_s;
const QString Wait = u"X-NG-Wait"_s;
// a copy of the system's file made only to turn it off
const QString OnlyOff = u"X-NG-Off"_s;

QString config()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
}

QString words(const char *en, const char *it)
{
    return QString::fromUtf8(QLocale().language() == QLocale::Italian ? it : en);
}

Value plain(const QString &text)
{
    return {.present = true, .options = {}, .raw = escaped(text)};
}

QStringList desktops()
{
    const QStringList now = qEnvironmentVariable("XDG_CURRENT_DESKTOP").split(u':', Qt::SkipEmptyParts);
    return now.isEmpty() ? QStringList{u"KDE"_s} : now;
}

QStringList listOf(const ConfigFile &file, const QString &key)
{
    return NgHistory::unescaped(file.value(Main, key).raw).split(u';', Qt::SkipEmptyParts);
}

QString textOf(const ConfigFile &file, const QString &key)
{
    return NgHistory::unescaped(file.value(Main, key).raw).trimmed();
}

bool yes(const ConfigFile &file, const QString &key)
{
    static const QStringList said{u"true"_s, u"1"_s, u"yes"_s, u"on"_s, u"t"_s, u"y"_s};
    return said.contains(textOf(file, key).toLower());
}

// (as Plasma's start condition: "file:group:key:what if it is not there")
bool conditionHolds(const QString &condition)
{
    const QStringList parts = condition.split(u':');
    if (parts.size() < 4 || parts.at(0).isEmpty() || parts.at(2).isEmpty()) {
        return true;
    }
    const KConfig file(parts.at(0), KConfig::NoGlobals);
    return file.group(parts.at(1)).readEntry(parts.at(2), parts.at(3).compare("true"_L1, Qt::CaseInsensitive) == 0);
}

// The app a program belongs to, if there is only one that starts it
class Apps
{
public:
    KService::Ptr of(const QString &id, const Program &program)
    {
        if (!program.flatpak.isEmpty()) {
            if (const KService::Ptr app = KService::serviceByStorageId(program.flatpak + ".desktop"_L1)) {
                return app;
            }
        }
        if (const KService::Ptr app = KService::serviceByStorageId(id + ".desktop"_L1)) {
            return app;
        }
        if (program.name.isEmpty() || !program.flatpak.isEmpty()) {
            return {};
        }
        if (m_byProgram.isEmpty()) {
            const KService::List all = KService::allServices();
            for (const KService::Ptr &service : all) {
                if (service->noDisplay() || !service->isApplication()) {
                    continue;
                }
                const Program its = programOf(service->exec());
                if (its.flatpak.isEmpty()) {
                    QString &one = m_byProgram[QFileInfo(its.name).fileName()];
                    // (several: it could be any of them)
                    one = one.isNull() ? service->storageId() : u""_s;
                }
            }
        }
        const QString found = m_byProgram.value(QFileInfo(program.name).fileName());
        return found.isEmpty() ? KService::Ptr() : KService::serviceByStorageId(found);
    }

private:
    QHash<QString, QString> m_byProgram;
};

QString iconName(const QString &icon, const KService::Ptr &app, bool script)
{
    if (!icon.isEmpty()) {
        return icon;
    }
    return app && !app->icon().isEmpty() ? app->icon() : script ? u"application-x-executable-script"_s : u"application-x-executable"_s;
}

// (Plasma tells the command what its launcher says: behind a wait it would be lost. systemd never tells it)
bool canWait(const QString &exec)
{
    return delayed(exec, 1).has_value() && (withSystemd() || !saysOfItself(exec));
}

Entry read(const QString &id, const QString &path, const QString &base, Apps &apps)
{
    Entry entry{.id = id, .path = path, .base = base, .name = {}, .line = {}, .icon = {}, .exec = {}, .app = {}, .flatpak = {}, .problem = {}, .detail = {}, .loss = {}};
    const QFileInfo info(path);
    ConfigFile file(path);
    if ((info.isSymLink() && !info.exists()) || !file.load()) {
        // (a link that leads nowhere, or a file that cannot be read)
        entry.name = id;
        entry.icon = u"application-x-executable"_s;
        entry.on = true;
        entry.problem = info.exists() ? u"nothing"_s : u"gone"_s;
        entry.detail = info.exists() ? QString() : info.symLinkTarget();
        entry.locked = true;
        return entry;
    }
    entry.on = !yes(file, Hidden);
    entry.locked = file.isImmutable(Main, Hidden);
    entry.exec = textOf(file, Exec);
    if (const QString before = textOf(file, Kept); !before.isEmpty()) {
        // (if somebody has written another command since, that one counts)
        const int seconds = textOf(file, Wait).toInt();
        if (seconds > 0 && delayed(before, seconds) == entry.exec) {
            entry.exec = before;
            entry.wait = seconds;
        }
    }
    const Program program = programOf(entry.exec);
    entry.flatpak = program.flatpak;
    entry.waits = entry.own() && !file.isImmutable(Main, Exec) && canWait(entry.exec);

    // whose it is
    const KService::Ptr app = apps.of(id, program);
    if (app) {
        entry.app = QFileInfo(app->storageId()).completeBaseName();
        entry.isApp = entry.app == id || sameAs(entry.exec, app->exec());
    }
    const KDesktopFile says(path);
    entry.script = yes(file, u"X-KDE-AutostartScript"_s) || (!app && program.name.startsWith(u'/') && program.name.endsWith(".sh"_L1));
    entry.icon = iconName(says.readIcon(), app, entry.script);
    entry.name = says.readName().trimmed();
    if (entry.name.isEmpty()) {
        entry.name = app ? app->name() : program.name.isEmpty() ? id : QFileInfo(program.name).fileName();
    }
    for (const QString &line : {says.readComment(), says.readGenericName(), entry.isApp ? app->comment() : QString(), entry.isApp ? app->genericName() : QString()}) {
        if (!line.trimmed().isEmpty() && line.trimmed().compare(entry.name, Qt::CaseInsensitive) != 0) {
            entry.line = line.trimmed();
            break;
        }
    }
    if (const Part *part = entry.own() ? nullptr : partOf(id)) {
        if (part->en) {
            entry.name = words(part->en, part->it);
        }
        entry.line = words(part->lineEn, part->lineIt);
        if (part->lossEn) {
            entry.loss = words(part->lossEn, part->lossIt);
        }
    }

    // whether it starts
    const QStringList only = listOf(file, u"OnlyShowIn"_s), never = listOf(file, u"NotShowIn"_s), here = desktops();
    const auto isHere = [&here](const QString &desktop) {
        return here.contains(desktop);
    };
    const QString tried = textOf(file, u"TryExec"_s);
    // (of a script told to "sh", the script is what matters)
    const QStringList parts = wordsOf(entry.exec);
    const bool toShell = QFileInfo(program.name).fileName() == "sh"_L1 && parts.value(1).startsWith(u'/');
    if (textOf(file, u"Type"_s) != "Application"_L1 || parts.isEmpty()) {
        entry.problem = u"nothing"_s;
    } else if ((!only.isEmpty() && std::ranges::none_of(only, isHere)) || std::ranges::any_of(never, isHere)) {
        entry.problem = u"elsewhere"_s;
        entry.detail = only.join(", "_L1);
    } else if (program.name.startsWith(u'/') && QFileInfo(program.name).isFile() && runs(program.name) == Runs::NotAllowed) {
        entry.problem = u"permission"_s;
        entry.detail = program.name;
    } else if (!isThere(program) || (toShell && !QFileInfo(parts.at(1)).isFile()) || (!tried.isEmpty() && !isThere({.name = tried, .flatpak = {}}))) {
        entry.problem = u"gone"_s;
        entry.detail = !program.flatpak.isEmpty() ? program.flatpak : toShell ? parts.at(1) : program.name;
    } else if (!conditionHolds(textOf(file, u"X-KDE-autostart-condition"_s))) {
        entry.problem = u"condition"_s;
    } else if (entry.own() && withSystemd() && yes(file, u"Terminal"_s)) {
        // (its generator pays no heed to it; Plasma, when it starts them itself, does)
        entry.problem = u"terminal"_s;
    }
    return entry;
}

// The system's file as it is when only turned off
QByteArray turnedOff(const QString &path, bool marked)
{
    ConfigFile file(path);
    if (!file.load()) {
        return {};
    }
    file.setValue(Main, Hidden, plain(u"true"_s));
    if (marked) {
        file.setValue(Main, OnlyOff, plain(u"true"_s));
    }
    return file.text();
}

QByteArray textAt(const QString &path)
{
    ConfigFile file(path);
    return file.load() ? file.text() : QByteArray();
}

// The user's file in place of a system's one that starts: does it do nothing but turn it off? Marked as such, or just
// that ("Hidden=true" alone is a usual way, and so is an empty file). A command of the user's whose program is not there
// now is still the user's
bool onlyTurnsOff(const Entry &users)
{
    ConfigFile file(users.path);
    if (users.on || users.problem == "nothing"_L1) {
        return users.problem == "nothing"_L1;
    }
    return (file.load() && yes(file, OnlyOff)) || textAt(users.path) == turnedOff(users.base, false);
}

// "seen": how the file was when it was read, as what is written comes from that
bool change(const QString &path, Shape after, Steps &done, const Shape *seen = nullptr)
{
    Step step{.path = path, .before = shapeOf(path), .after = {}};
    if (step.before.kind == Shape::Other || (seen && !step.before.same(*seen))) {
        return false;
    }
    if (step.before.kind == Shape::File && after.kind == Shape::File && after.permissions == Shape().permissions) {
        after.permissions = step.before.permissions;
    }
    if (!put(path, after)) {
        return false;
    }
    step.after = shapeOf(path);
    done.append(step);
    return true;
}

// "from": the file it is a copy of; who may not read that one may not read this one either
bool writeText(const QString &path, const QByteArray &text, Steps &done, const Shape *seen = nullptr, const QString &from = {})
{
    Shape shape;
    shape.kind = Shape::File;
    shape.bytes = text;
    if (const Shape its = from.isEmpty() ? Shape() : rightsOf(from); its.kind == Shape::Rights) {
        shape.permissions = (shape.permissions & its.permissions) | QFile::ReadOwner | QFile::WriteOwner;
    }
    return change(path, shape, done, seen);
}

QString freeName(const QString &wanted)
{
    const auto taken = [](const QString &id) {
        // (one with the name of a system's would hold in its place)
        return QFileInfo(folder() + u'/' + id + ".desktop"_L1).isSymLink()
            || !QStandardPaths::locate(QStandardPaths::GenericConfigLocation, "autostart/"_L1 + id + ".desktop"_L1).isEmpty();
    };
    QString id = wanted;
    for (int n = 2; taken(id); ++n) {
        id = wanted + u'-' + QString::number(n);
    }
    return id;
}

int filesIn(const QString &name)
{
    const QStringList files = QDir(config() + u'/' + name).entryList(QDir::Files);
    return int(std::ranges::count_if(files, [](const QString &file) {
        // (as Plasma: not the copies that editors leave)
        return !file.endsWith(u'~') && !file.endsWith(".bak"_L1);
    }));
}
}

QString folder()
{
    return config() + "/autostart"_L1;
}

bool withSystemd()
{
    return KConfig(u"startkderc"_s).group(u"General"_s).readEntry("systemdBoot", true) && QFileInfo::exists(u"/usr/lib/systemd/user/xdg-desktop-autostart.target"_s);
}

QStringList names()
{
    QStringList all;
    const QStringList folders = QStandardPaths::locateAll(QStandardPaths::GenericConfigLocation, u"autostart"_s, QStandardPaths::LocateDirectory);
    for (const QString &one : folders) {
        const QStringList files = QDir(one).entryList({u"*.desktop"_s}, QDir::Files);
        for (const QString &file : files) {
            all.append(file.chopped(8));
        }
    }
    return all;
}

QList<Entry> entries()
{
    QMap<QString, QString> own, base;
    const QStringList folders = QStandardPaths::locateAll(QStandardPaths::GenericConfigLocation, u"autostart"_s, QStandardPaths::LocateDirectory);
    for (const QString &one : folders) {
        const bool users = QDir(one) == QDir(folder());
        // (a link that leads nowhere is there too: it can be removed)
        const QStringList files = QDir(one).entryList({u"*.desktop"_s}, users ? QDir::Files | QDir::System : QDir::Files);
        for (const QString &file : files) {
            QMap<QString, QString> &to = users ? own : base;
            if (!to.contains(file.chopped(8))) {
                to.insert(file.chopped(8), one + u'/' + file);
            }
        }
    }

    Apps apps;
    QList<Entry> mine, others;
    for (auto it = own.cbegin(); it != own.cend(); ++it) {
        Entry entry = read(it.key(), it.value(), base.value(it.key()), apps);
        if (entry.own()) {
            mine.append(entry);
            continue;
        }
        Entry its = read(it.key(), entry.base, entry.base, apps);
        const bool starts = its.on && its.problem.isEmpty();
        if (onlyTurnsOff(entry)) {
            // (what it is, the system's file says: the user's may be old, or say nothing)
            its.path = entry.path;
            its.on = false;
            its.onlyOff = true;
            its.locked = entry.locked;
            entry = its;
        } else {
            entry.changed = textAt(entry.path) != textAt(entry.base);
        }
        if (starts || entry.problem.isEmpty()) {
            others.append(entry);
        }
    }
    for (auto it = base.cbegin(); it != base.cend(); ++it) {
        if (!own.contains(it.key()) && !idleHere(it.key())) {
            if (const Entry entry = read(it.key(), it.value(), it.value(), apps); entry.on && entry.problem.isEmpty()) {
                others.append(entry);
            }
        }
    }
    const bool systemd = withSystemd();
    others.removeIf([systemd](const Entry &entry) {
        ConfigFile file(entry.base);
        return systemd && file.load() && yes(file, u"X-systemd-skip"_s);
    });

    QCollator collator;
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    collator.setNumericMode(true);
    const auto byName = [&collator](const Entry &a, const Entry &b) {
        const int order = collator.compare(a.name, b.name);
        return order != 0 ? order < 0 : a.id < b.id;
    };
    std::ranges::stable_sort(mine, byName);
    std::ranges::stable_sort(others, byName);
    return mine + others;
}

Scripts scripts()
{
    return {.before = filesIn(u"plasma-workspace/env"_s), .after = filesIn(u"plasma-workspace/shutdown"_s), .old = filesIn(u"autostart-scripts"_s)};
}

bool turn(const Entry &entry, bool on, Steps &done)
{
    const QString users = folder() + u'/' + entry.id + ".desktop"_L1;
    if (!entry.own() && entry.path == entry.base) {
        // (the system's file stays: a copy that says "off" holds in its place)
        const QByteArray text = turnedOff(entry.base, true);
        const Shape none;
        return on || (!text.isEmpty() && writeText(users, text, done, &none, entry.base));
    }
    if (entry.onlyOff) {
        return !on || change(users, {}, done);
    }
    const QString to = writtenAt(entry.path);
    const Shape seen = shapeOf(to);
    ConfigFile file(entry.path);
    if (!file.load() || file.isImmutable(Main, Hidden)) {
        return false;
    }
    file.setValue(Main, Hidden, on ? Value() : plain(u"true"_s));
    return writeText(to, file.text(), done, &seen, seen.kind == Shape::Link ? entry.path : QString());
}

bool setWait(const Entry &entry, int seconds, Steps &done)
{
    const QString to = writtenAt(entry.path);
    const Shape seen = shapeOf(to);
    ConfigFile file(entry.path);
    if (!entry.own() || !file.load() || file.isImmutable(Main, Exec) || (seconds > 0 && !canWait(entry.exec))) {
        return false;
    }
    const Value before = entry.wait > 0 ? file.value(Main, Kept) : file.value(Main, Exec);
    if (seconds > 0) {
        const auto line = delayed(entry.exec, seconds);
        if (!line) {
            return false;
        }
        file.setValue(Main, Exec, plain(*line));
        file.setValue(Main, Kept, before);
        file.setValue(Main, Wait, plain(QString::number(seconds)));
    } else {
        file.setValue(Main, Exec, before);
        file.setValue(Main, Kept, {});
        file.setValue(Main, Wait, {});
    }
    return writeText(to, file.text(), done, &seen, seen.kind == Shape::Link ? entry.path : QString());
}

bool remove(const Entry &entry, Steps &done)
{
    // (of a link, the link: what it leads to is not ours)
    return entry.own() && change(entry.path, {}, done);
}

bool restore(const Entry &entry, Steps &done)
{
    return !entry.own() && entry.path != entry.base && change(entry.path, {}, done);
}

bool allow(const QString &script, Steps &done)
{
    const QString file = QFileInfo(script).canonicalFilePath();
    const Shape before = rightsOf(file);
    if (before.kind != Shape::Rights || !QFile::setPermissions(file, before.permissions | QFile::ExeOwner)) {
        return false;
    }
    done.append({.path = file, .before = before, .after = rightsOf(file)});
    return true;
}

bool addLauncher(const QString &launcher, QString &id, Steps &done)
{
    ConfigFile file(launcher);
    if (!file.load()) {
        return false;
    }
    file.setValue(Main, Hidden, {});
    id = freeName(QFileInfo(launcher).completeBaseName());
    return writeText(folder() + u'/' + id + ".desktop"_L1, file.text(), done, nullptr, launcher);
}

bool addCommand(const QString &name, const QString &exec, const QString &script, QString &id, Steps &done)
{
    static const QRegularExpression odd(u"[^A-Za-z0-9._-]+"_s), ends(u"^[._-]+|[._-]+$"_s);
    QString file = QString(name).replace(odd, u"-"_s).remove(ends).left(60);
    id = freeName(file.isEmpty() ? u"command"_s : file);
    QByteArray text = "[Desktop Entry]\nType=Application\nName=" + escaped(name).toUtf8() + "\nExec=" + escaped(exec).toUtf8() + "\nIcon=application-x-executable-script\n";
    if (!script.isEmpty() && exec == script) {
        // (so KDE's page puts it among the scripts; with more than a path it would show the wrong name)
        text += "X-KDE-AutostartScript=true\n";
    }
    return writeText(folder() + u'/' + id + ".desktop"_L1, text, done);
}

bool stands(const Step &step)
{
    return (step.after.kind == Shape::Rights ? rightsOf(step.path) : shapeOf(step.path)).same(step.after);
}

bool undo(const Steps &steps)
{
    if (!std::ranges::all_of(steps, stands)) {
        return false;
    }
    for (qsizetype i = steps.size() - 1; i >= 0; --i) {
        if (!put(steps.at(i).path, steps.at(i).before)) {
            // (none, rather than half of it)
            for (qsizetype back = i + 1; back < steps.size(); ++back) {
                put(steps.at(back).path, steps.at(back).after);
            }
            return false;
        }
    }
    return true;
}
}
