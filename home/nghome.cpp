/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "nghome.h"
#include "checks.h"
#include "ngcategories.h"

#include <KDesktopFile>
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
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusReply>
#include <QFile>
#include <QHash>
#include <QProcess>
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
        {QStringLiteral("ng-windows"), QStringLiteral("#4a55c9")},  {QStringLiteral("ng-devices"), QStringLiteral("#5a6b8c")},
        {QStringLiteral("ng-apps"), QStringLiteral("#2f9e6a")},     {QStringLiteral("ng-privacy"), QStringLiteral("#b04848")},
        {QStringLiteral("ng-system"), QStringLiteral("#5d5f7a")},
    };
    return tints.value(category, QStringLiteral("#5d5f7a"));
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
    const QHash<QString, QString> names = categoryNames();
    const QList<KPluginMetaData> plugins = KPluginMetaData::findPlugins(QStringLiteral("plasma/kcms/systemsettings"));
    for (const KPluginMetaData &plugin : plugins) {
        const QString id = plugin.pluginId();
        if (plugin.isHidden() || id == QLatin1String("kcm_landingpage") || id == QLatin1String("kcm_ngsettingshome")) {
            continue;
        }
        const NgCategories::Place place = NgCategories::placeOf(plugin);
        if (place.category == QLatin1String("ng-hidden")) {
            continue; // (a page Settings NG has redrawn in one of its own)
        }
        QVariantMap page;
        page.insert(QStringLiteral("id"), id);
        const QString ngName = NgCategories::nameOf(id);
        page.insert(QStringLiteral("name"), ngName.isEmpty() ? plugin.name() : ngName);
        page.insert(QStringLiteral("description"), plugin.description());
        // (in English and in the user's language, as in the sidebar's search)
        page.insert(QStringLiteral("keywords"),
                    QString(plugin.value(QStringLiteral("X-KDE-Keywords"), QString()) + QLatin1Char(' ')
                            + KJsonUtils::readTranslatedString(plugin.rawData(), QStringLiteral("X-KDE-Keywords"))));
        page.insert(QStringLiteral("icon"), plugin.iconName());
        page.insert(QStringLiteral("category"), names.value(place.category, place.category));
        page.insert(QStringLiteral("tint"), tintOf(place.category));
        m_pages.append(page);
    }
    readFrequent();
    readNightLight();
    QDBusConnection::sessionBus().connect(QStringLiteral("org.kde.KWin"),
                                          QStringLiteral("/org/kde/KWin/NightLight"),
                                          QStringLiteral("org.freedesktop.DBus.Properties"),
                                          QStringLiteral("PropertiesChanged"),
                                          this,
                                          SLOT(refresh()));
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

bool NgHome::nightLight() const
{
    return m_nightLight;
}

void NgHome::open(const QString &pluginId)
{
    // the program is unique: started again with a page, the window that is open shows it
    QProcess::startDetached(QCoreApplication::applicationFilePath(), {pluginId});
}

void NgHome::refresh()
{
    readFrequent();
    readNightLight();
    check();
}

QVariantMap NgHome::facts() const
{
    return m_facts;
}

void NgHome::check()
{
    if (m_checking) {
        m_checkAgain = true;
        return;
    }
    m_checking = true;
    NgChecks::read(this, [this](const QVariantMap &facts) {
        m_checking = false;
        if (facts != m_facts) {
            m_facts = facts;
            Q_EMIT factsChanged();
        }
        if (m_checkAgain) {
            m_checkAgain = false;
            check();
        }
    });
}

bool NgHome::historyOn() const
{
    const auto *bus = QDBusConnection::sessionBus().interface();
    return bus && bus->isServiceRegistered(QStringLiteral("org.ng.settings.history")).value();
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
        } else if (id == QLatin1String("kcm_pulseaudio")) {
            id = QStringLiteral("kcm_ngsound");
        } else if (id == QLatin1String("kcm_networkmanagement")) {
            id = QStringLiteral("kcm_ngnetwork");
        } else if (id == QLatin1String("kcm_bluetooth")) {
            id = QStringLiteral("kcm_ngbluetooth");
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
        Q_EMIT frequentChanged();
    }
}

