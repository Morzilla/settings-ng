/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "nglook.h"
#include "names.h"
#include "tellers.h"

#include <KAuthorized>
#include <KConfigGroup>
#include <KDarkLightScheduleProvider>
#include <KPluginFactory>
#include <KPluginMetaData>
#include <KSharedConfig>

#include <QCoreApplication>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QDir>
#include <QFileInfo>
#include <QFont>
#include <QGuiApplication>
#include <QImageReader>
#include <QPointer>
#include <QProcess>
#include <QRegularExpression>
#include <QScreen>
#include <QStandardPaths>
#include <QStyleFactory>
#include <QThreadPool>
#include <QUrl>

using namespace Qt::StringLiterals;

namespace
{
// a colour as Plasma writes and reads it on the bus
struct BusColour {
    uint rgba = 0;
};
QDBusArgument &operator<<(QDBusArgument &argument, const BusColour &colour)
{
    argument.beginStructure();
    argument << colour.rgba;
    argument.endStructure();
    return argument;
}
const QDBusArgument &operator>>(const QDBusArgument &argument, BusColour &colour)
{
    argument.beginStructure();
    argument >> colour.rgba;
    argument.endStructure();
    return argument;
}
}
Q_DECLARE_METATYPE(BusColour)

K_PLUGIN_CLASS_WITH_JSON(NgLook, "kcm_nglook.json")

namespace
{
constexpr int Pause = 350; // between two looks at the files, while a change is being made

KConfigGroup globals(const QString &group)
{
    return KSharedConfig::openConfig(u"kdeglobals"_s)->group(group);
}

QDBusMessage shell(const QString &method)
{
    QDBusMessage message = QDBusMessage::createMethodCall(u"org.kde.plasmashell"_s, u"/PlasmaShell"_s, u"org.kde.PlasmaShell"_s, method);
    message.setAutoStartService(false);
    return message;
}

QDBusMessage activities(const QString &method)
{
    QDBusMessage message =
        QDBusMessage::createMethodCall(u"org.kde.ActivityManager"_s, u"/ActivityManager/Activities"_s, u"org.kde.ActivityManager.Activities"_s, method);
    message.setAutoStartService(false);
    return message;
}

// whether Plasma has this wallpaper. A slide show goes from one picture to the next by itself
bool isSame(const QVariantMap &now, const QVariantMap &wanted)
{
    const auto picture = [](const QVariantMap &wallpaper) {
        QString path = wallpaper.value(u"Image"_s).toString();
        path = path.startsWith("file:"_L1) ? QUrl(path).toLocalFile() : path;
        return path.endsWith(u'/') ? path.chopped(1) : path;
    };
    for (auto it = wanted.cbegin(); it != wanted.cend(); ++it) {
        if (it.key() == "Image"_L1 ? wanted.value(u"wallpaperPlugin"_s) != "org.kde.slideshow"_L1 && picture(now) != picture(wanted) : now.value(it.key()) != *it) {
            return false;
        }
    }
    return true;
}

// ...once it was asked for: what matters of it (Plasma may write a setting its own way)
bool isTaken(const QVariantMap &now, const QVariantMap &wanted)
{
    QVariantMap main;
    for (const QString &key : {u"wallpaperPlugin"_s, u"Image"_s, u"Color"_s}) {
        if (wanted.contains(key)) {
            main.insert(key, wanted.value(key));
        }
    }
    return isSame(now, main);
}

// KWin fades from the old colours to the new ones; it has to begin before they change
void blend()
{
    QDBusMessage message = QDBusMessage::createMethodCall(u"org.kde.KWin"_s, u"/org/kde/KWin/BlendChanges"_s, u"org.kde.KWin.BlendChanges"_s, u"start"_s);
    message.setAutoStartService(false);
    message << 400;
    QDBusConnection::sessionBus().call(message, QDBus::Block, 500);
}

bool isBreezeNg(const QString &part, const QString &name)
{
    return part == "style"_L1 ? name.compare("BreezeNG"_L1, Qt::CaseInsensitive) == 0 : part == "frames"_L1 && name.startsWith("org.kde.breezeng/"_L1);
}

bool isInstalled(const QString &part, const QString &name)
{
    const auto located = [](const QString &path) {
        return !QStandardPaths::locate(QStandardPaths::GenericDataLocation, path).isEmpty();
    };
    if (part == "colours"_L1) {
        return !NgThemes::schemeFile(name).isEmpty();
    }
    if (part == "icons"_L1) {
        return located(u"icons/"_s + name + u"/index.theme"_s) || QFileInfo::exists(QDir::homePath() + u"/.icons/"_s + name + u"/index.theme"_s);
    }
    if (part == "pointer"_L1) {
        return !QStandardPaths::locate(QStandardPaths::GenericDataLocation, u"icons/"_s + name, QStandardPaths::LocateDirectory).isEmpty()
            || QFileInfo::exists(QDir::homePath() + u"/.icons/"_s + name);
    }
    if (part == "style"_L1) {
        return QStyleFactory::keys().contains(name, Qt::CaseInsensitive);
    }
    if (part == "panel"_L1) {
        return name == "default"_L1 || located(u"plasma/desktoptheme/"_s + name + u"/metadata.json"_s);
    }
    if (part == "frames"_L1) {
        const QString library = name.section(u'/', 0, 0) + u".so"_s;
        const QStringList paths = QCoreApplication::libraryPaths();
        return std::any_of(paths.cbegin(), paths.cend(), [&library](const QString &path) {
            return QFileInfo::exists(path + u"/org.kde.kdecoration3/"_s + library);
        });
    }
    return true;
}

// a value as the history's page says it
QString nameOf(const char *file, const char *group, const char *key, const QString &value)
{
    if (value.isEmpty()) {
        return QString();
    }
    NgHistory::Change change;
    change.file = QString::fromLatin1(file);
    change.group = QString::fromLatin1(group);
    change.key = QString::fromLatin1(key);
    change.after = {.present = true, .options = QString(), .raw = value};
    return NgNames::describe(change).value(u"to"_s).toString();
}

// of a wallpaper that is a folder with one picture for each size: one large enough for the page, no more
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
}

