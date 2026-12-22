/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "configfile.h"

#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QStringDecoder>

using namespace Qt::StringLiterals;

namespace NgHistory
{
namespace
{
constexpr qint64 LargestFile = 4 * 1024 * 1024;

// bytes that are not UTF-8 become KConfig's own escape for them (\xNN), which reads back as the same bytes
QString decoded(const QByteArray &line)
{
    QStringDecoder decoder(QStringDecoder::Utf8, QStringDecoder::Flag::Stateless);
    const QString text = decoder.decode(line);
    if (!decoder.hasError()) {
        return text;
    }
    QString escaped;
    for (const char c : line) {
        if (uchar(c) < 0x80) {
            escaped += QLatin1Char(c);
        } else {
            escaped += u"\\x%1"_s.arg(uchar(c), 2, 16, '0'_L1);
        }
    }
    return escaped;
}

QString headerOf(const QString &group)
{
    if (group.isEmpty()) {
        return QString();
    }
    return u'[' + QString(group).replace(GroupSeparator, "]["_L1) + u']';
}
}

QString unescaped(const QString &raw)
{
    if (!raw.contains(u'\\')) {
        return raw;
    }
    QByteArray out;
    const QByteArray in = raw.toUtf8();
    for (qsizetype i = 0; i < in.size(); ++i) {
        if (in[i] != '\\' || i + 1 == in.size()) {
            out += in[i];
            continue;
        }
        const char c = in[++i];
        switch (c) {
        case 's':
            out += ' ';
            break;
        case 't':
            out += '\t';
            break;
        case 'n':
            out += '\n';
            break;
        case 'r':
            out += '\r';
            break;
        case '\\':
            out += '\\';
            break;
        case 'x': {
            bool ok = false;
            const int code = in.mid(i + 1, 2).toInt(&ok, 16);
            if (ok) {
                out += char(code);
                i += 2;
            }
            break;
        }
        default: // (";" and ",": a list's own escapes, taken off by whoever splits it)
            out += '\\';
            out += c;
        }
    }
    return QString::fromUtf8(out);
}

QStringList splitList(const QString &raw)
{
    const QString text = unescaped(raw);
    QStringList list;
    QString item;
    for (qsizetype i = 0; i < text.size(); ++i) {
        if (text[i] == u'\\' && i + 1 < text.size()) {
            item += text[++i];
        } else if (text[i] == u',') {
            list.append(item);
            item.clear();
        } else {
            item += text[i];
        }
    }
    list.append(item);
    return list;
}

QString joinList(const QStringList &list)
{
    QStringList items = list;
    for (QString &item : items) {
        item.replace(u'\\', "\\\\"_L1).replace(u',', "\\,"_L1);
    }
    return items.join(u',').replace(u'\\', "\\\\"_L1).replace(u'\t', "\\t"_L1).replace(u'\n', "\\n"_L1).replace(u'\r', "\\r"_L1);
}

ConfigFile::ConfigFile(const QString &path)
    : m_path(path)
{
}

QString ConfigFile::resolved(const QString &path)
{
    const QString canonical = QFileInfo(path).canonicalFilePath();
    return canonical.isEmpty() ? path : canonical;
}

ConfigFile::Line ConfigFile::parsed(const QString &text, const QString &group)
{
    Line line;
    line.text = text;
    line.group = group;
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty() || trimmed.startsWith(u'#')) {
        return line;
    }
    if (trimmed.startsWith(u'[')) {
        // [group][group in it], and [$i] at the end
        line.kind = Line::Header;
        QStringList names;
        qsizetype at = 0;
        while (at < trimmed.size() && trimmed[at] == u'[') {
            const qsizetype end = trimmed.indexOf(u']', at);
            if (end < 0) {
                break;
            }
            const QString name = trimmed.mid(at + 1, end - at - 1);
            // (a group can be called "$something" too, as the shortcuts' "$InverseAction": only $i is a mark)
            if (name == "$i"_L1 && end + 1 == trimmed.size()) {
                line.value.options = u"i"_s;
            } else {
                names.append(name);
            }
            at = end + 1;
        }
        line.group = names.join(GroupSeparator);
        return line;
    }
    line.kind = Line::Entry;
    const qsizetype equals = trimmed.indexOf(u'=');
    line.key = (equals < 0 ? trimmed : trimmed.left(equals)).trimmed();
    line.value.present = true;
    line.value.raw = equals < 0 ? QString() : trimmed.mid(equals + 1).trimmed();
    if (line.key.endsWith(u']')) {
        const qsizetype open = line.key.lastIndexOf("[$"_L1);
        if (open > 0) {
            line.value.options = line.key.mid(open + 2, line.key.size() - open - 3);
            line.key = line.key.left(open).trimmed();
        }
    }
    return line;
}

