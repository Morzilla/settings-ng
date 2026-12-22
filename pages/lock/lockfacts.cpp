/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "lockfacts.h"
#include "themes.h"

#include <KConfigGroup>
#include <KPluginMetaData>

#include <QColor>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QUrl>

using namespace Qt::StringLiterals;

namespace LockFacts
{
QVariantMap picture(const KConfig &config)
{
    const KConfigGroup greeter = config.group(u"Greeter"_s);
    const KConfigGroup look = greeter.group(u"LnF"_s).group(u"General"_s);
    QVariantMap map{{u"clock"_s, look.readEntry("alwaysShowClock", true)}};
    const auto as = [&map](const QString &kind, const QString &name) {
        map.insert(u"kind"_s, kind);
        map.insert(u"name"_s, name);
        return map;
    };

    const QString plugin = greeter.readEntry("WallpaperPlugin", u"org.kde.image"_s);
    const QString data = QStandardPaths::locate(QStandardPaths::GenericDataLocation, u"plasma/wallpapers/"_s + plugin + u"/metadata.json"_s);
    if (plugin.isEmpty() || data.isEmpty()) {
        return as(u"missing"_s, plugin);
    }
    const QString pluginName = KPluginMetaData::fromJsonFile(data).name();
    const KConfigGroup own = greeter.group(u"Wallpaper"_s).group(plugin).group(u"General"_s);
    if (plugin == "org.kde.color"_L1) {
        const QColor colour = own.readEntry("Color", QColor(0x1d, 0x99, 0xf3));
        map.insert(u"colour"_s, colour);
        return as(u"colour"_s, colour.name());
    }
    if (plugin == "org.kde.slideshow"_L1) {
        return as(u"slides"_s, pluginName);
    }
    if (plugin != "org.kde.image"_L1) {
        return as(u"other"_s, pluginName.isEmpty() ? plugin : pluginName);
    }

    QString path = own.readEntry("Image", QString());
    if (path.startsWith("file:"_L1)) {
        path = QUrl(path).toLocalFile();
    } else if (const qsizetype hash = path.indexOf(u'#'); hash > 0 && !QFileInfo::exists(path)) {
        path.truncate(hash); // (which of a wallpaper's pictures: "#dark")
    }
    if (path.isEmpty()) {
        path = NgThemes::theme(NgThemes::currentTheme()).parts.value(u"wallpaper"_s, u"Next"_s); // (nothing chosen: the theme's)
    }
    if (!path.contains(u'/')) {
        const QString found = QStandardPaths::locate(QStandardPaths::GenericDataLocation, u"wallpapers/"_s + path, QStandardPaths::LocateDirectory);
        path = found.isEmpty() ? path : found;
    }
    const QFileInfo info(path);
    QString name = info.completeBaseName();
    if (info.isDir()) {
        const QString title = KPluginMetaData::fromJsonFile(path + u"/metadata.json"_s).name();
        name = title.isEmpty() ? QDir(path).dirName() : title;
        path = NgThemes::pictureIn(path, NgThemes::isDark(NgThemes::coloursOf(NgThemes::current().value(u"colours"_s))));
    }
    if (path.isEmpty() || !QFileInfo::exists(path)) {
        return as(u"gone"_s, name);
    }
    map.insert(u"picture"_s, QUrl::fromLocalFile(path));
    return as(u"picture"_s, name);
}

QVariantMap keys(const QList<QKeySequence> &sequences)
{
    QVariantList ways;
    bool special = false;
    for (const QKeySequence &sequence : sequences) {
        QStringList caps;
        for (int i = 0; i < sequence.count(); ++i) {
            const Qt::KeyboardModifiers modifiers = sequence[i].keyboardModifiers();
            const Qt::Key key = sequence[i].key();
            if (key == Qt::Key_ScreenSaver && modifiers == Qt::NoModifier) {
                special = true;
                continue;
            }
            for (const auto &[modifier, name] : {std::pair(Qt::MetaModifier, u"Meta"_s), std::pair(Qt::ControlModifier, u"Ctrl"_s), std::pair(Qt::AltModifier, u"Alt"_s),
                                                 std::pair(Qt::ShiftModifier, QLocale().language() == QLocale::Italian ? u"Maiusc"_s : u"Shift"_s)}) {
                if (modifiers & modifier) {
                    caps.append(name);
                }
            }
            if (key != Qt::Key_unknown && key != Qt::Key(0) && key != Qt::Key_Meta && key != Qt::Key_Control && key != Qt::Key_Alt && key != Qt::Key_Shift) {
                caps.append(QKeySequence(key).toString(QKeySequence::NativeText));
            }
        }
        if (!caps.isEmpty() && !ways.contains(QVariant(caps))) {
            ways.append(QVariant(caps));
        }
    }
    return {{u"ways"_s, ways}, {u"special"_s, special}};
}

bool entersAlone(const QString &user, const QString &root)
{
    const QString manager = QFileInfo(QFileInfo(root + u"/etc/systemd/system/display-manager.service"_s).symLinkTarget()).completeBaseName();
    if (user.isEmpty() || (manager != "sddm"_L1 && manager != "plasmalogin"_L1)) {
        return false;
    }
    // (in the order in which they are read: the last one wins)
    QStringList files;
    const auto folder = [&files](const QString &path) {
        const auto found = QDir(path).entryInfoList(QDir::Files, QDir::Name);
        for (const QFileInfo &file : found) {
            files.append(file.filePath());
        }
    };
    files.append(root + u"/usr/lib/"_s + manager + u"/defaults.conf"_s);
    folder(root + u"/usr/lib/"_s + manager + u'/' + manager + u".conf.d"_s);
    folder(root + u"/etc/"_s + manager + u".conf.d"_s);
    files.append(root + u"/etc/"_s + manager + u".conf"_s);
    QString who;
    for (const QString &file : std::as_const(files)) {
        const QFileInfo info(file);
        if (!info.exists()) {
            continue;
        }
        if (!info.isReadable()) {
            return false;
        }
        const KConfig config(file, KConfig::SimpleConfig);
        who = config.group(u"Autologin"_s).readEntry("User", who);
    }
    return who == user;
}
}