NgLook::NgLook(QObject *parent, const KPluginMetaData &data)
    : KQuickConfigModule(parent, data)
    , m_undo(LookUndo::ofUser())
    , m_watcher(KConfigWatcher::create(KSharedConfig::openConfig(u"kdeglobals"_s)))
{
    setButtons(NoAdditionalButton);
    qDBusRegisterMetaType<BusColour>();
    m_settle.setSingleShot(true);
    m_readSoon.setSingleShot(true);
    m_readSoon.setInterval(300);
    connect(&m_readSoon, &QTimer::timeout, this, &NgLook::read);
    connect(m_watcher.get(), &KConfigWatcher::configChanged, this, [this] {
        m_readSoon.start();
    });
    QDBusConnection::sessionBus().connect(u"org.kde.plasmashell"_s, u"/PlasmaShell"_s, u"org.kde.PlasmaShell"_s, u"wallpaperChanged"_s, this, SLOT(readWallpapers()));
    QDBusConnection::sessionBus().connect(u"org.kde.ActivityManager"_s, u"/ActivityManager/Activities"_s, u"org.kde.ActivityManager.Activities"_s, u"CurrentActivityChanged"_s, this, SLOT(readWallpapers()));
    // (Plasma restarted: it has its name before its desktops)
    auto *shellWatcher = new QDBusServiceWatcher(u"org.kde.plasmashell"_s, QDBusConnection::sessionBus(), QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(shellWatcher, &QDBusServiceWatcher::serviceOwnerChanged, this, [this](const QString &, const QString &, const QString &owner) {
        // (what an undo could not put back for want of it goes back now)
        const bool waited = m_owedWhy == "shell"_L1;
        readWallpapers();
        if (!owner.isEmpty()) {
            QTimer::singleShot(2500, this, [this, waited] {
                readWallpapers();
                if (waited && m_busy.isEmpty() && !m_undo.owed().isEmpty()) {
                    m_busy = u"undo"_s;
                    Q_EMIT busyChanged();
                    putOwed(5, 1500);
                }
            });
        }
    });
    read();
    connect(this, &NgLook::wallpaperChanged, this, &NgLook::shrink);
    readWallpapers();
    takeUp();
}

NgLook::~NgLook() = default;

void NgLook::refresh()
{
    if (m_busy.isEmpty()) {
        m_undo.reload();
        read();
        readWallpapers();
        takeUp();
    }
}

void NgLook::read()
{
    if (!m_busy.isEmpty()) {
        return; // (the end of the change reads it all)
    }
    m_installed = NgThemes::installed();
    m_theme = NgThemes::currentTheme();
    m_mode = NgThemes::mode();
    m_pair = NgThemes::pair(m_installed);

    const QMap<QString, QString> now = NgThemes::current();
    // (a wallpaper of one's own stays: only Plasma's "the theme's" follows the theme)
    const bool followed = m_wallpapers.value(0).contains(u"Image"_s) && m_wallpapers.value(0).value(u"Image"_s).toString().isEmpty();
    const QString wallpaperNow = NgThemes::theme(m_theme).parts.value(u"wallpaper"_s, u"Next"_s);
    m_themes.clear();
    for (const NgThemes::Theme &theme : std::as_const(m_installed)) {
        QStringList changes;
        QStringList missing;
        bool leavesNg = false;
        for (auto part = theme.parts.cbegin(); part != theme.parts.cend(); ++part) {
            const bool other = part.key() == "wallpaper"_L1 ? followed && *part != wallpaperNow : now.value(part.key()).compare(*part, Qt::CaseInsensitive) != 0;
            if (other) {
                changes.append(part.key());
            }
            if (!isInstalled(part.key(), *part)) {
                missing.append(part.key());
            } else if (isBreezeNg(part.key(), now.value(part.key())) && !isBreezeNg(part.key(), *part)) {
                leavesNg = true;
            }
        }
        const QVariantMap colours = NgThemes::coloursOf(theme.parts.value(u"colours"_s));
        m_themes.append(QVariantMap{
            {u"id"_s, theme.id},
            {u"name"_s, theme.name},
            {u"preview"_s, theme.preview.isEmpty() ? QUrl() : QUrl::fromLocalFile(theme.preview)},
            {u"whole"_s, theme.isWhole()},
            {u"dark"_s, theme.dark},
            {u"layout"_s, theme.layout},
            {u"colours"_s, colours},
            {u"changes"_s, changes},
            {u"missing"_s, missing},
            {u"leavesNg"_s, leavesNg},
        });
    }

    const KConfigGroup general = globals(u"General"_s);
    const QColor accent = general.readEntry("AccentColor", QColor(Qt::transparent));
    const QString scheme = now.value(u"colours"_s);
    const QVariantMap colours = NgThemes::coloursOf(scheme);
    m_lostScheme = colours.isEmpty() ? scheme : QString();
    m_themeAccent = colours.value(u"accent"_s).value<QColor>();
    m_accentSource = general.readEntry("accentColorFromWallpaper", false) ? u"wallpaper"_s : accent.alpha() > 0 ? u"own"_s : u"theme"_s;
    m_accent = accent.alpha() > 0 ? accent : m_themeAccent;

    const QString frames = now.value(u"frames"_s).section(u'/', 1);
    static const QRegularExpression aurorae(u"^__aurorae__(svg__|qml__)?"_s);
    const int pointer = KSharedConfig::openConfig(u"kcminputrc"_s)->group(u"Mouse"_s).readEntry("cursorSize", 24);
    m_pieces = {
        {u"icons"_s, nameOf("kdeglobals", "Icons", "Theme", now.value(u"icons"_s))},
        {u"pointer"_s, QString(nameOf("kcminputrc", "Mouse", "cursorTheme", now.value(u"pointer"_s)) + u" · "_s + QString::number(pointer) + u" px"_s)},
        {u"fonts"_s, nameOf("kdeglobals", "General", "font", now.value(u"fonts"_s).isEmpty() ? QGuiApplication::font().toString() : now.value(u"fonts"_s))},
        {u"frames"_s, QString(frames).remove(aurorae)},
        {u"panel"_s, nameOf("plasmarc", "Theme", "name", now.value(u"panel"_s))},
        {u"start"_s, now.value(u"start"_s) == "None"_L1 ? QString() : nameOf("ksplashrc", "KSplash", "Theme", now.value(u"start"_s))},
        {u"colours"_s, nameOf("kdeglobals", "General", "ColorScheme", scheme)},
        {u"style"_s, nameOf("kdeglobals", "KDE", "widgetStyle", now.value(u"style"_s))},
    };

    const QMap<QString, QString> own = NgThemes::ownParts();
    m_ownParts = own.keys();

    m_undo.prune(m_undo.shot());
    // (also one that stopped before this page was opened)
    if (m_undo.isHalf() && m_failure.isEmpty()) {
        m_failure = u"half"_s;
        Q_EMIT busyChanged();
    }
    Q_EMIT changed();
    Q_EMIT undoableChanged();
    readNext();
}

void NgLook::readNext()
{
    if (m_mode != "auto"_L1) {
        m_schedule.reset();
        m_next.clear();
        Q_EMIT nextChanged();
        return;
    }
    if (!m_schedule) {
        m_schedule = std::make_unique<KDarkLightScheduleProvider>();
        connect(m_schedule.get(), &KDarkLightScheduleProvider::scheduleChanged, this, &NgLook::readNext);
    }
    // (Plasma changes the theme half way through the dawn and the dusk)
    const auto middle = [](const KDarkLightTransition &transition) {
        return transition.startDateTime().addSecs(transition.startDateTime().secsTo(transition.endDateTime()) / 2);
    };
    const QDateTime now = QDateTime::currentDateTime();
    const KDarkLightSchedule schedule = m_schedule->schedule();
    auto transition = schedule.previousTransition(now);
    if (!transition || middle(*transition) <= now) {
        transition = schedule.nextTransition(now);
    }
    m_next = transition ? QVariantMap{{u"at"_s, middle(*transition).toLocalTime()}, {u"dark"_s, transition->type() == KDarkLightTransition::Evening}} : QVariantMap();
    Q_EMIT nextChanged();
}

void NgLook::readWallpapers()
{
    askWallpapers([this] {
        const QVariantMap wallpaper = describeWallpaper(m_wallpapers.value(0));
        if (wallpaper != m_wallpaper) {
            m_wallpaper = wallpaper;
            Q_EMIT wallpaperChanged();
        }
        if (m_busy.isEmpty() && !m_undo.owed().isEmpty()) {
            judgeOwed();
        }
        m_readSoon.start(); // (whether a theme would change it depends on it)
    });
}

void NgLook::askWallpapers(const std::function<void()> &done)
{
    auto *all = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(activities(u"ListActivities"_s), 3000), this);
    connect(all, &QDBusPendingCallWatcher::finished, this, [this, all] {
        all->deleteLater();
        const QDBusPendingReply<QStringList> reply = *all;
        if (const QStringList found = reply.isError() ? QStringList() : reply.value(); found != m_activities) {
            m_activities = found;
            Q_EMIT wallpaperChanged();
        }
    });
    // (Plasma answers for the activity in use: which one, first)
    auto *activity = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(activities(u"CurrentActivity"_s), 3000), this);
    connect(activity, &QDBusPendingCallWatcher::finished, this, [this, activity, done] {
        activity->deleteLater();
        const QDBusPendingReply<QString> reply = *activity;
        m_activity = reply.isError() ? QString() : reply.value();
        askScreens(done);
    });
}