void NgHome::readNightLight()
{
    QDBusInterface nightLight(QStringLiteral("org.kde.KWin"), QStringLiteral("/org/kde/KWin/NightLight"), QStringLiteral("org.kde.KWin.NightLight"));
    const bool running = nightLight.isValid() && nightLight.property("running").toBool();
    if (running != m_nightLight) {
        m_nightLight = running;
        Q_EMIT nightLightChanged();
    }
}

namespace
{
bool lookInstalled(const QString &id)
{
    return !QStandardPaths::locate(QStandardPaths::GenericDataLocation, QStringLiteral("plasma/look-and-feel/") + id + QStringLiteral("/metadata.json")).isEmpty();
}

QString previewOf(const QString &id)
{
    const QString file = QStandardPaths::locate(QStandardPaths::GenericDataLocation, QStringLiteral("plasma/look-and-feel/") + id + QStringLiteral("/contents/previews/preview.png"));
    return file.isEmpty() ? QString() : QUrl::fromLocalFile(file).toString();
}

KConfigGroup kdeGroup()
{
    return KSharedConfig::openConfig(QStringLiteral("kdeglobals"))->group(QStringLiteral("KDE"));
}
}

// the light and the dark theme of the choice: the ones set for the automatic switch, else Breeze NG Aurora's, else
// Breeze's
QString NgHome::lightPackage() const
{
    const QString set = kdeGroup().readEntry("DefaultLightLookAndFeel", QString());
    if (!set.isEmpty() && lookInstalled(set)) {
        return set;
    }
    return lookInstalled(QStringLiteral("org.morzilla.breezeng.aurora.light")) ? QStringLiteral("org.morzilla.breezeng.aurora.light") : QStringLiteral("org.kde.breeze.desktop");
}

QString NgHome::darkPackage() const
{
    const QString set = kdeGroup().readEntry("DefaultDarkLookAndFeel", QString());
    if (!set.isEmpty() && lookInstalled(set)) {
        return set;
    }
    return lookInstalled(QStringLiteral("org.morzilla.breezeng.aurora")) ? QStringLiteral("org.morzilla.breezeng.aurora") : QStringLiteral("org.kde.breezedark.desktop");
}

QString NgHome::look() const
{
    KSharedConfig::openConfig(QStringLiteral("kdeglobals"))->reparseConfiguration();
    const KConfigGroup group = kdeGroup();
    if (group.readEntry("AutomaticLookAndFeel", false)) {
        return QStringLiteral("auto");
    }
    const QString current = group.readEntry("LookAndFeelPackage", QString());
    return current == lightPackage() ? QStringLiteral("light") : current == darkPackage() ? QStringLiteral("dark") : QString();
}

QString NgHome::lightPreview() const
{
    return previewOf(lightPackage());
}

QString NgHome::darkPreview() const
{
    return previewOf(darkPackage());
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

void NgHome::setLook(const QString &look)
{
    KConfigGroup group = kdeGroup();
    if (look == QLatin1String("auto")) {
        // (Plasma switches between the two by itself, with the time of day)
        group.writeEntry("DefaultLightLookAndFeel", lightPackage(), KConfig::Notify);
        group.writeEntry("DefaultDarkLookAndFeel", darkPackage(), KConfig::Notify);
        group.writeEntry("AutomaticLookAndFeel", true, KConfig::Notify);
        group.sync();
    } else {
        group.writeEntry("AutomaticLookAndFeel", false, KConfig::Notify);
        group.sync();
        QProcess::startDetached(QStringLiteral("plasma-apply-lookandfeel"), {QStringLiteral("-a"), look == QLatin1String("dark") ? darkPackage() : lightPackage()});
    }
    QTimer::singleShot(1500, this, &NgHome::lookChanged);
    Q_EMIT lookChanged();
}

#include "nghome.moc"
