/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "shapes.h"

#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QTemporaryFile>

#include <algorithm>
#include <cstdio>
#include <sys/stat.h>
#include <unistd.h>

using namespace Qt::StringLiterals;

namespace NgSession
{
bool Shape::same(const Shape &other) const
{
    return kind == other.kind && (kind != File || (bytes == other.bytes && permissions == other.permissions)) && (kind != Link || target == other.target)
        && (kind != Rights || (permissions == other.permissions && device == other.device && inode == other.inode));
}

namespace
{
QFile::Permissions permissionsOf(const QFileInfo &info)
{
    // (what "user" may do is worked out by Qt for who runs the program: not a part of the file)
    return info.permissions() & ~(QFile::ReadUser | QFile::WriteUser | QFile::ExeUser);
}
}

Shape rightsOf(const QString &path)
{
    Shape shape;
    struct stat its;
    if (const QFileInfo info(path); info.isFile() && ::stat(QFile::encodeName(path).constData(), &its) == 0) {
        shape.device = its.st_dev;
        shape.inode = its.st_ino;
        shape.kind = Shape::Rights;
        shape.permissions = permissionsOf(info);
    }
    return shape;
}

Shape shapeOf(const QString &path)
{
    constexpr qint64 Largest = 1024 * 1024; // (a launcher is a page of text)
    Shape shape;
    const QFileInfo info(path);
    if (info.isSymLink()) {
        shape.kind = Shape::Link;
        shape.target = info.readSymLink(); // (as written, not made absolute)
        return shape;
    }
    if (!info.exists()) {
        return shape;
    }
    QFile file(path);
    if (!info.isFile() || info.size() > Largest || !file.open(QIODevice::ReadOnly)) {
        shape.kind = Shape::Other;
        return shape;
    }
    shape.kind = Shape::File;
    shape.bytes = file.readAll();
    shape.permissions = permissionsOf(info);
    shape.modified = info.lastModified();
    return shape;
}

bool put(const QString &path, const Shape &shape)
{
    const QFileInfo info(path);
    if (shape.kind == Shape::Rights) {
        return info.isFile() && QFile::setPermissions(path, shape.permissions);
    }
    if (shape.kind == Shape::Other || (info.exists() && !info.isSymLink() && (!info.isFile() || !info.isWritable()))) {
        return false;
    }
    if (shape.kind == Shape::None) {
        return (!info.exists() && !info.isSymLink()) || QFile::remove(path);
    }
    if (!QDir().mkpath(info.path())) {
        return false;
    }
    QTemporaryFile beside(info.path() + "/.ng-session-XXXXXX"_L1);
    if (!beside.open()) {
        return false;
    }
    const QByteArray name = QFile::encodeName(beside.fileName());
    if (shape.kind == Shape::Link) {
        beside.close();
        // (its name is free from here on, and nobody else would take it)
        if (::unlink(name.constData()) != 0 || ::symlink(QFile::encodeName(shape.target).constData(), name.constData()) != 0) {
            return false;
        }
    } else {
        if (beside.write(shape.bytes) != shape.bytes.size() || !beside.flush() || ::fsync(beside.handle()) != 0 || !beside.setPermissions(shape.permissions)) {
            return false;
        }
        if (shape.modified.isValid()) {
            beside.setFileTime(shape.modified, QFileDevice::FileModificationTime);
        }
        beside.close();
    }
    if (::rename(name.constData(), QFile::encodeName(path).constData()) != 0) {
        ::unlink(name.constData());
        return false;
    }
    beside.setAutoRemove(false);
    return true;
}

QString writtenAt(const QString &path)
{
    if (!QFileInfo(path).isSymLink()) {
        return path;
    }
    const QString file = QFileInfo(path).canonicalFilePath();
    if (file.isEmpty() || !QFileInfo(file).isWritable()) {
        return path;
    }
    const QStringList launchers = QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation);
    const auto isLauncher = [&launchers](const QString &one) {
        // (its folder, and not where it leads if it is a link itself)
        const QString place = QFileInfo(QFileInfo(one).absolutePath()).canonicalFilePath() + u'/';
        return std::ranges::any_of(launchers, [&place](const QString &folder) {
            const QString its = QFileInfo(folder).canonicalFilePath();
            return !its.isEmpty() && place.startsWith(its + u'/');
        });
    };
    // (a launcher may be a link too: each step counts)
    QString step = path;
    for (int n = 0; n < 40 && QFileInfo(step).isSymLink(); ++n) {
        step = QDir(QFileInfo(QFileInfo(step).absolutePath()).canonicalFilePath()).absoluteFilePath(QFileInfo(step).readSymLink());
        if (isLauncher(step)) {
            return path;
        }
    }
    return isLauncher(file) ? path : file;
}
}