void NgLook::askScreens(const std::function<void()> &done)
{
    auto left = std::make_shared<int>(qMax(1, int(QGuiApplication::screens().size())));
    auto found = std::make_shared<LookUndo::Wallpapers>();
    auto answers = std::make_shared<bool>(false);
    for (int screen = 0, count = *left; screen < count; ++screen) {
        QDBusMessage message = shell(u"wallpaper"_s);
        message << uint(screen);
        auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message, 3000), this);
        connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, screen, left, found, answers, done] {
            watcher->deleteLater();
            const QDBusPendingReply<QVariantMap> reply = *watcher;
            *answers = *answers || !reply.isError();
            if (!reply.isError() && !reply.value().isEmpty()) {
                QVariantMap answer = reply.value();
                for (QVariant &value : answer) {
                    if (value.metaType() == QMetaType::fromType<QDBusArgument>() && value.value<QDBusArgument>().currentSignature() == "(u)"_L1) {
                        value = QColor::fromRgba(qdbus_cast<BusColour>(value).rgba);
                    }
                }
                found->insert(screen, answer);
            }
            if (--*left == 0) {
                m_wallpapers = *found;
                m_shellAnswers = *answers;
                done();
            }
        });
    }
}

QVariantMap NgLook::describeWallpaper(const QVariantMap &answer) const
{
    const QString plugin = answer.value(u"wallpaperPlugin"_s).toString();
    if (plugin.isEmpty()) {
        return {{u"kind"_s, QString()}};
    }
    const QString pluginName = KPluginMetaData::fromJsonFile(QStandardPaths::locate(QStandardPaths::GenericDataLocation, u"plasma/wallpapers/"_s + plugin + u"/metadata.json"_s)).name();
    if (plugin == "org.kde.color"_L1) {
        const QColor colour = answer.value(u"Color"_s).value<QColor>();
        return {{u"kind"_s, u"colour"_s}, {u"colour"_s, colour.isValid() ? colour : QColor(Qt::black)}, {u"name"_s, colour.isValid() ? colour.name() : pluginName}};
    }
    if (!answer.contains(u"Image"_s)) {
        return {{u"kind"_s, u"other"_s}, {u"name"_s, pluginName.isEmpty() ? plugin : pluginName}};
    }
    QString path = answer.value(u"Image"_s).toString();
    path = path.startsWith("file:"_L1) ? QUrl(path).toLocalFile() : path;
    if (path.isEmpty()) {
        // (nothing chosen: the theme's)
        const QString name = NgThemes::theme(NgThemes::currentTheme()).parts.value(u"wallpaper"_s);
        path = name.isEmpty() ? QString() : QStandardPaths::locate(QStandardPaths::GenericDataLocation, u"wallpapers/"_s + name, QStandardPaths::LocateDirectory);
        if (path.isEmpty()) {
            path = QStandardPaths::locate(QStandardPaths::GenericDataLocation, u"wallpapers/Next"_s, QStandardPaths::LocateDirectory);
        }
    }
    const QFileInfo info(path);
    QString name = info.completeBaseName();
    QString picture = path;
    if (info.isDir()) {
        const QString title = KPluginMetaData::fromJsonFile(path + u"/metadata.json"_s).name();
        name = title.isEmpty() ? QDir(path).dirName() : title;
        picture = pictureIn(path, NgThemes::isDark(NgThemes::coloursOf(NgThemes::current().value(u"colours"_s))));
    }
    if (picture.isEmpty() || !QFileInfo::exists(picture)) {
        return {{u"kind"_s, u"other"_s}, {u"name"_s, name}};
    }
    return {{u"kind"_s, u"picture"_s}, {u"picture"_s, QUrl::fromLocalFile(picture)}, {u"name"_s, name}};
}

