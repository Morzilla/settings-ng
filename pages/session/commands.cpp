/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "commands.h"

#include <KShell>

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace NgSession
{
namespace
{
bool isPlaceForFiles(const QString &word)
{
    return word.size() == 2 && word.startsWith(u'%') && word.at(1) != u'%';
}

QString codesGone(QString word)
{
    static const QRegularExpression code(u"%([^%])"_s);
    // ("%%" is a "%")
    return word.replace("%%"_L1, "\u0001"_L1).remove(code).replace(u'\u0001', u'%');
}

// for sh, inside double quotes: single ones
QString forShell(const QString &word)
{
    static const QRegularExpression plain(u"^[A-Za-z0-9_./:=,@+-]+$"_s);
    return plain.match(word).hasMatch() ? word : u'\'' + word + u'\'';
}

// what a line starts, for two of them to be compared: the program with its folder, and what is said to it
struct Said {
    QStringList words;
    QString command; // (of an app from Flatpak, if it is not left to the app)
};
Said saidIn(const QString &exec)
{
    Said said;
    const QStringList all = wordsOf(exec);
    for (const QString &word : all) {
        if (!isPlaceForFiles(word)) {
            said.words.append(codesGone(word));
        }
    }
    if (said.words.isEmpty()) {
        return said;
    }
    if (const QString app = programOf(exec).flatpak; !app.isEmpty()) {
        QStringList rest;
        bool after = false;
        for (const QString &word : std::as_const(said.words)) {
            if (after && word != "--"_L1 && !word.startsWith("@@"_L1)) {
                rest.append(word);
            } else if (word.startsWith("--command="_L1)) {
                said.command = word.section(u'=', 1);
            }
            after = after || word.section(u'/', 0, 0) == app;
        }
        said.words = QStringList{u"flatpak"_s, app} + rest;
        return said;
    }
    QString &program = said.words.first();
    if (!program.contains(u'/')) {
        if (const QString found = QStandardPaths::findExecutable(program); !found.isEmpty()) {
            program = found;
        }
    }
    // (/bin is /usr/bin; the program itself may be a link, and what it does may hang on its name)
    if (const QFileInfo info(program); program.startsWith(u'/') && info.exists()) {
        program = info.canonicalPath() + u'/' + info.fileName();
    }
    return said;
}

// The first word that the shell would look for as a program. Empty: it is a word of its own, or not for us to say
QString firstProgram(const QString &text)
{
    static const QStringList its{u"cd"_s, u"echo"_s, u"printf"_s, u"test"_s, u"["_s, u"[["_s, u"exec"_s, u"eval"_s, u"export"_s, u"set"_s, u"unset"_s, u"read"_s, u"umask"_s, u"ulimit"_s,
                                 u"trap"_s, u"wait"_s, u"command"_s, u"type"_s, u"source"_s, u"."_s, u":"_s, u"exit"_s, u"alias"_s, u"if"_s, u"while"_s, u"until"_s, u"for"_s, u"case"_s, u"!"_s, u"{"_s,
                                 u"kill"_s, u"true"_s, u"false"_s, u"shift"_s, u"times"_s, u"bg"_s, u"fg"_s, u"jobs"_s, u"function"_s, u"let"_s, u"select"_s, u"time"_s};
    static const QRegularExpression sets(u"^[A-Za-z_][A-Za-z0-9_]*="_s), odd(u"[*?\\[\\]{}~!#$`]"_s);
    qsizetype end = 0;
    QChar quote;
    for (; end < text.size(); ++end) {
        const QChar c = text.at(end);
        if (!quote.isNull()) {
            quote = c == quote ? QChar() : quote;
        } else if (c == u'"' || c == u'\'') {
            quote = c;
        } else if (c == u'\\') {
            ++end;
        } else if (u"|&;<>()\n"_s.contains(c)) {
            break;
        }
    }
    KShell::Errors error = KShell::NoError;
    const QStringList words = KShell::splitArgs(text.left(end), KShell::TildeExpand, &error);
    for (const QString &word : words) {
        if (!sets.match(word).hasMatch()) {
            return its.contains(word) || word.contains(odd) ? QString() : word;
        }
    }
    return {};
}

bool hasFiles(const QString &folder)
{
    return !QDir(folder).entryList(QDir::Files).isEmpty();
}
}

QStringList wordsOf(const QString &exec)
{
    QStringList words;
    QString word;
    bool inWord = false;
    QChar quote;
    for (qsizetype i = 0; i < exec.size(); ++i) {
        const QChar c = exec.at(i);
        if (!quote.isNull()) {
            if (c == quote) {
                quote = {};
            } else if (c == u'\\' && quote == u'"' && i + 1 < exec.size()) {
                word += exec.at(++i);
            } else {
                word += c;
            }
        } else if (c == u'"' || c == u'\'') {
            quote = c;
            inWord = true;
        } else if (c == u'\\' && i + 1 < exec.size()) {
            word += exec.at(++i);
            inWord = true;
        } else if (c.isSpace()) {
            if (inWord) {
                words.append(word);
            }
            word.clear();
            inWord = false;
        } else {
            word += c;
            inWord = true;
        }
    }
    if (inWord) {
        words.append(word);
    }
    return words;
}

std::optional<QString> quoted(const QString &word)
{
    static const QRegularExpression plain(u"^[A-Za-z0-9_./:=,@+-]+$"_s);
    if (word.contains(u'$') || word.contains(u'`') || word.contains(u'\n')) {
        return std::nullopt;
    }
    QString text = word;
    text.replace(u'%', "%%"_L1);
    if (plain.match(word).hasMatch()) {
        return text;
    }
    text.replace(u'\\', "\\\\"_L1).replace(u'"', "\\\""_L1);
    return u'"' + text + u'"';
}

QString shown(const QString &exec)
{
    static const QRegularExpression places(u"(^|\\s)%[a-zA-Z](?=\\s|$)"_s);
    return QString(exec).remove(places).replace("%%"_L1, "%"_L1).trimmed();
}

Program programOf(const QString &exec)
{
    QStringList words = wordsOf(exec);
    // ("env VAR=value program")
    if (!words.isEmpty() && QFileInfo(words.constFirst()).fileName() == "env"_L1) {
        qsizetype at = 1;
        static const QStringList withName{u"-u"_s, u"--unset"_s, u"-C"_s, u"--chdir"_s};
        while (at < words.size() && (words.at(at).contains(u'=') || words.at(at).startsWith(u'-'))) {
            // (of these, the word after is theirs)
            at += withName.contains(words.at(at)) ? 2 : 1;
        }
        if (at < words.size()) {
            words = words.mid(at);
        }
    }
    if (words.isEmpty()) {
        return {};
    }
    Program program{.name = codesGone(words.constFirst()), .flatpak = {}};
    if (QFileInfo(program.name).fileName() == "flatpak"_L1) {
        const qsizetype run = words.indexOf(u"run"_s);
        for (qsizetype i = run + 1; run > 0 && i < words.size(); ++i) {
            if (!words.at(i).startsWith(u'-') && !words.at(i).startsWith(u'%')) {
                // ("org.app//branch")
                program.flatpak = words.at(i).section(u'/', 0, 0);
                break;
            }
        }
    }
    return program;
}

bool sameAs(const QString &exec, const QString &launcher)
{
    const Said one = saidIn(exec), other = saidIn(launcher);
    return !one.words.isEmpty() && one.words == other.words && (one.command.isEmpty() || one.command == other.command);
}

bool isThere(const Program &program)
{
    if (program.name.isEmpty()) {
        return false;
    }
    // (systemd knows nothing of "~", and has no folder to start a relative path from)
    const bool path = program.name.contains(u'/');
    if (path ? !program.name.startsWith(u'/') || !QFileInfo(program.name).isFile() : QStandardPaths::findExecutable(program.name).isEmpty()) {
        return false;
    }
    if (program.flatpak.isEmpty()) {
        return true;
    }
    // (Flatpak may keep apps in folders of one's own: there it is not for us to say)
    return hasFiles(u"/etc/flatpak/installations.d"_s) || QFileInfo::exists("/var/lib/flatpak/app/"_L1 + program.flatpak)
        || QFileInfo::exists(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/flatpak/app/"_L1 + program.flatpak);
}

Runs runs(const QString &path)
{
    const QFileInfo info(path);
    QFile file(path);
    if (!info.isFile()) {
        return Runs::No;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        return info.isExecutable() ? Runs::Yes : Runs::No;
    }
    const QByteArray start = file.read(512);
    const bool says = start.startsWith("#!") || start.startsWith("\x7f" "ELF");
    if (says) {
        return info.isExecutable() ? Runs::Yes : Runs::NotAllowed;
    }
    const bool text = !start.isEmpty() && !start.contains('\0');
    if (text && (info.isExecutable() || info.suffix() == "sh"_L1)) {
        return Runs::WithShell;
    }
    return info.isExecutable() && !start.isEmpty() ? Runs::Yes : Runs::No;
}

bool saysOfItself(const QString &exec)
{
    static const QRegularExpression code(u"%[cik]"_s);
    return QString(exec).remove("%%"_L1).contains(code);
}

std::optional<QString> delayed(const QString &exec, int seconds)
{
    const QStringList words = wordsOf(exec);
    QStringList inner;
    for (const QString &word : words) {
        if (isPlaceForFiles(word)) {
            continue;
        }
        const QString text = codesGone(word);
        if (text.contains(u'\'') || text.contains(u'"') || text.contains(u'\\')) {
            return std::nullopt;
        }
        inner.append(forShell(text));
    }
    if (inner.isEmpty()) {
        return std::nullopt;
    }
    const auto line = quoted("sleep %1; exec %2"_L1.arg(QString::number(seconds), inner.join(u' ')));
    return line ? std::optional("sh -c "_L1 + *line) : std::nullopt;
}

Typed fromTyped(const QString &command)
{
    Typed typed;
    QString text = command.trimmed();
    // (one starts it so in a terminal, to have it back: here it does not matter)
    static const QRegularExpression behind(u"(?<![\\\\&])(\\\\\\\\)*&$"_s); // (not "\&": that is a letter of the command)
    if (behind.match(text).hasMatch()) {
        text = text.chopped(1).trimmed();
    }
    if (text.isEmpty()) {
        typed.problem = u"empty"_s;
        return typed;
    }
    static const QRegularExpression home(u"\\$HOME(?![A-Za-z0-9_])|\\$\\{HOME\\}"_s);
    text.replace(home, QDir::homePath());

    KShell::Errors error = KShell::NoError;
    QStringList words = KShell::splitArgs(text, KShell::TildeExpand | KShell::AbortOnMeta, &error);
    if (error == KShell::BadQuoting) {
        typed.problem = u"quotes"_s;
        return typed;
    }
    if (error == KShell::FoundMeta) {
        // more than one command, or something only a shell understands
        typed.program = u"sh"_s;
        typed.shell = true;
        if (const QString first = firstProgram(text); first.contains(u'/')) {
            // (it starts in one's own folder)
            const QString file = QDir::home().absoluteFilePath(first);
            const QFileInfo info(file);
            if (!info.isFile() || runs(file) == Runs::No) {
                typed.program = first;
                typed.problem = info.isFile() ? u"not"_s : u"missing"_s;
                return typed;
            }
            if (!info.isExecutable()) {
                typed.problem = u"permission"_s;
                typed.file = file;
            }
        } else if (!first.isEmpty() && QStandardPaths::findExecutable(first).isEmpty()) {
            typed.program = first;
            typed.problem = u"missing"_s;
            return typed;
        }
        const auto line = quoted(text);
        if (!line) {
            typed.problem = u"dollar"_s;
            return typed;
        }
        typed.exec = "sh -c "_L1 + *line;
        return typed;
    }
    if (words.isEmpty() || words.constFirst().isEmpty()) {
        typed.problem = u"empty"_s;
        return typed;
    }

    QString &program = words.first();
    typed.program = program;
    if (program.contains(u'/')) {
        if (!program.startsWith(u'/') || !QFileInfo(program).isFile()) {
            typed.problem = u"missing"_s;
            return typed;
        }
        const Runs does = runs(program);
        if (does == Runs::No) {
            typed.problem = u"not"_s;
            return typed;
        }
        if (does == Runs::NotAllowed) {
            typed.problem = u"permission"_s;
        }
        typed.file = program;
        if (does == Runs::WithShell) {
            words.prepend(u"sh"_s);
        }
    } else if (QStandardPaths::findExecutable(program).isEmpty()) {
        typed.problem = u"missing"_s;
        return typed;
    }

    QStringList line;
    for (const QString &word : std::as_const(words)) {
        const auto one = quoted(word);
        if (!one) {
            typed.problem = u"dollar"_s;
            return typed;
        }
        line.append(*one);
    }
    typed.exec = line.join(u' ');
    return typed;
}

QString escaped(const QString &text)
{
    QString raw = text;
    raw.replace(u'\\', "\\\\"_L1).replace(u'\n', "\\n"_L1).replace(u'\t', "\\t"_L1).replace(u'\r', "\\r"_L1);
    if (raw.startsWith(u' ')) {
        raw.replace(0, 1, "\\s"_L1);
    }
    return raw;
}
}
