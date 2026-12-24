/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "units.h"

#include <algorithm>

using namespace Qt::StringLiterals;

namespace NgSession
{
namespace
{
QString unescaped(const QString &part)
{
    QByteArray bytes;
    const QByteArray text = part.toUtf8();
    for (qsizetype i = 0; i < text.size(); ++i) {
        bool hex = false;
        const int code = text.mid(i, 2) == "\\x" ? text.mid(i + 2, 2).toInt(&hex, 16) : 0;
        if (hex) {
            bytes += char(code);
            i += 3;
        } else {
            bytes += text.at(i);
        }
    }
    return QString::fromUtf8(bytes);
}
}

QStringList partsOf(const QString &unit)
{
    // (a "-" of the app's own name is written "\x2d", so what is between two of them is whole)
    QString name = unit.section(u'.', 0, -2).section(u'@', 0, 0);
    QStringList parts;
    const QStringList pieces = name.split(u'-');
    for (const QString &piece : pieces) {
        parts.append(unescaped(piece));
    }
    if (parts.value(0) == "app"_L1) {
        parts.removeFirst();
    }
    return parts;
}

QString autostartUnit(const QString &id)
{
    QString name;
    const QByteArray bytes = id.toUtf8();
    for (qsizetype i = 0; i < bytes.size(); ++i) {
        const char c = bytes.at(i);
        const bool plain = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == ':' || (c == '.' && i > 0);
        name += plain ? QString(QLatin1Char(c)) : "\\x"_L1 + QString::number(uchar(c), 16).rightJustified(2, u'0');
    }
    return "app-"_L1 + name + "@autostart.service"_L1;
}

bool isOpen(const QList<Unit> &units, const QStringList &ids)
{
    return std::ranges::any_of(units, [&ids](const Unit &unit) {
        if (unit.state != "active"_L1 || !unit.name.startsWith("app-"_L1)) {
            return false;
        }
        const QStringList parts = partsOf(unit.name);
        return std::ranges::any_of(ids, [&parts](const QString &id) {
            return !id.isEmpty() && parts.contains(id);
        });
    });
}

bool isRunning(const QList<Unit> &units, const QString &id)
{
    return units.contains(Unit{autostartUnit(id), u"active"_s});
}

bool hasFailed(const QList<Unit> &units, const QString &id)
{
    return units.contains(Unit{autostartUnit(id), u"failed"_s});
}
}