void NgLook::shrink()
{
    const QUrl picture = m_wallpaper.value(u"picture"_s).toUrl();
    if (picture == m_tinyOf) {
        return;
    }
    m_tinyOf = picture;
    m_tiny = QImage();
    Q_EMIT tinyChanged();
    if (picture.isEmpty()) {
        return;
    }
    // (a wallpaper can take a second to decode)
    QThreadPool::globalInstance()->start([self = QPointer(this), picture] {
        QImageReader reader(picture.toLocalFile());
        const QSize size = reader.size();
        if (size.isValid()) {
            reader.setScaledSize(size.scaled(128, 128, Qt::KeepAspectRatio).expandedTo(QSize(1, 1)));
        }
        const QImage tiny = reader.read();
        QMetaObject::invokeMethod(qApp, [self, picture, tiny] {
            if (self && self->m_tinyOf == picture) {
                self->m_tiny = tiny;
                Q_EMIT self->tinyChanged();
            }
        });
    });
}

void NgLook::change(const QString &kind, const QString &name, bool layout, const QVariantMap &expected, const std::function<void(const Done &)> &action)
{
    m_busy = kind;
    m_failure.clear();
    m_doing = {};
    Q_EMIT busyChanged();
    // (Plasma's tools would answer a file they may not write with a box of their own, and wait for it)
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    const QFileInfo file(folder + u"/kdeglobals"_s);
    if (!QFileInfo(folder).isWritable() || (file.exists() && !file.isWritable())) {
        refuse(u"files"_s);
        return;
    }
    const auto begin = [this, kind, name, layout, expected, action] {
        m_doing.what = {.kind = kind, .name = name, .before = m_undo.shot(), .layout = layout, .own = NgThemes::ownParts(), .expected = expected};
        if (layout) {
            m_doing.what.wallpapers = m_wallpapers;
            m_doing.what.activity = m_activity;
            m_doing.what.unknown = m_wallpapers.size() < QGuiApplication::screens().size();
        }
        // (without a way back nothing is changed)
        if (!m_undo.begin(m_doing.what)) {
            refuse(u"journal"_s);
            return;
        }
        m_doing.what = *m_undo.pending();
        action([this](bool well) {
            if (!well) {
                fail();
                return;
            }
            settle(0);
        });
    };
    if (!layout) {
        begin();
        return;
    }
    // (only new panels bring another wallpaper: a theme alone leaves the one there is, and Plasma's own follows it)
    askWallpapers([this, begin] {
        if (!m_shellAnswers) {
            refuse(u"desktop"_s); // (it is Plasma that makes the panels)
            return;
        }
        begin();
    });
}

