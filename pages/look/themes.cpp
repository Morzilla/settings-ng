/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "themes.h"

#include <KConfig>
#include <KConfigGroup>
#include <KPluginMetaData>
#include <KSharedConfig>

#include <QCollator>
#include <QColor>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QTimer>

#include <algorithm>
#include <chrono>
#include <memory>

using namespace Qt::StringLiterals;

namespace NgThemes
{
namespace
{
const QString Folder = u"plasma/look-and-feel"_s;

KConfigGroup globals(const QString &group)
{
    return KSharedConfig::openConfig(u"kdeglobals"_s)->group(group);
}

Theme read(const QString &folder)
{
    const KPluginMetaData data = KPluginMetaData::fromJsonFile(folder + u"/metadata.json"_s);
    Theme theme;
    if (!data.isValid() || data.pluginId() != QFileInfo(folder).fileName()) {
        return theme;
    }
    theme.id = data.pluginId();
    theme.name = data.name().isEmpty() ? theme.id : data.name();
    for (const QString &name : {u"preview.png"_s, u"preview.jpg"_s, u"preview.webp"_s}) {
        const QString file = folder + u"/contents/previews/"_s + name;
        if (QFileInfo(file).size() > 0) {
            theme.preview = file;
            break;
        }
    }
    const QString defaults = folder + u"/contents/defaults"_s;
    if (!QFileInfo(defaults).isFile()) {
        return theme;
    }
    const KConfig config(defaults, KConfig::SimpleConfig);
    const auto add = [&theme, &config](const QString &part, const QString &file, const QString &group, const QString &key) {
        const QString value = file.isEmpty() ? config.group(group).readEntry(key, QString()) : config.group(file).group(group).readEntry(key, QString());
        if (!value.isEmpty()) {
            theme.parts.insert(part, value);
        }
    };
    add(u"colours"_s, u"kdeglobals"_s, u"General"_s, u"ColorScheme"_s);
    add(u"style"_s, u"kdeglobals"_s, u"KDE"_s, u"widgetStyle"_s);
    add(u"icons"_s, u"kdeglobals"_s, u"Icons"_s, u"Theme"_s);
    add(u"fonts"_s, u"kdeglobals"_s, u"General"_s, u"font"_s);
    add(u"pointer"_s, u"kcminputrc"_s, u"Mouse"_s, u"cursorTheme"_s);
    add(u"panel"_s, u"plasmarc"_s, u"Theme"_s, u"name"_s);
    add(u"start"_s, u"ksplashrc"_s, u"KSplash"_s, u"Theme"_s);
    add(u"wallpaper"_s, QString(), u"Wallpaper"_s, u"Image"_s);
    const KConfigGroup frames = config.group(u"kwinrc"_s).group(u"org.kde.kdecoration2"_s);
    if (const QString library = frames.readEntry("library", QString()); !library.isEmpty()) {
        theme.parts.insert(u"frames"_s, library + u'/' + frames.readEntry("theme", QString()));
    }
    if (!theme.parts.contains(u"start"_s) && !theme.parts.isEmpty() && QFileInfo::exists(folder + u"/contents/splash/Splash.qml"_s)) {
        theme.parts.insert(u"start"_s, theme.id);
    }
    theme.layout = !theme.parts.isEmpty() && !QDir(folder + u"/contents/layouts"_s).entryList({u"*.js"_s}, QDir::Files).isEmpty();
    theme.dark = isDark(coloursOf(theme.parts.value(u"colours"_s)));
    return theme;
}

// two sisters have the same name but for the word that says light or dark (with its sign before, or that would be left)
QString family(const QString &id)
{
    QString name = id;
    for (const auto &word : {".light"_L1, ".dark"_L1, "-light"_L1, "-dark"_L1, "_light"_L1, "_dark"_L1, "light"_L1, "dark"_L1}) {
        name.remove(word, Qt::CaseInsensitive);
    }
    return name;
}

bool contains(const QList<Theme> &themes, const QString &id)
{
    return std::any_of(themes.cbegin(), themes.cend(), [&id](const Theme &theme) {
        return theme.id == id && theme.isWhole();
    });
}
}

namespace
{
const QString ToolName = u"ng-look-tool"_s;

class Tool : public QProcess
{
public:
    using QProcess::QProcess;
    ~Tool() override
    {
        end();
    }
    void end()
    {
        if (state() != NotRunning) {
            waitForFinished(15000); // (QProcess would kill it)
        }
    }
};
}

void run(const QString &program, const QStringList &arguments, QObject *parent, const std::function<void(bool)> &done)
{
    auto *process = new Tool(qApp);
    process->setObjectName(ToolName);
    process->setStandardOutputFile(QProcess::nullDevice());
    process->setStandardErrorFile(QProcess::nullDevice());
    QObject::connect(process, &QProcess::finished, parent, [done](int code, QProcess::ExitStatus status) {
        done(status == QProcess::NormalExit && code == 0);
    });
    QObject::connect(process, &QProcess::errorOccurred, parent, [done](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            done(false);
        }
    });
    QObject::connect(process, &QProcess::finished, process, &QObject::deleteLater);
    QObject::connect(process, &QProcess::errorOccurred, process, [process](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            process->deleteLater();
        }
    });
    QObject::connect(qApp, &QCoreApplication::aboutToQuit, process, [process] {
        process->end();
    });
    // (with files it may not write the tool waits for ever, and the page with it)
    QTimer::singleShot(std::chrono::seconds(20), process, &QProcess::kill);
    process->start(program, arguments);
}