bool ConfigFile::load()
{
    m_lines.clear();
    m_immutableGroups.clear();
    m_immutable = false;
    QFile file(m_path);
    if (!file.exists()) {
        return true;
    }
    if (file.size() > LargestFile || !file.open(QIODevice::ReadOnly)) {
        return false;
    }
    const QByteArray data = file.readAll();
    if (file.error() != QFileDevice::NoError) {
        return false;
    }
    QString group;
    qsizetype start = 0;
    while (start < data.size()) {
        qsizetype end = data.indexOf('\n', start);
        if (end < 0) {
            end = data.size();
        }
        Line line = parsed(decoded(data.mid(start, end - start)), group);
        start = end + 1;
        if (line.kind == Line::Header) {
            if (line.value.options == "i"_L1) {
                if (line.group.isEmpty()) {
                    m_immutable = true; // ([$i] alone: the whole file)
                } else {
                    m_immutableGroups.append(line.group);
                }
            }
            group = line.group;
        }
        m_lines.append(line);
    }
    return true;
}

bool ConfigFile::save() const
{
    const QString target = resolved(m_path);
    const bool isNew = !QFile::exists(target);
    QSaveFile file(target);
    if (!file.open(QIODevice::WriteOnly)) {
        return false;
    }
    if (isNew) {
        file.setPermissions(QFile::ReadOwner | QFile::WriteOwner);
    }
    file.write(text());
    return file.commit();
}

QByteArray ConfigFile::text() const
{
    QByteArray text;
    for (const Line &line : m_lines) {
        text += line.text.toUtf8() + '\n';
    }
    return text;
}

Groups ConfigFile::groups() const
{
    Groups groups;
    for (const Line &line : m_lines) {
        if (line.kind == Line::Entry) {
            groups[line.group].insert(line.key, line.value); // (written twice: the last one counts)
        }
    }
    return groups;
}

Value ConfigFile::value(const QString &group, const QString &key) const
{
    Value found;
    for (const Line &line : m_lines) {
        if (line.kind == Line::Entry && line.group == group && line.key == key) {
            found = line.value;
        }
    }
    return found;
}

bool ConfigFile::isImmutable(const QString &group, const QString &key) const
{
    if (m_immutable || value(group, key).options.contains(u'i')) {
        return true;
    }
    // (a group's mark holds for the groups in it)
    for (const QString &immutable : m_immutableGroups) {
        if (group == immutable || group.startsWith(immutable + GroupSeparator)) {
            return true;
        }
    }
    return false;
}

void ConfigFile::setValue(const QString &group, const QString &key, const Value &value)
{
    Line entry;
    entry.kind = Line::Entry;
    entry.group = group;
    entry.key = key;
    entry.value = value;
    entry.text = key;
    if (!value.options.isEmpty()) {
        entry.text += "[$"_L1 + value.options + u']';
    }
    if (!value.deleted() || !value.raw.isEmpty()) {
        entry.text += u'=' + value.raw;
    }

    // in place of the last one that counts; the others go
    qsizetype last = -1;
    for (qsizetype i = m_lines.size() - 1; i >= 0; --i) {
        const Line &line = m_lines.at(i);
        if (line.kind != Line::Entry || line.group != group || line.key != key) {
            continue;
        }
        if (last < 0 && value.present) {
            last = i;
            m_lines[i] = entry;
        } else {
            m_lines.removeAt(i);
            --last;
        }
    }
    if (!value.present) {
        // a group left with nothing in it goes too, as KConfig does
        for (qsizetype i = m_lines.size() - 1; i >= 0; --i) {
            if (m_lines.at(i).kind != Line::Header || m_lines.at(i).group != group || !m_lines.at(i).value.options.isEmpty()) {
                continue;
            }
            qsizetype end = i + 1;
            while (end < m_lines.size() && m_lines.at(end).kind == Line::Other && m_lines.at(end).text.trimmed().isEmpty()) {
                ++end;
            }
            if (end == m_lines.size() || m_lines.at(end).kind == Line::Header) {
                m_lines.remove(i, end - i);
            }
        }
        return;
    }
    if (last >= 0) {
        return;
    }

    // new here: at the end of its group, or in a group of its own at the end of the file
    qsizetype at = -1;
    for (qsizetype i = 0; i < m_lines.size(); ++i) {
        if (m_lines.at(i).group == group && m_lines.at(i).kind != Line::Other) {
            at = i + 1;
        }
    }
    if (at < 0 && group.isEmpty()) {
        at = 0; // (keys with no group come before the first one)
    }
    if (at < 0) {
        if (!m_lines.isEmpty() && !m_lines.constLast().text.trimmed().isEmpty()) {
            m_lines.append(Line());
        }
        Line header;
        header.kind = Line::Header;
        header.group = group;
        header.text = headerOf(group);
        m_lines.append(header);
        at = m_lines.size();
    }
    m_lines.insert(at, entry);
}
}