bool NgLook::takeUp()
{
    if (!m_busy.isEmpty() || !m_undo.pending()) {
        return false;
    }
    m_doing = {.what = *m_undo.pending(), .last = {}, .takenUp = true};
    m_busy = m_doing.what.kind;
    m_failure.clear();
    Q_EMIT busyChanged();
    constexpr qint64 Settled = 6000;
    if (!NgThemes::isWorking() && QDateTime::currentMSecsSinceEpoch() - m_doing.what.time > Settled) {
        finish(m_undo.shot());
    } else {
        settle(0);
    }
    return true;
}

// Who follows a change (Plasma for the automatic theme and for the wallpaper's colour, KWin) writes after it: the change
// is over when the files stay still
void NgLook::settle(int waited)
{
    const bool followed = m_mode == "auto"_L1 || m_busy == "mode"_L1 || NgThemes::automatic() || globals(u"General"_s).readEntry("accentColorFromWallpaper", false);
    const int least = m_busy == "accent"_L1 && !followed ? 0 : followed ? 2100 : m_doing.what.layout ? 2800 : 700;
    const LookUndo::Shot now = m_undo.shot();
    const bool working = m_doing.takenUp && NgThemes::isWorking();
    if (!working && (waited > 5000 || (waited >= least && (now == m_doing.last || least == 0)))) {
        finish(now);
        return;
    }
    m_doing.last = now;
    m_settle.disconnect();
    connect(&m_settle, &QTimer::timeout, this, [this, waited = working ? 0 : waited] {
        settle(waited + Pause);
    });
    m_settle.start(Pause);
}