bool isWorking()
{
    const auto tools = qApp->findChildren<QProcess *>(ToolName, Qt::FindDirectChildrenOnly);
    return std::any_of(tools.cbegin(), tools.cend(), [](const QProcess *tool) {
        return tool->state() != QProcess::NotRunning;
    });
}

QMap<QString, QString> ownParts()
{
    QMap<QString, QString> own;
    const QMap<QString, QString> now = current();
    const Theme used = theme(currentTheme());
    for (auto part = used.parts.cbegin(); part != used.parts.cend(); ++part) {
        if (part.key() != "colours"_L1 && now.contains(part.key()) && now.value(part.key()).compare(*part, Qt::CaseInsensitive) != 0) {
            own.insert(part.key(), now.value(part.key()));
        }
    }
    return own;
}

QStringList replaced(const QMap<QString, QString> &own)
{
    QStringList parts;
    const QMap<QString, QString> now = current();
    for (auto part = own.cbegin(); part != own.cend(); ++part) {
        if (now.value(part.key()) != *part) {
            parts.append(part.key());
        }
    }
    return parts;
}

QList<Theme> installed()
{
    QList<Theme> themes;
    QStringList seen;
    // (the user's own folder comes first, and hides a theme of the system's with the same id)
    const QStringList folders = QStandardPaths::locateAll(QStandardPaths::GenericDataLocation, Folder, QStandardPaths::LocateDirectory);
    for (const QString &folder : folders) {
        const QStringList names = QDir(folder).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        for (const QString &name : names) {
            if (seen.contains(name)) {
                continue;
            }
            if (const Theme theme = read(folder + u'/' + name); theme.isValid()) {
                seen.append(name);
                themes.append(theme);
            }
        }
    }
    QCollator collator;
    collator.setNumericMode(true);
    std::sort(themes.begin(), themes.end(), [&collator](const Theme &a, const Theme &b) {
        return collator.compare(a.name, b.name) < 0;
    });
    return themes;
}

Theme theme(const QString &id)
{
    // (an id is the name of a folder: nothing that leads elsewhere)
    if (id.isEmpty() || id.contains(u'/')) {
        return {};
    }
    const QString file = QStandardPaths::locate(QStandardPaths::GenericDataLocation, Folder + u'/' + id + u"/metadata.json"_s);
    return file.isEmpty() ? Theme() : read(QFileInfo(file).path());
}

