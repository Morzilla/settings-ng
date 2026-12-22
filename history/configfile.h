/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QList>
#include <QMap>
#include <QString>
#include <QStringList>

// One of KDE's configuration files as it is written, line by line. Read and written here, and not through KConfig,
// because an undo must put back exactly what was there: KConfig hides the marks of a key ([$d] deleted over a value of
// the system's, [$e] with variables in it), and drops [$d] when it knows no value of the system's to hide.
namespace NgHistory
{
// a key as it stands in a file
struct Value {
    bool present = false;
    QString options; // the letters of "[$...]": d deleted, e expanded, i immutable
    QString raw; // as written, KConfig's escapes included

    bool deleted() const
    {
        return present && options.contains(QLatin1Char('d'));
    }
    bool operator==(const Value &other) const = default;
};

// the text of a value, without KConfig's escapes
QString unescaped(const QString &raw);
// a value that is a list, by its commas
QStringList splitList(const QString &raw);
QString joinList(const QStringList &list);

using Keys = QMap<QString, Value>;
// groups by name; the name of a group within a group is joined with GroupSeparator, as KConfig does
using Groups = QMap<QString, Keys>;
constexpr QChar GroupSeparator{0x1d};

class ConfigFile
{
public:
    explicit ConfigFile(const QString &path);

    // false when the file is there but cannot be read; a file that is not there is empty
    bool load();
    // written beside and renamed over, through a link to the file it leads to; its permissions stay
    bool save() const;
    // the whole file, as save() would write it
    QByteArray text() const;

    Groups groups() const;
    Value value(const QString &group, const QString &key) const;
    void setValue(const QString &group, const QString &key, const Value &value);
    // the key, its group or the whole file is marked [$i] here
    bool isImmutable(const QString &group, const QString &key) const;

    // the file itself, at the end of the links
    static QString resolved(const QString &path);

private:
    struct Line {
        enum Kind {
            Other, // empty, a comment
            Header,
            Entry,
        };
        Kind kind = Other;
        QString text;
        QString group; // the group it belongs to (or opens)
        QString key; // with its language, if any: "Name[it]"
        Value value;
    };
    static Line parsed(const QString &text, const QString &group);

    QString m_path;
    QList<Line> m_lines;
    QStringList m_immutableGroups;
    bool m_immutable = false;
};
}