void NgLook::finish(const LookUndo::Shot &after)
{
    const auto end = [this, after] {
        const LookUndo::Pending &what = m_doing.what;
        LookUndo::Wallpapers changed;
        if (what.layout) {
            // (no answer, or another activity's: it may have changed. The undo looks before it puts one back)
            for (auto it = what.wallpapers.cbegin(); it != what.wallpapers.cend(); ++it) {
                const QVariantMap now = m_wallpapers.value(it.key());
                if (now.isEmpty() || m_activity != what.activity || !isSame(now, *it) || !isSame(*it, now)) {
                    changed.insert(it.key(), *it);
                }
            }
        }
        if (m_doing.takenUp && !LookUndo::isDone(what, after)) {
            m_undo.drop(); // (something else has changed the look since)
        } else {
            m_undo.record(what.kind, what.name, what.before, after, changed, what.layout, NgThemes::replaced(what.own), what.activity, what.unknown);
        }
        rest();
    };
    if (m_busy == "accent"_L1) {
        end();
        return;
    }
    askWallpapers([this, end] {
        m_wallpaper = describeWallpaper(m_wallpapers.value(0));
        Q_EMIT wallpaperChanged();
        end();
    });
}

void NgLook::fail()
{
    // (half of it may have been done: that can be taken back too)
    const LookUndo::Shot now = m_undo.shot();
    const LookUndo::Pending &what = m_doing.what;
    const bool layout = what.layout && now != what.before;
    m_undo.record(m_busy, what.name, what.before, now, layout ? what.wallpapers : LookUndo::Wallpapers(), layout, NgThemes::replaced(what.own), what.activity, layout && what.unknown);
    refuse(m_busy);
}

void NgLook::refuse(const QString &why)
{
    m_failure = why;
    m_busy.clear();
    m_then.clear();
    read();
    Q_EMIT busyChanged();
}

// (a page of KDE's that is closed to the user is not to be open here)
bool NgLook::isAllowed(const QString &page)
{
    if (KAuthorized::authorizeControlModule(page)) {
        return true;
    }
    m_failure = u"denied"_s;
    Q_EMIT busyChanged();
    return false;
}

void NgLook::rest()
{
    m_busy.clear();
    read();
    Q_EMIT busyChanged();
    while (m_busy.isEmpty() && !m_then.isEmpty()) {
        m_then.take(m_then.firstKey())();
    }
}

void NgLook::setMode(const QString &mode)
{
    if (!m_busy.isEmpty()) {
        m_mode = mode;
        Q_EMIT changed();
        m_then[u"mode"_s] = [this, mode] {
            setMode(mode);
        };
        return;
    }
    if (mode == NgThemes::mode()) {
        return; // (asked for while it was being done)
    }
    if (!isAllowed(u"kcm_lookandfeel"_s)) {
        return;
    }
    const NgThemes::Theme theme = mode == "auto"_L1 ? NgThemes::Theme() : NgThemes::theme(mode == "dark"_L1 ? m_pair.dark : m_pair.light);
    // (seen as chosen from now)
    m_mode = mode;
    Q_EMIT changed();
    readNext();
    change(u"mode"_s, theme.name, false, LookUndo::expectedOf(theme.id, theme.parts.value(u"colours"_s)), [this, mode](const Done &done) {
        NgThemes::setMode(mode, this, done);
    });
}

void NgLook::setThemeFor(bool dark, const QString &id)
{
    if (!m_busy.isEmpty() || m_mode != "auto"_L1 || id == (dark ? m_pair.dark : m_pair.light) || !isAllowed(u"kcm_lookandfeel"_s)) {
        return;
    }
    change(u"mode"_s, QString(), false, LookUndo::expectedOf(QString(), QString()), [dark, id](const Done &done) {
        KConfigGroup group = globals(u"KDE"_s);
        group.writeEntry(dark ? "DefaultDarkLookAndFeel" : "DefaultLightLookAndFeel", id, KConfig::Notify);
        done(group.sync());
    });
}

void NgLook::applyTheme(const QString &id, bool layout)
{
    const NgThemes::Theme theme = NgThemes::theme(id);
    if (!m_busy.isEmpty() || !theme.isWhole() || !isAllowed(u"kcm_lookandfeel"_s)) {
        return;
    }
    change(u"theme"_s, theme.name, layout && theme.layout, LookUndo::expectedOf(theme.id, theme.parts.value(u"colours"_s)), [this, id, layout = layout && theme.layout](const Done &done) {
        NgThemes::apply(id, layout, this, done);
    });
}