QString schemeFile(const QString &scheme)
{
    if (scheme.isEmpty() || scheme.contains(u'/')) {
        return QString();
    }
    const QString exact = QStandardPaths::locate(QStandardPaths::GenericDataLocation, u"color-schemes/"_s + scheme + u".colors"_s);
    if (!exact.isEmpty()) {
        return exact;
    }
    // (KDE takes a file that ends with the name too: the ones from its store have a number before)
    const QStringList folders = QStandardPaths::locateAll(QStandardPaths::GenericDataLocation, u"color-schemes"_s, QStandardPaths::LocateDirectory);
    for (const QString &folder : folders) {
        const QStringList files = QDir(folder).entryList({u"*.colors"_s}, QDir::Files);
        for (const QString &file : files) {
            if (file.endsWith(u'-' + scheme + u".colors"_s)) {
                return folder + u'/' + file;
            }
        }
    }
    return QString();
}

QVariantMap coloursOf(const QString &scheme)
{
    const QString file = schemeFile(scheme);
    if (file.isEmpty()) {
        return {};
    }
    const KConfig config(file, KConfig::SimpleConfig);
    const KConfigGroup window = config.group(u"Colors:Window"_s);
    const QColor ground = window.readEntry("BackgroundNormal", QColor(0xef, 0xf0, 0xf1));
    const QColor text = window.readEntry("ForegroundNormal", QColor(0x23, 0x26, 0x29));
    const KConfigGroup view = config.group(u"Colors:View"_s);
    return {
        {u"window"_s, ground},
        {u"text"_s, text},
        {u"view"_s, view.readEntry("BackgroundNormal", ground)},
        {u"button"_s, config.group(u"Colors:Button"_s).readEntry("BackgroundNormal", ground)},
        {u"accent"_s, view.readEntry("DecorationFocus", QColor(0x3d, 0xae, 0xe9))},
        {u"title"_s, config.group(u"WM"_s).readEntry("activeBackground", ground)},
    };
}

bool isDark(const QVariantMap &colours)
{
    // (where KDE draws the line too)
    return !colours.isEmpty() && qGray(colours.value(u"window"_s).value<QColor>().rgb()) < 192;
}

QString pictureIn(const QString &folder, bool dark)
{
    QString best;
    int bestWidth = 0;
    for (const QString &name : {dark ? u"images_dark"_s : u"images"_s, u"images"_s}) {
        const QDir images(folder + u"/contents/"_s + name);
        const QStringList files = images.entryList({u"*.png"_s, u"*.jpg"_s, u"*.jpeg"_s, u"*.webp"_s, u"*.jxl"_s, u"*.avif"_s, u"*.svg"_s}, QDir::Files);
        for (const QString &file : files) {
            const int width = file.section(u'x', 0, 0).toInt();
            const int height = file.section(u'x', 1).section(u'.', 0, 0).toInt();
            const bool fits = width >= 800 && width >= height;
            const bool bestFits = bestWidth >= 800;
            if (best.isEmpty() || (fits && (!bestFits || width < bestWidth))) {
                best = images.filePath(file);
                bestWidth = fits ? width : 0;
            }
        }
        if (!best.isEmpty()) {
            break;
        }
    }
    return best;
}

QMap<QString, QString> current()
{
    const auto fresh = [](const QString &file) {
        auto config = KSharedConfig::openConfig(file);
        config->reparseConfiguration();
        return config;
    };
    const auto kdeglobals = fresh(u"kdeglobals"_s);
    const KConfigGroup frames = fresh(u"kwinrc"_s)->group(u"org.kde.kdecoration2"_s);
    return {
        {u"colours"_s, kdeglobals->group(u"General"_s).readEntry("ColorScheme", u"BreezeLight"_s)},
        {u"style"_s, kdeglobals->group(u"KDE"_s).readEntry("widgetStyle", u"Breeze"_s)},
        {u"icons"_s, kdeglobals->group(u"Icons"_s).readEntry("Theme", u"breeze"_s)},
        {u"fonts"_s, kdeglobals->group(u"General"_s).readEntry("font", QString())},
        {u"pointer"_s, fresh(u"kcminputrc"_s)->group(u"Mouse"_s).readEntry("cursorTheme", u"breeze_cursors"_s)},
        {u"panel"_s, fresh(u"plasmarc"_s)->group(u"Theme"_s).readEntry("name", u"default"_s)},
        {u"start"_s, fresh(u"ksplashrc"_s)->group(u"KSplash"_s).readEntry("Theme", u"org.kde.breeze.desktop"_s)},
        {u"frames"_s, frames.readEntry("library", u"org.kde.breeze"_s) + u'/' + frames.readEntry("theme", u"Breeze"_s)},
    };
}

