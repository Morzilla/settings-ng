/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "nghome.h"
#include "computerparts.h"
#include "kcmmetadatahelpers.h"
#include "lookundo.h"
#include "ngcategories.h"
#include "themes.h"

#include <KDesktopFile>
#include <KDirWatch>
#include <KConfigGroup>
#include <KSharedConfig>
#include <KFileUtils>
#include <KJsonUtils>
#include <KPluginFactory>
#include <KPluginMetaData>
#include <KUser>

#include <PlasmaActivities/Stats/ResultSet>
#include <PlasmaActivities/Stats/Terms>

#include <QCoreApplication>
#include <QDateTime>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusReply>
#include <QFile>
#include <QHash>
#include <QProcess>
#include <QSet>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>

K_PLUGIN_CLASS_WITH_JSON(NgHome, "kcm_ngsettingshome.json")

namespace
{
// the colour of each category's tile (as in the mock-up of 2026-12-21)
QString tintOf(const QString &category)
{
    static const QHash<QString, QString> tints = {
        {QStringLiteral("ng-network"), QStringLiteral("#3f8fd9")},  {QStringLiteral("ng-display"), QStringLiteral("#6a5ad8")},
        {QStringLiteral("ng-sound"), QStringLiteral("#d9772f")},    {QStringLiteral("ng-appearance"), QStringLiteral("#c2509a")},
        {QStringLiteral("ng-windows"), QStringLiteral("#4a55c9")},  {QStringLiteral("ng-devices"), QStringLiteral("#7085b0")},
        {QStringLiteral("ng-apps"), QStringLiteral("#2f9e6a")},     {QStringLiteral("ng-privacy"), QStringLiteral("#b04848")},
        {QStringLiteral("ng-system"), QStringLiteral("#8583a8")},
    };
    return tints.value(category, QStringLiteral("#8583a8"));
}

// the names of our categories, in the user's language, from their files
QHash<QString, QString> categoryNames()
{
    QHash<QString, QString> names;
    const QStringList dirs = QStandardPaths::locateAll(QStandardPaths::AppDataLocation, QStringLiteral("categories"), QStandardPaths::LocateDirectory);
    const QStringList files = KFileUtils::findAllUniqueFiles(dirs, QStringList(QStringLiteral("*.desktop")));
    for (const QString &file : files) {
        const KDesktopFile desktop(file);
        names.insert(desktop.desktopGroup().readEntry("X-KDE-System-Settings-Category"), desktop.readName());
    }
    return names;
}
}