void NgLook::setAccent(const QString &source, const QColor &colour)
{
    if (!m_lostScheme.isEmpty() || !isAllowed(u"kcm_colors"_s)) {
        return;
    }
    // (seen as chosen from now, before the programs have it)
    m_accentSource = source;
    m_accent = source == "own"_L1 ? colour : source == "theme"_L1 ? m_themeAccent : m_accent;
    Q_EMIT changed();
    if (!m_busy.isEmpty()) {
        m_then[u"accent"_s] = [this, source, colour] {
            setAccent(source, colour);
        };
        return;
    }
    QVariantMap expected{{u"wallpaper"_s, source == "wallpaper"_L1}};
    if (source != "wallpaper"_L1) {
        expected.insert(u"accent"_s, source == "own"_L1 ? u"%1,%2,%3"_s.arg(colour.red()).arg(colour.green()).arg(colour.blue()) : QString());
    }
    change(u"accent"_s, QString(), false, expected, [this, source, colour](const Done &done) {
        const auto set = [source, colour, self = QPointer(this), done] {
            KConfigGroup general = globals(u"General"_s);
            if (source == "wallpaper"_L1) {
                // (Plasma takes the colour from the wallpaper, writes it and applies it, now and whenever that changes)
                general.writeEntry("accentColorFromWallpaper", true, KConfig::Notify);
                done(general.sync());
                return;
            }
            general.revertToDefault("accentColorFromWallpaper", KConfig::Notify);
            if (source == "own"_L1) {
                general.writeEntry("AccentColor", colour, KConfig::Notify);
                general.writeEntry("LastUsedCustomAccentColor", colour);
            } else {
                general.revertToDefault("AccentColor", KConfig::Notify);
            }
            if (!general.sync()) {
                done(false);
                return;
            }
            NgThemes::run(u"plasma-apply-colorscheme"_s, {u"--accent-color"_s, source == "own"_L1 ? colour.name() : u"transparent"_s}, qApp, [self, done](bool well) {
                // (the tool speaks before its last lines are in the file: who was quick to read has the old colour)
                NgHistory::tellPrograms({{.file = u"kdeglobals"_s, .group = u"General"_s, .key = u"AccentColor"_s, .before = {}, .after = {}}});
                if (self) {
                    done(well);
                }
            });
        };
        // The tool, and Plasma with the wallpaper's colour, look for a file with the very name of the scheme; without it
        // they take all the colours away. One from KDE's store has a number before: first the scheme goes by that name.
        const QString scheme = NgThemes::current().value(u"colours"_s);
        const QString file = QFileInfo(NgThemes::schemeFile(scheme)).completeBaseName();
        if (file == scheme) {
            set();
            return;
        }
        NgThemes::run(u"plasma-apply-colorscheme"_s, {file}, this, [set, done, file](bool well) {
            KSharedConfig::openConfig(u"kdeglobals"_s)->reparseConfiguration();
            if (!well || NgThemes::current().value(u"colours"_s) != file) {
                done(false);
                return;
            }
            set();
        });
    });
}

void NgLook::undo(int count)
{
    if (!m_busy.isEmpty()) {
        return;
    }
    m_busy = u"undo"_s;
    m_failure.clear();
    Q_EMIT busyChanged();
    blend();
    QList<NgHistory::Change> changes;
    const LookUndo::Outcome outcome = m_undo.undo(count, &changes);
    NgHistory::tellPrograms(changes);
    if (outcome != LookUndo::Outcome::Done) {
        m_failure = outcome == LookUndo::Outcome::Half ? u"half"_s : u"undo"_s;
    }
    if (outcome == LookUndo::Outcome::Done && !m_undo.owed().isEmpty()) {
        putOwed(3, 400);
        return;
    }
    rest();
    readWallpapers();
}

void NgLook::putWallpaper()
{
    if (m_busy.isEmpty() && !m_undo.owed().isEmpty()) {
        m_busy = u"undo"_s;
        m_failure.clear();
        Q_EMIT busyChanged();
        putOwed(3, 400);
    }
}

void NgLook::putOwed(int times, int pause, const QList<LookUndo::Owed> &sent)
{
    askWallpapers([this, times, pause, sent] {
        const QList<LookUndo::Owed> next = judgeOwed(sent);
        // (Plasma has just started: its desktops come later)
        const bool waits = m_owedWhy == "screen"_L1;
        if (times == 0 || (next.isEmpty() && !waits)) {
            rest();
            readWallpapers();
            return;
        }
        for (const LookUndo::Owed &owed : next) {
            QVariantMap parameters = owed.wallpaper;
            const QString plugin = parameters.take(u"wallpaperPlugin"_s).toString();
            for (QVariant &value : parameters) {
                if (value.typeId() == QMetaType::QColor) {
                    value = QVariant::fromValue(BusColour{value.value<QColor>().rgba()});
                }
            }
            QDBusMessage message = shell(u"setWallpaper"_s);
            message << plugin << parameters << uint(owed.screen);
            QDBusConnection::sessionBus().send(message);
        }
        // (it answers in the same way when it has not done it: it is asked what it has)
        QTimer::singleShot(pause, this, [this, times, pause, sent = sent + next] {
            putOwed(times - 1, pause, sent);
        });
    });
}