QString currentTheme()
{
    KSharedConfig::openConfig(u"kdeglobals"_s)->reparseConfiguration();
    return globals(u"KDE"_s).readEntry("LookAndFeelPackage", u"org.kde.breeze.desktop"_s);
}

bool automatic()
{
    KSharedConfig::openConfig(u"kdeglobals"_s)->reparseConfiguration();
    return globals(u"KDE"_s).readEntry("AutomaticLookAndFeel", false);
}

Pair pair(const QList<Theme> &themes)
{
    const QString now = currentTheme();
    const KConfigGroup group = globals(u"KDE"_s);
    const auto choose = [&](bool dark) {
        const QString set = group.readEntry(dark ? "DefaultDarkLookAndFeel" : "DefaultLightLookAndFeel", QString());
        if (automatic()) {
            const QString standard = dark ? u"org.kde.breezedark.desktop"_s : u"org.kde.breeze.desktop"_s;
            return set.isEmpty() ? standard : set;
        }
        QString sister;
        bool same = false;
        bool present = false;
        for (const Theme &theme : themes) {
            if (theme.id == now && theme.isWhole()) {
                present = true;
                same = theme.dark == dark;
            } else if (theme.isWhole() && theme.dark == dark && family(theme.id) == family(now)) {
                // (of two, the one that says it in its name)
                const QString word = dark ? u"dark"_s : u"light"_s;
                if (sister.isEmpty() || theme.id.contains(word, Qt::CaseInsensitive)) {
                    sister = theme.id;
                }
            }
        }
        if (present && same) {
            return now;
        }
        if (present && !sister.isEmpty()) {
            return sister;
        }
        if (contains(themes, set)) {
            return set;
        }
        const QString aurora = dark ? u"org.morzilla.breezeng.aurora"_s : u"org.morzilla.breezeng.aurora.light"_s;
        return contains(themes, aurora) ? aurora : dark ? u"org.kde.breezedark.desktop"_s : u"org.kde.breeze.desktop"_s;
    };
    return {choose(false), choose(true)};
}

QString mode()
{
    if (automatic()) {
        return u"auto"_s;
    }
    // (the colours in use say it, whatever theme they came with; without their file, the theme does)
    const QVariantMap colours = coloursOf(current().value(u"colours"_s));
    return (colours.isEmpty() ? theme(currentTheme()).dark : isDark(colours)) ? u"dark"_s : u"light"_s;
}

void setMode(const QString &mode, QObject *parent, const std::function<void(bool)> &done)
{
    const Pair both = pair(installed());
    if (mode != "auto"_L1) {
        apply(mode == "dark"_L1 ? both.dark : both.light, false, parent, done);
        return;
    }
    KConfigGroup group = globals(u"KDE"_s);
    group.writeEntry("DefaultLightLookAndFeel", both.light, KConfig::Notify);
    group.writeEntry("DefaultDarkLookAndFeel", both.dark, KConfig::Notify);
    group.writeEntry("AutomaticLookAndFeel", true, KConfig::Notify);
    done(group.sync());
}

void apply(const QString &id, bool layout, QObject *parent, const std::function<void(bool)> &done)
{
    QStringList arguments{u"-a"_s, id};
    if (layout) {
        arguments << u"--resetLayout"_s;
    }
    // (it turns the automatic change off too)
    run(u"plasma-apply-lookandfeel"_s, arguments, parent, done);
}
}