NgHome::NgHome(QObject *parent, const KPluginMetaData &data)
    : KQuickConfigModule(parent, data)
{
    setButtons(NoAdditionalButton);
    // (it may come before there is a page to open it)
    connect(this, &NgHome::activationRequested, this, [this](const QVariantList &args) {
        m_wantedPath = args.value(0).toString();
        Q_EMIT wanted();
    });
    const QHash<QString, QString> names = categoryNames();
    // (the same pages as the program itself lists: not those of a phone, nor those the administrator forbids)
    const QList<KPluginMetaData> plugins = findKCMsMetaData(SystemSettings);
    QSet<QString> seen;
    for (const KPluginMetaData &plugin : plugins) {
        const QString id = plugin.pluginId();
        if (seen.contains(id)) {
            continue;
        }
        seen.insert(id);
        if (plugin.isHidden() || id == QLatin1String("kcm_landingpage") || id == QLatin1String("kcm_ngsettingshome")) {
            continue;
        }
        const NgCategories::Place place = NgCategories::placeOf(plugin);
        if (place.category == QLatin1String("ng-hidden")) {
            continue; // (a page Settings NG has redrawn in one of its own)
        }
        QVariantMap page;
        page.insert(QStringLiteral("id"), id);
        page.insert(QStringLiteral("description"), plugin.description());
        // (in English and in the user's language, as in the sidebar's search; and the names KDE gives it, where we have another)
        page.insert(QStringLiteral("keywords"),
                    QString(plugin.name() + QLatin1Char(' ') + plugin.rawData().value(QStringLiteral("KPlugin")).toObject().value(QStringLiteral("Name")).toString() + QLatin1Char(' ')
                            + plugin.value(QStringLiteral("X-KDE-Keywords"), QString()) + QLatin1Char(' ')
                            + KJsonUtils::readTranslatedString(plugin.rawData(), QStringLiteral("X-KDE-Keywords"))));
        page.insert(QStringLiteral("category"), names.value(place.category, place.category));
        page.insert(QStringLiteral("tint"), tintOf(place.category));
        page.insert(QStringLiteral("advanced"), NgCategories::isAdvanced(id));
        m_all.append({.plugin = plugin, .words = page});
    }
    // (a battery or a touchpad that comes or goes; several pages may answer together)
    m_gatherSoon.setSingleShot(true);
    m_gatherSoon.setInterval(0);
    connect(&m_gatherSoon, &QTimer::timeout, this, &NgHome::gatherPages);
    connect(ComputerParts::self(), &ComputerParts::changed, &m_gatherSoon, qOverload<>(&QTimer::start));
    gatherPages();
    // (once the page is there: they are plugins to load)
    QTimer::singleShot(0, this, [this] {
        for (Page &page : m_all) {
            if (page.plugin.value(QStringLiteral("X-KDE-System-Settings-Uses-ModuleData"), false)) {
                page.data = loadModuleData(page.plugin);
                if (page.data) {
                    page.data->setParent(this);
                    connect(page.data, &KCModuleData::relevantChanged, &m_gatherSoon, qOverload<>(&QTimer::start));
                }
            }
        }
        gatherPages();
    });
    QSet<QString> ids;
    for (const Page &page : std::as_const(m_all)) {
        ids.insert(page.plugin.pluginId());
    }
    m_attention = new Attention(ids, this);
    connect(m_attention, &Attention::factsChanged, this, &NgHome::factsChanged);
    readFrequent();

    // (the look may be changed elsewhere: from the panel, or on its page)
    m_lookSeen = NgThemes::mode();
    m_lookSoon.setSingleShot(true);
    m_lookSoon.setInterval(200);
    connect(&m_lookSoon, &QTimer::timeout, this, [this] {
        if (const QString now = look(); m_lookWanted.isEmpty() && now != m_lookSeen) {
            // (what is told of the last choice made here is no longer about how it is now)
            m_lookChangedHere = false;
            m_lookReplaced.clear();
            m_lookFailure.clear();
            Q_EMIT lookChanged();
        }
    });
    connect(this, &NgHome::lookChanged, this, [this] {
        m_lookSeen = look();
    });
    auto *watch = new KDirWatch(this);
    watch->addFile(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/kdeglobals"));
    connect(watch, &KDirWatch::dirty, &m_lookSoon, qOverload<>(&QTimer::start));
    connect(watch, &KDirWatch::created, &m_lookSoon, qOverload<>(&QTimer::start));
}

void NgHome::gatherPages()
{
    const ComputerParts &parts = *ComputerParts::self();
    QVariantList pages;
    for (const Page &page : std::as_const(m_all)) {
        const QString id = page.plugin.pluginId();
        if ((page.data && !page.data->isRelevant()) || (id == QLatin1String("kcm_kwintouchscreen") && !parts.touchscreen())) {
            continue;
        }
        QVariantMap words = page.words;
        const QString name = NgCategories::nameOf(id, parts.has());
        const QString icon = NgCategories::iconOf(id, parts.has());
        words.insert(QStringLiteral("name"), name.isEmpty() ? page.plugin.name() : name);
        words.insert(QStringLiteral("icon"), icon.isEmpty() ? page.plugin.iconName() : icon);
        pages.append(words);
    }
    if (pages != m_pages) {
        m_pages = pages;
        if (m_topPages) {
            m_topPages->setAll(pages);
        }
        Q_EMIT pagesChanged();
    }
}

QVariantList NgHome::pages() const
{
    return m_pages;
}

QStringList NgHome::frequent() const
{
    return m_frequent;
}

QString NgHome::userName() const
{
    const KUser user;
    const QString full = user.property(KUser::FullName).toString();
    return full.isEmpty() ? user.loginName() : full;
}

QString NgHome::systemLine() const
{
    // the distribution's name, as os-release gives it, and Plasma's version
    QString name;
    QFile osRelease(QStringLiteral("/etc/os-release"));
    if (osRelease.open(QIODevice::ReadOnly)) {
        while (!osRelease.atEnd()) {
            const QString line = QString::fromUtf8(osRelease.readLine()).trimmed();
            if (line.startsWith(QLatin1String("NAME="))) {
                name = line.mid(5).remove(QLatin1Char('"'));
            } else if (line.startsWith(QLatin1String("VERSION_ID="))) {
                name += QLatin1Char(' ') + line.mid(11).remove(QLatin1Char('"'));
            }
        }
    }
    return name + QStringLiteral(" · Plasma ") + QStringLiteral(PROJECT_VERSION);
}

void NgHome::open(const QString &pluginId)
{
    // the program is unique: started again with a page, the window that is open shows it
    QProcess::startDetached(QCoreApplication::applicationFilePath(), {pluginId});
}

void NgHome::refresh()
{
    readFrequent();
    check();
    // (those that nobody has asked for yet read by themselves when they are made)
    if (m_computer) {
        m_computer->refresh();
    }
    if (m_network) {
        m_network->refresh();
    }
    if (m_brightness) {
        m_brightness->refresh();
    }
    if (m_night) {
        m_night->refresh();
    }
    if (m_silence) {
        m_silence->refresh();
    }
    if (m_changes) {
        m_changes->refresh();
    }
    if (m_topPages) {
        m_topPages->refresh();
    }
}

QVariantMap NgHome::facts() const
{
    return m_attention->facts();
}

void NgHome::check()
{
    m_attention->check();
}

bool NgHome::historyOn() const
{
    const auto *bus = QDBusConnection::sessionBus().interface();
    return bus && bus->isServiceRegistered(QStringLiteral("org.ng.settings.history")).value();
}

QString NgHome::takeWanted()
{
    return std::exchange(m_wantedPath, {});
}

void NgHome::readFrequent()
{
    using namespace KActivities::Stats;
    using namespace KActivities::Stats::Terms;
    QStringList found;
    const ResultSet results(AllResources | Agent(QStringLiteral("org.kde.systemsettings")) | HighScoredFirst | Limit(12));
    for (const ResultSet::Result &result : results) {
        QString id = QUrl(result.resource()).path().remove(QLatin1String(".desktop"));
        // (KDE's pages that Settings NG has redrawn count as its own)
        if (id == QLatin1String("kcm_kscreen")) {
            id = QStringLiteral("kcm_ngscreens");
        } else if (id == QLatin1String("kcm_pulseaudio") || id == QLatin1String("kcm_soundtheme")) {
            id = QStringLiteral("kcm_ngsound");
        } else if (id == QLatin1String("kcm_networkmanagement")) {
            id = QStringLiteral("kcm_ngnetwork");
        } else if (id == QLatin1String("kcm_lookandfeel")) {
            id = QStringLiteral("kcm_nglook");
        } else if (id == QLatin1String("kcm_bluetooth")) {
            id = QStringLiteral("kcm_ngbluetooth");
        } else if (id == QLatin1String("kcm_mouse") || id == QLatin1String("kcm_touchpad")) {
            id = QStringLiteral("kcm_ngpointer");
        } else if (id == QLatin1String("kcm_keyboard")) {
            id = QStringLiteral("kcm_ngkeyboard");
        } else if (id == QLatin1String("kcm_powerdevilprofilesconfig")) {
            id = QStringLiteral("kcm_ngpower");
        } else if (id == QLatin1String("kcm_nightlight")) { // (not kcm_nighttime: the place and the length of the change are only there)
            id = QStringLiteral("kcm_ngnight");
        } else if (id == QLatin1String("kcm_screenlocker")) {
            id = QStringLiteral("kcm_nglock");
        } else if (id == QLatin1String("kcm_notifications")) {
            id = QStringLiteral("kcm_ngnotifications");
        } else if (id == QLatin1String("kcm_componentchooser")) {
            id = QStringLiteral("kcm_ngapps");
        } else if (id == QLatin1String("kcm_access")) {
            id = QStringLiteral("kcm_ngaccess");
        } else if (id == QLatin1String("kcm_autostart") || id == QLatin1String("kcm_smserver")) {
            id = QStringLiteral("kcm_ngsession");
        } else if (id == QLatin1String("kcm_clock")) {
            id = QStringLiteral("kcm_ngclock");
        } else if (id == QLatin1String("kcm_workspace") || id == QLatin1String("kcm_kwinoptions") || id == QLatin1String("kcm_kwin_virtualdesktops")
                   || id == QLatin1String("kcm_kwinscreenedges") || id == QLatin1String("kcm_kwintabbox")) {
            id = QStringLiteral("kcm_ngwindows");
        }
        bool known = false;
        for (const QVariant &page : std::as_const(m_pages)) {
            known = known || page.toMap().value(QStringLiteral("id")).toString() == id;
        }
        if (known && !found.contains(id)) {
            found.append(id);
        }
        if (found.size() == 6) {
            break;
        }
    }
    if (found != m_frequent) {
        m_frequent = found;
        if (m_topPages) {
            m_topPages->setFrequent(found);
        }
        Q_EMIT frequentChanged();
    }
}

// (the same choice as on the page "Look": pages/look)
QString NgHome::look() const
{
    // (seen as chosen from the click)
    return m_lookWanted.isEmpty() ? NgThemes::mode() : m_lookWanted;
}

QString NgHome::lightPreview() const
{
    return QUrl::fromLocalFile(NgThemes::theme(NgThemes::pair(NgThemes::installed()).light).preview).toString();
}

QString NgHome::darkPreview() const
{
    return QUrl::fromLocalFile(NgThemes::theme(NgThemes::pair(NgThemes::installed()).dark).preview).toString();
}

Attention *NgHome::attention()
{
    return m_attention;
}

Computer *NgHome::computer()
{
    if (!m_computer) {
        m_computer = new Computer(this);
    }
    return m_computer;
}

NetLink *NgHome::network()
{
    if (!m_network) {
        m_network = new NetLink(this);
    }
    return m_network;
}

Brightness *NgHome::brightness()
{
    if (!m_brightness) {
        m_brightness = new Brightness(this);
    }
    return m_brightness;
}

NightLight *NgHome::night()
{
    if (!m_night) {
        m_night = new NightLight(this);
        // (it is one of the checks: turned on or off here or elsewhere, what there is to put right is another)
        connect(m_night, &NightLight::changed, this, [this, was = std::optional<bool>()]() mutable {
            if (const bool on = m_night->on(); m_night->state() == QLatin1String("here") && !m_night->changing() && was != on) {
                if (std::exchange(was, on)) {
                    check();
                }
            }
        });
    }
    return m_night;
}

Silence *NgHome::silence()
{
    if (!m_silence) {
        m_silence = new Silence(this);
        m_silence->refresh();
    }
    return m_silence;
}

RecentChanges *NgHome::changes()
{
    if (!m_changes) {
        m_changes = new RecentChanges(this);
        // (it may have been one of the things checked)
        connect(m_changes, &RecentChanges::answered, this, [this] {
            QTimer::singleShot(600, this, &NgHome::check);
        });
    }
    return m_changes;
}

TopPages *NgHome::topPages()
{
    if (!m_topPages) {
        m_topPages = new TopPages(m_pages, this);
        m_topPages->setFrequent(m_frequent);
    }
    return m_topPages;
}

Reading *NgHome::reading()
{
    if (!m_reading) {
        m_reading = new Reading(this);
    }
    return m_reading;
}

SecondScreen *NgHome::secondScreen()
{
    if (!m_secondScreen) {
        m_secondScreen = new SecondScreen(this);
    }
    return m_secondScreen;
}

BatterySaver *NgHome::batterySaver()
{
    if (!m_batterySaver) {
        m_batterySaver = new BatterySaver(this);
    }
    return m_batterySaver;
}

bool NgHome::lookChangedHere() const
{
    return m_lookChangedHere;
}

QStringList NgHome::lookReplaced() const
{
    return m_lookReplaced;
}

QString NgHome::lookFailure() const
{
    return m_lookFailure;
}

void NgHome::setLook(const QString &look)
{
    if (!m_lookWanted.isEmpty()) {
        m_lookNext = look;
        return;
    }
    const bool unfinished = LookUndo::ofUser().pending().has_value();
    if (!unfinished && look == NgThemes::mode()) {
        return;
    }
    m_lookWanted = look;
    m_lookChangedHere = false;
    m_lookReplaced.clear();
    m_lookFailure.clear();
    Q_EMIT lookChanged();
    if (unfinished) {
        endLook(0);
    } else {
        changeLook(look);
    }
}

void NgHome::endLook(int waited)
{
    constexpr int Pause = 350;
    constexpr int Quiet = 2500; // (who follows a change writes a little after it)
    LookUndo undo = LookUndo::ofUser();
    const auto pending = undo.pending();
    const bool old = pending && QDateTime::currentMSecsSinceEpoch() - pending->time > 6000;
    if (pending && (NgThemes::isWorking() || (!old && waited < Quiet))) {
        QTimer::singleShot(Pause, this, [this, waited = NgThemes::isWorking() ? 0 : waited + Pause] {
            endLook(waited);
        });
        return;
    }
    if (pending) {
        const LookUndo::Shot now = undo.shot();
        if (LookUndo::isDone(*pending, now)) {
            // (whether the wallpapers changed is not known here: the undo looks before it puts one back)
            undo.record(pending->kind, pending->name, pending->before, now, pending->layout ? pending->wallpapers : LookUndo::Wallpapers(), pending->layout,
                        NgThemes::replaced(pending->own), pending->activity, pending->unknown);
        } else {
            undo.drop();
        }
    }
    if (m_lookWanted == NgThemes::mode()) {
        restLook();
    } else {
        changeLook(m_lookWanted);
    }
}

void NgHome::changeLook(const QString &look)
{
    // (the way back is noted for the page "Look", which offers it: also when this page is left at once)
    const NgThemes::Pair pair = NgThemes::pair(NgThemes::installed());
    const NgThemes::Theme theme = look == QLatin1String("auto") ? NgThemes::Theme() : NgThemes::theme(look == QLatin1String("dark") ? pair.dark : pair.light);
    LookUndo undo = LookUndo::ofUser();
    LookUndo::Pending pending;
    pending.kind = QStringLiteral("mode");
    pending.name = theme.name;
    pending.own = NgThemes::ownParts();
    pending.expected = LookUndo::expectedOf(theme.id, theme.parts.value(QStringLiteral("colours")));
    if (!undo.begin(pending)) {
        m_lookFailure = QStringLiteral("journal");
        restLook();
        return;
    }
    NgThemes::setMode(look, this, [this](bool well) {
        // (KWin, and Plasma for the theme of the hour, write a little later)
        QTimer::singleShot(2500, this, [this, well] {
            noteLook(well);
        });
    });
}

void NgHome::noteLook(bool well)
{
    LookUndo undo = LookUndo::ofUser();
    if (const auto pending = undo.pending()) {
        // (also when it did not go well: half of it may have been done, and can be taken back too)
        const QStringList replaced = NgThemes::replaced(pending->own);
        m_lookChangedHere = undo.record(pending->kind, pending->name, pending->before, undo.shot(), {}, false, replaced);
        m_lookReplaced = m_lookChangedHere ? replaced : QStringList();
    }
    if (!well) {
        m_lookFailure = QStringLiteral("apply");
    }
    restLook();
}

void NgHome::restLook()
{
    m_lookWanted.clear();
    Q_EMIT lookChanged();
    if (const QString next = std::exchange(m_lookNext, QString()); !next.isEmpty()) {
        setLook(next);
    }
}

#include "nghome.moc"