QList<LookUndo::Owed> NgLook::judgeOwed(const QList<LookUndo::Owed> &sent)
{
    QList<LookUndo::Owed> next;
    QString why;
    QString activity;
    const QList<LookUndo::Owed> all = m_undo.owed();
    for (const LookUndo::Owed &owed : all) {
        const QVariantMap now = m_wallpapers.value(owed.screen);
        if (!m_shellAnswers) {
            why = u"shell"_s;
        } else if (!owed.activity.isEmpty() && !m_activities.isEmpty() && !m_activities.contains(owed.activity)) {
            m_undo.settle(owed); // (the activity was removed: there is no such desktop any more)
        } else if (!owed.activity.isEmpty() && owed.activity != m_activity) {
            why = u"activity"_s;
            activity = owed.activity;
        } else if (now.isEmpty()) {
            why = u"screen"_s;
        } else if (isSame(now, owed.wallpaper) || (sent.contains(owed) && isTaken(now, owed.wallpaper))) {
            m_undo.settle(owed);
        } else {
            next.append(owed);
            why = why.isEmpty() ? u"there"_s : why;
        }
    }
    m_owedWhy = why;
    m_owedActivity.clear();
    Q_EMIT undoableChanged();
    if (activity.isEmpty()) {
        return next;
    }
    QDBusMessage message = activities(u"ActivityName"_s);
    message << activity;
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message, 3000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        watcher->deleteLater();
        const QDBusPendingReply<QString> reply = *watcher;
        m_owedActivity = reply.isError() ? QString() : reply.value();
        Q_EMIT undoableChanged();
    });
    return next;
}

void NgLook::keep()
{
    static const QStringList unchanged{u"files"_s, u"journal"_s, u"desktop"_s, u"denied"_s, u"undo"_s};
    if (!unchanged.contains(m_failure)) {
        m_undo.forget();
    }
    m_failure.clear();
    Q_EMIT busyChanged();
    Q_EMIT undoableChanged();
}

void NgLook::openPage(const QString &pluginId)
{
    // the program is unique: started again with a page, the window that is open shows it
    QProcess::startDetached(QCoreApplication::applicationFilePath(), {pluginId});
}

void NgLook::openHours()
{
    // (a night light that is always on has no hours: its page would not show any; nor could they be chosen with this locked)
    const KConfig kwin(u"kwinrc"_s, KConfig::CascadeConfig);
    const KConfigGroup night = kwin.group(u"NightColor"_s);
    const QString mode = night.readEntry("Mode", QString());
    const bool always = mode.compare("Constant"_L1, Qt::CaseInsensitive) == 0 || mode == "0"_L1;
    openPage(always || night.isEntryImmutable("Mode") ? u"kcm_nighttime"_s : u"kcm_ngnight"_s);
}

QVariantList NgLook::themes() const
{
    return m_themes;
}

QString NgLook::theme() const
{
    return m_theme;
}

QString NgLook::mode() const
{
    return m_mode;
}

QString NgLook::lightTheme() const
{
    return m_pair.light;
}

QString NgLook::darkTheme() const
{
    return m_pair.dark;
}

QVariantMap NgLook::next() const
{
    return m_next;
}

QString NgLook::accentSource() const
{
    return m_accentSource;
}

QColor NgLook::accent() const
{
    return m_accent;
}

QColor NgLook::themeAccent() const
{
    return m_themeAccent;
}

QString NgLook::lostScheme() const
{
    return m_lostScheme;
}

QVariantMap NgLook::wallpaper() const
{
    return m_wallpaper;
}

QStringList NgLook::ownParts() const
{
    return m_ownParts;
}

QVariantMap NgLook::pieces() const
{
    return m_pieces;
}

QString NgLook::busy() const
{
    return m_busy;
}

QString NgLook::failure() const
{
    return m_failure;
}

QVariantList NgLook::undoable() const
{
    QVariantList list;
    for (const LookUndo::Step &step : m_undo.steps()) {
        list.prepend(QVariantMap{{u"kind"_s, step.kind}, {u"name"_s, step.name}, {u"layout"_s, step.layout}, {u"unknown"_s, step.unknown}, {u"replaced"_s, step.replaced}});
    }
    return list;
}

bool NgLook::manyActivities() const
{
    return m_activities.size() > 1;
}

QVariantMap NgLook::owed() const
{
    return m_undo.owed().isEmpty() ? QVariantMap() : QVariantMap{{u"why"_s, m_owedWhy}, {u"name"_s, m_owedActivity}, {u"kept"_s, m_undo.isKept()}};
}

#include "nglook.moc"
