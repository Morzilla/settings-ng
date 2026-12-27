/*
    SPDX-FileCopyrightText: 2019 Roman Gilg <subdiff@gmail.com>
    SPDX-FileCopyrightText: 2026 Morzilla

    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "kcm.h"

#include "config_handler.h"
#include "globalscalesettings.h"
#include "kcm_screen_debug.h"
#include "kwincompositing_setting.h"
#include "output_model.h"
#include "places.h"
#include "screennames.h"
#include "uses.h"
#include "wayback.h"

#include <KScreen/ConfigMonitor>
#include <KScreen/EDID>
#include <KScreen/GetConfigOperation>
#include <KScreen/Mode>
#include <KScreen/SetConfigOperation>

#include <KPluginFactory>

#include <QCoreApplication>
#include <QDateTime>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <QLocale>
#include <QStandardPaths>

#include <algorithm>

K_PLUGIN_CLASS_WITH_JSON(KCMKScreen, "kcm_ngscreens.json")

using namespace Qt::StringLiterals;
using Capability = KScreen::Output::Capability;

namespace
{
constexpr int TrySeconds = 15;
const QString Guard = u"ng-settings-screens-guard"_s;

// what a screen says of who made it, and its model: KWin's word, that the home goes by too; or else its own
std::pair<QString, QString> makerOf(const KScreen::OutputPtr &output)
{
    if (!output) {
        return {};
    }
    const KScreen::Edid *edid = output->edid();
    const bool known = edid && edid->isValid();
    return {output->vendor().isEmpty() && known ? edid->vendor() : output->vendor(), output->model().isEmpty() && known ? edid->name() : output->model()};
}

// the settings that are only a role of the model
int roleOf(const QString &setting)
{
    static const QHash<QString, int> roles{
        {u"on"_s, OutputModel::EnabledRole},
        {u"size"_s, OutputModel::ResolutionIndexRole},
        {u"rate"_s, OutputModel::RefreshRateIndexRole},
        {u"scale"_s, OutputModel::ScaleRole},
        {u"rotation"_s, OutputModel::RotationRole},
        {u"autoRotate"_s, OutputModel::AutoRotateRole},
        {u"overscan"_s, OutputModel::OverscanRole},
        {u"vrr"_s, OutputModel::VrrPolicyRole},
        {u"range"_s, OutputModel::RgbRangeRole},
        {u"hdr"_s, OutputModel::HdrRole},
        {u"source"_s, OutputModel::ColorProfileSource},
        {u"icc"_s, OutputModel::IccProfileRole},
        {u"hdrSource"_s, OutputModel::HdrColorProfileSourceRole},
        {u"hdrIcc"_s, OutputModel::HdrIccProfileRole},
        {u"gamut"_s, OutputModel::SdrGamutWideness},
        {u"brightness"_s, OutputModel::BrightnessRole},
        {u"autoBrightness"_s, OutputModel::AutoBrightnessRole},
        {u"ddc"_s, OutputModel::DdcCiAllowedRole},
        {u"power"_s, OutputModel::ColorPowerPreference},
        {u"bits"_s, OutputModel::MaxBitsPerColorRole},
        {u"edr"_s, OutputModel::EdrPolicyRole},
        {u"sharpness"_s, OutputModel::SharpnessRole},
        {u"abm"_s, OutputModel::AbmLevelRole},
    };
    return roles.value(setting, -1);
}

bool isGeometry(const QString &setting)
{
    return setting == "on"_L1 || setting == "size"_L1 || setting == "scale"_L1 || setting == "rotation"_L1 || setting == "copyOf"_L1;
}
}

KCMKScreen::KCMKScreen(QObject *parent, const KPluginMetaData &data)
    : KQuickConfigModule(parent, data)
{
    setButtons(NoAdditionalButton);

    m_send.setSingleShot(true);
    connect(&m_send, &QTimer::timeout, this, &KCMKScreen::send);
    m_settle.setSingleShot(true);
    connect(&m_settle, &QTimer::timeout, this, [this] {
        adopt();
    });
    connect(KScreen::ConfigMonitor::instance(), &KScreen::ConfigMonitor::configurationChanged, this, [this] {
        if (!m_settle.isActive()) {
            m_settle.start(60);
        }
    });

    // (they are kept by the program for as long as it runs)
    GlobalScaleSettings::self()->sharedConfig()->reparseConfiguration();
    GlobalScaleSettings::self()->load();
    KWinCompositingSetting::self()->sharedConfig()->reparseConfiguration();
    KWinCompositingSetting::self()->load();

    read();
    readLid();
}

// (a trial that is going on: its guard hears the end of the pipe, and puts all back)
KCMKScreen::~KCMKScreen()
{
    if (m_trial && m_trial->guard) {
        m_trial->guard->disconnect(this);
    }
}

// How things are

void KCMKScreen::read()
{
    auto *op = new KScreen::GetConfigOperation(KScreen::GetConfigOperation::NoOptions, this);
    connect(op, &KScreen::GetConfigOperation::finished, this, [this](KScreen::ConfigOperation *op) {
        const auto config = qobject_cast<KScreen::GetConfigOperation *>(op)->config();
        m_broken = op->hasError() || !config;
        if (m_broken) {
            qCWarning(KSCREEN_KCM) << "the screens cannot be read:" << op->errorString();
            publish();
            return;
        }
        m_seen = config;
        KScreen::ConfigMonitor::instance()->addConfig(m_seen);
        adopt(true);
    });
}

void KCMKScreen::retry()
{
    m_broken = false;
    Q_EMIT screensChanged();
    read();
}

bool KCMKScreen::isBusy() const
{
    return m_held || m_sending || m_send.isActive() || (m_trial && !m_trial->until && !m_trial->back);
}

// "fresh": it has just been read, not only heard of
void KCMKScreen::adopt(bool fresh)
{
    if (!m_seen || (m_stale && !fresh)) {
        return;
    }
    if (m_stale && m_sending) {
        QTimer::singleShot(150, this, &KCMKScreen::read);
        return;
    }
    const NgScreens::State seen = NgScreens::stateOf(m_seen);
    const bool samePlugs = seen.keys() == m_real.keys() && std::equal(seen.cbegin(), seen.cend(), m_real.cbegin(), [](const auto &one, const auto &other) {
                               return one.value(u"uuid"_s) == other.value(u"uuid"_s);
                           });
    if (samePlugs && isBusy() && !m_stale) {
        // (when that is done it is looked at again)
        m_settle.start(250);
        return;
    }
    if (!samePlugs) {
        // what was asked of the ones that were there before is not asked of these
        m_send.stop();
        m_held = false;
        if (!m_steps.isEmpty()) {
            m_steps.removeIf([](const Step &step) {
                return !step.own;
            });
            Q_EMIT undoableChanged();
        }
        if (m_trial && !isExpected(seen)) {
            m_trial->unplugged = true;
            giveBack();
        }
    }
    auto handler = std::make_unique<ConfigHandler>();
    handler->setConfig(m_seen->clone());
    m_handler = std::move(handler);
    m_real = seen;
    m_mine.clear();
    m_stale = false;
    ++m_reading;

    // an undo is offered only while things are as it left them
    if (!m_steps.isEmpty() && !m_steps.last().own && !m_trial) {
        Step &last = m_steps.last();
        if (m_own) {
            // (as they have become: the system may have rounded a size)
            last.after = NgScreens::pick(last.after, seen);
            if (NgScreens::difference(last.before, seen).isEmpty()) {
                m_steps.removeLast();
            }
            Q_EMIT undoableChanged();
        } else if (!NgScreens::holds(last.after, seen)) {
            m_steps.removeIf([](const Step &step) {
                return !step.own;
            });
            Q_EMIT undoableChanged();
        }
    }
    m_own = false;
    if (m_rest && !m_trial) {
        // (one can still do it by hand)
        Step rest = *std::exchange(m_rest, std::nullopt);
        rest.before = NgScreens::difference(rest.before, seen);
        rest.after = NgScreens::pick(rest.before, seen);
        if (!rest.before.isEmpty()) {
            record(rest, false);
            m_sinceStep.invalidate();
        }
    }

    if (m_real.contains(m_lost)) {
        m_chosen = m_lost;
        m_lost.clear();
    } else if (!m_real.contains(m_chosen)) {
        const auto main = NgScreens::mainOf(m_handler->config());
        m_lost = m_chosen;
        m_chosen = main ? main->name() : m_real.isEmpty() ? QString() : m_real.firstKey();
    }
    publish();
}

// A screen that is turned off may go away as if it was unplugged, and come back
bool KCMKScreen::isExpected(const NgScreens::State &seen) const
{
    const auto turnedOff = [this](const QString &name) {
        return m_trial->was.value(name).value(u"on"_s).toBool();
    };
    const QStringList before = m_real.keys();
    const QStringList now = seen.keys();
    return std::all_of(before.cbegin(), before.cend(), [&](const QString &name) {
        return (now.contains(name) && seen.value(name).value(u"uuid"_s) == m_real.value(name).value(u"uuid"_s)) || turnedOff(name);
    }) && std::all_of(now.cbegin(), now.cend(), [&](const QString &name) {
        return before.contains(name) || turnedOff(name);
    });
}

// What the system has told, and what was asked of it since (the answer comes a little later)
KScreen::ConfigPtr KCMKScreen::fresh() const
{
    const auto config = m_seen->clone();
    NgScreens::assign(config, m_mine);
    return config;
}

// The page shows what is asked for, not how things are: what it says is not to be believed until it has looked again
void KCMKScreen::lookAgain()
{
    m_stale = true;
    m_again = false;
    m_send.stop();
    QTimer::singleShot(150, this, &KCMKScreen::read);
}

void KCMKScreen::publish()
{
    m_screens.clear();
    if (m_handler) {
        for (int row = 0; row < m_handler->outputModel()->rowCount(); ++row) {
            m_screens.append(describe(row));
        }
        std::stable_sort(m_screens.begin(), m_screens.end(), [](const QVariant &a, const QVariant &b) {
            return a.toMap().value(u"number"_s).toInt() < b.toMap().value(u"number"_s).toInt();
        });
        // what they are called: as in the home (see screennames.h)
        QList<NgScreenNames::Screen> known;
        for (const QVariant &screen : std::as_const(m_screens)) {
            const auto one = output(screen.toMap().value(u"name"_s).toString());
            const auto [vendor, model] = makerOf(one);
            known.append({one ? one->name() : QString(), vendor, model, one ? one->sizeMm() : QSize(), screen.toMap().value(u"internal"_s).toBool()});
        }
        const QList<NgScreenNames::Name> names = NgScreenNames::partsOf(known, QLocale().language() == QLocale::Italian);
        QVariantList named;
        for (qsizetype i = 0; i < m_screens.size(); ++i) {
            QVariantMap map = m_screens[i].toMap();
            map.insert(u"title"_s, names[i].whole());
            map.insert(u"plain"_s, names[i].plain);
            map.insert(u"apart"_s, names[i].apart);
            named.append(map);
        }
        m_screens = named;
    }
    Q_EMIT screensChanged();
}

QVariantMap KCMKScreen::describe(int row) const
{
    OutputModel *model = m_handler->outputModel();
    const QModelIndex index = model->index(row, 0);
    const auto get = [&index](int role) {
        return index.data(role);
    };
    const auto config = m_handler->config();
    const auto output = this->output(get(OutputModel::OutputNameRole).toString());
    if (!output) {
        return {};
    }
    const auto has = [&output](Capability capability) {
        return output->capabilities().testFlag(capability);
    };
    const auto [vendor, modelName] = makerOf(output);
    const NgScreenNames::Plug plug = NgScreenNames::plugOf(output->name());
    const QSize size = config->logicalSizeForOutputInt(*output);

    QVariantList sizes;
    const auto preferred = output->preferredMode();
    const QVariantList allSizes = get(OutputModel::ResolutionSizesRole).toList();
    for (qsizetype i = 0; i < allSizes.size(); ++i) {
        const QSize one = allSizes.at(i).toSize();
        sizes.append(QVariantMap{
            {u"index"_s, i},
            {u"width"_s, one.width()},
            {u"height"_s, one.height()},
            {u"shape"_s, NgScreenNames::shapeOf(one)},
            {u"best"_s, preferred && preferred->size() == one},
        });
    }
    QStringList copies;
    const auto connected = config->connectedOutputs();
    for (const auto &other : connected) {
        if (other->isEnabled() && other->replicationSource() == output->id()) {
            copies.append(other->name());
        }
    }
    const auto source = output->replicationSource() ? config->output(output->replicationSource()) : KScreen::OutputPtr();
    const auto main = NgScreens::mainOf(config);
    const bool accurate = output->colorPowerPreference() == KScreen::Output::ColorPowerTradeoff::PreferAccuracy;
    // (what "automatic" comes to, as KDE's page counts it)
    uint32_t bitsAuto = accurate ? output->bitsPerColorRange().max : std::min(output->bitsPerColorRange().max, 10u);
    if (output->automaticMaxBitsPerColorLimit() != 0) {
        bitsAuto = std::min(bitsAuto, output->automaticMaxBitsPerColorLimit());
    }
    return {
        {u"name"_s, output->name()},
        {u"uuid"_s, output->uuid()},
        {u"number"_s, get(OutputModel::NumberByConnectorRole)},
        {u"model"_s, NgScreenNames::modelOf(modelName, vendor)},
        {u"plug"_s, plug.kind},
        {u"internal"_s, get(OutputModel::InternalRole)},
        {u"on"_s, output->isEnabled()},
        {u"main"_s, main == output},
        {u"copyOf"_s, source ? source->name() : QString()},
        {u"copies"_s, copies},
        {u"x"_s, output->pos().x()},
        {u"y"_s, output->pos().y()},
        {u"width"_s, size.width()},
        {u"height"_s, size.height()},
        {u"scale"_s, qRound(output->scale() * 100)},
        {u"rotation"_s, int(output->rotation())},
        {u"autoRotate"_s, int(output->autoRotatePolicy())},
        {u"size"_s, get(OutputModel::ResolutionIndexRole)},
        {u"sizes"_s, sizes},
        {u"rate"_s, get(OutputModel::RefreshRateIndexRole)},
        {u"rates"_s, get(OutputModel::RefreshRateValuesRole)},
        {u"vrr"_s, get(OutputModel::VrrPolicyRole)},
        {u"overscan"_s, get(OutputModel::OverscanRole)},
        {u"range"_s, get(OutputModel::RgbRangeRole)},
        {u"hdr"_s, get(OutputModel::HdrRole)},
        {u"source"_s, get(OutputModel::ColorProfileSource)},
        {u"icc"_s, get(OutputModel::IccProfileRole)},
        {u"hdrSource"_s, get(OutputModel::HdrColorProfileSourceRole)},
        {u"hdrIcc"_s, get(OutputModel::HdrIccProfileRole)},
        {u"gamut"_s, get(OutputModel::SdrGamutWideness)},
        {u"brightness"_s, get(OutputModel::BrightnessRole)},
        {u"autoBrightness"_s, get(OutputModel::AutoBrightnessRole)},
        {u"ddc"_s, get(OutputModel::DdcCiAllowedRole)},
        {u"power"_s, get(OutputModel::ColorPowerPreference)},
        {u"bits"_s, get(OutputModel::MaxBitsPerColorRole)},
        {u"bitsLimit"_s, get(OutputModel::AutomaticMaxBitsPerColorLimitRole)},
        {u"bitsAuto"_s, bitsAuto},
        {u"bitsOptions"_s,
         get(accurate ? OutputModel::BitsPerColorOptionsPreferAccuracyRole : OutputModel::BitsPerColorOptionsPreferEfficiencyRole)},
        {u"edr"_s, get(OutputModel::EdrPolicyRole)},
        {u"sharpness"_s, get(OutputModel::SharpnessRole)},
        {u"abm"_s, get(OutputModel::AbmLevelRole)},
        {u"can"_s,
         QVariantMap{
             {u"off"_s, has(Capability::Disable)},
             {u"overscan"_s, has(Capability::Overscan)},
             {u"vrr"_s, has(Capability::Vrr)},
             {u"range"_s, has(Capability::RgbRange)},
             {u"hdr"_s, has(Capability::HighDynamicRange) && has(Capability::WideColorGamut)},
             {u"autoRotate"_s, has(Capability::AutoRotation)},
             {u"icc"_s, has(Capability::IccProfile)},
             {u"builtIn"_s, has(Capability::BuiltInColorProfile)},
             {u"hdrIcc"_s, has(Capability::HdrIccProfile)},
             {u"brightness"_s, has(Capability::BrightnessControl)},
             {u"autoBrightness"_s, has(Capability::AutomaticBrightness)},
             {u"ddc"_s, has(Capability::DdcCi)},
             {u"bits"_s, has(Capability::MaxBitsPerColor)},
             {u"edr"_s, has(Capability::ExtendedDynamicRange)},
             {u"sharpness"_s, has(Capability::SharpnessControl)},
             {u"abm"_s, has(Capability::AbmLevel)},
         }},
    };
}

KScreen::OutputPtr KCMKScreen::output(const QString &name) const
{
    if (m_handler) {
        const auto outputs = m_handler->config()->connectedOutputs();
        for (const auto &output : outputs) {
            if (output->name() == name) {
                return output;
            }
        }
    }
    return {};
}

QString KCMKScreen::state() const
{
    return m_broken ? u"broken"_s : !m_handler ? u"loading"_s : m_screens.isEmpty() ? u"none"_s : u"ready"_s;
}

QVariantList KCMKScreen::screens() const
{
    return m_screens;
}

QString KCMKScreen::chosen() const
{
    return m_chosen;
}

QString KCMKScreen::lost() const
{
    return m_lost;
}

QString KCMKScreen::use() const
{
    return m_handler ? NgScreens::useOf(m_handler->config()) : QString();
}

bool KCMKScreen::tabletMode() const
{
    return m_handler && m_handler->config()->tabletModeAvailable();
}

bool KCMKScreen::lidClosed() const
{
    return m_lidClosed;
}

QVariantMap KCMKScreen::question() const
{
    if (!m_trial) {
        return {};
    }
    return {{u"until"_s, m_trial->until}, {u"seen"_s, m_trial->seen}, {u"back"_s, m_trial->back}, {u"what"_s, m_trial->what}, {u"name"_s, m_trial->name}};
}

QVariantMap KCMKScreen::undoable() const
{
    if (m_steps.isEmpty()) {
        return {};
    }
    const Step &last = m_steps.last();
    return {{u"what"_s, last.what}, {u"name"_s, last.name}, {u"number"_s, last.number}, {u"count"_s, m_steps.size()}, {u"news"_s, last.news}};
}

QString KCMKScreen::trouble() const
{
    return m_trouble;
}

void KCMKScreen::setTrouble(const QString &trouble)
{
    if (m_trouble != trouble) {
        m_trouble = trouble;
        Q_EMIT troubleChanged();
    }
}

void KCMKScreen::dismiss()
{
    setTrouble({});
}

// (UPower's word: KWin turns the laptop's own screen off then, and that is why it is off)
void KCMKScreen::readLid()
{
    auto bus = QDBusConnection::systemBus();
    const QString service = u"org.freedesktop.UPower"_s;
    const QString path = u"/org/freedesktop/UPower"_s;
    const QString properties = u"org.freedesktop.DBus.Properties"_s;
    bus.connect(service, path, properties, u"PropertiesChanged"_s, this, SLOT(lidMoved(QString, QVariantMap)));
    auto message = QDBusMessage::createMethodCall(service, path, properties, u"Get"_s);
    message << service << u"LidIsClosed"_s;
    auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(message), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *watcher) {
        watcher->deleteLater();
        const QDBusPendingReply<QDBusVariant> reply = *watcher;
        if (reply.isValid()) {
            lidMoved({}, {{u"LidIsClosed"_s, reply.value().variant()}});
        }
    });
}

void KCMKScreen::lidMoved(const QString &, const QVariantMap &changed)
{
    const QVariant closed = changed.value(u"LidIsClosed"_s);
    if (closed.isValid() && closed.toBool() != m_lidClosed) {
        m_lidClosed = closed.toBool();
        Q_EMIT screensChanged();
    }
}

// Changes

bool KCMKScreen::isClosed() const
{
    return !m_handler || m_stale || (m_trial && (m_trial->back || m_trial->kept || (m_trial->until && QDateTime::currentMSecsSinceEpoch() >= m_trial->until)));
}

void KCMKScreen::edit(const QString &what, const QString &name, bool geometry, const Change &change, int delay)
{
    if (isClosed()) {
        Q_EMIT screensChanged();
        return;
    }
    const auto output = this->output(name);
    if (!output || !change(output)) {
        // (what was pressed goes back to how things are)
        Q_EMIT screensChanged();
        return;
    }
    if (geometry) {
        NgScreens::settle(m_handler->config(), output, true);
        m_handler->normalizeScreen();
    }
    if (!m_held || m_trouble != "wentBack"_L1) {
        // (a slider that was in hand all the time is no answer to what one is told)
        setTrouble({});
    }
    m_lost.clear();
    m_what = what;
    m_name = name;
    m_drag = m_held ? m_drags : 0;
    publish();
    m_send.start(delay);
}

void KCMKScreen::choose(const QString &name)
{
    if ((m_chosen != name || !m_lost.isEmpty()) && m_real.contains(name)) {
        m_chosen = name;
        m_lost.clear();
        Q_EMIT screensChanged();
    }
}

void KCMKScreen::set(const QString &name, const QString &setting, const QVariant &value)
{
    const auto config = m_handler ? m_handler->config() : KScreen::ConfigPtr();
    if (setting == "main"_L1) {
        edit(setting, name, false, [&config](const KScreen::OutputPtr &output) {
            if (!output->isEnabled() || output->priority() == 1) {
                return false;
            }
            config->setOutputPriority(output, 1);
            return true;
        });
        return;
    }
    if (setting == "copyOf"_L1) {
        const auto source = output(value.toString());
        edit(source ? u"copy"_s : u"noCopy"_s, name, true, [&](const KScreen::OutputPtr &output) {
            if (source == output || (source && source->replicationSource()) || output->replicationSource() == (source ? source->id() : 0)) {
                return false;
            }
            output->setReplicationSource(source ? source->id() : 0);
            if (!source) {
                NgScreens::placeLast(config, output);
            }
            return true;
        });
        return;
    }
    const int role = roleOf(setting);
    if (role < 0) {
        qCWarning(KSCREEN_KCM) << "there is no such setting:" << setting;
        return;
    }
    const auto change = [&](const KScreen::OutputPtr &output) {
        OutputModel *model = m_handler->outputModel();
        const QModelIndex index = model->indexForOutput(output);
        QVariant asked = value;
        if (setting == "on"_L1) {
            if (value.toBool()) {
                if (!NgScreens::turnOn(output)) {
                    return false;
                }
                output->setEnabled(false); // (the model does it, with what follows)
                output->setPriority(config->connectedOutputs().size());
            } else {
                const auto outputs = config->connectedOutputs();
                if (std::count_if(outputs.cbegin(), outputs.cend(), [](const auto &other) {
                        return other->isEnabled();
                    }) < 2) {
                    QMetaObject::invokeMethod(this, [this] { setTrouble(u"off"_s); }, Qt::QueuedConnection);
                    return false;
                }
            }
        } else if (setting == "scale"_L1) {
            // (as KWin counts it, in 120ths)
            asked = qRound(value.toDouble() * 1.2) / 120.0;
        } else if (setting == "rotation"_L1) {
            asked = QVariant::fromValue(KScreen::Output::Rotation(value.toInt()));
        }
        const QVariant before = index.data(role);
        model->setData(index, asked, role);
        if (index.data(role) == before) {
            return false;
        }
        if (setting == "ddc"_L1 && !value.toBool() && !output->ddcCiAllowed()) {
            // (as KDE's page does: the screen is left as bright as it can be, for nobody can turn it up any more)
            output->setBrightness(1);
        }
        return true;
    };
    edit(setting == "on"_L1 && !value.toBool() ? u"off"_s : setting, name, isGeometry(setting), change);
}

void KCMKScreen::hold(bool held)
{
    m_drags += held && !m_held ? 1 : 0;
    m_held = held;
    if (!held) {
        // (the next one is another change)
        m_sinceStep.invalidate();
        m_settle.start(60);
    }
}

QList<KScreen::OutputPtr> KCMKScreen::others(const KScreen::OutputPtr &output) const
{
    QList<KScreen::OutputPtr> others;
    const auto outputs = m_handler->config()->connectedOutputs();
    for (const auto &other : outputs) {
        if (other != output && other->isEnabled() && !other->replicationSource()) {
            others.append(other);
        }
    }
    return others;
}

QPoint KCMKScreen::landing(const QString &name, qreal x, qreal y, qreal snap) const
{
    const auto output = this->output(name);
    if (!output) {
        return {};
    }
    QList<QRect> places;
    const auto beside = others(output);
    for (const auto &other : beside) {
        places.append(QRect(other->pos(), m_handler->config()->logicalSizeForOutputInt(*other)));
    }
    return NgScreens::landing(m_handler->config()->logicalSizeForOutputInt(*output), {qRound(x), qRound(y)}, places, qRound(snap));
}

void KCMKScreen::place(const QString &name, const QPoint &place)
{
    edit(u"place"_s, name, true, [&place](const KScreen::OutputPtr &output) {
        if (output->pos() == place) {
            return false;
        }
        output->setPos(place);
        return true;
    });
}

bool KCMKScreen::step(const QString &name, int x, int y)
{
    const auto output = this->output(name);
    if (!output || !output->isEnabled() || output->replicationSource()) {
        return false;
    }
    QList<QRect> places;
    const auto beside = others(output);
    for (const auto &other : beside) {
        places.append(QRect(other->pos(), m_handler->config()->logicalSizeForOutputInt(*other)));
    }
    const QPoint to = NgScreens::next(QRect(output->pos(), m_handler->config()->logicalSizeForOutputInt(*output)), places, {x, y});
    if (to == output->pos()) {
        return false;
    }
    // (the arrows are pressed several times to get somewhere: the screens move when one has arrived)
    edit(
        u"place"_s,
        name,
        true,
        [&to](const KScreen::OutputPtr &output) {
            output->setPos(to);
            return true;
        },
        700);
    return true;
}

void KCMKScreen::useAs(const QString &how)
{
    if (!m_handler || use() == how) {
        return;
    }
    const auto main = NgScreens::mainOf(m_handler->config());
    const auto config = m_handler->config();
    const NgScreens::State before = NgScreens::stateOf(config);
    edit(how.section(u'/', 0, 0), how.contains(u'/') ? how.section(u'/', 1) : main ? main->name() : m_chosen, true, [&](const auto &) {
        if (NgScreens::use(config, how)) {
            if (how.contains(u'/')) {
                // (the page goes on with the one that is left)
                m_chosen = how.section(u'/', 1);
                m_lost.clear();
            }
            return true;
        }
        NgScreens::put(config, before);
        return false;
    });
}

void KCMKScreen::order(const QString &name, int by)
{
    const auto config = m_handler ? m_handler->config() : KScreen::ConfigPtr();
    edit(u"order"_s, name, false, [&](const KScreen::OutputPtr &output) {
        const int to = int(output->priority()) + by;
        const auto outputs = config->connectedOutputs();
        const auto on = std::count_if(outputs.cbegin(), outputs.cend(), [](const auto &other) {
            return other->isEnabled();
        });
        if (!output->isEnabled() || to < 1 || to > on) {
            return false;
        }
        config->setOutputPriority(output, to);
        return true;
    });
}

void KCMKScreen::identify()
{
    QDBusConnection::sessionBus().send(QDBusMessage::createMethodCall(u"org.kde.KWin"_s,
                                                                      u"/org/kde/KWin/Effect/OutputLocator1"_s,
                                                                      u"org.kde.KWin.Effect.OutputLocator1"_s,
                                                                      u"show"_s));
}

// One at a time goes to the system: what is asked while it is at it goes all together after
void KCMKScreen::send()
{
    if (isClosed()) {
        return;
    }
    if (m_sending) {
        m_again = true;
        return;
    }
    // Only what was changed here goes: the rest of the page's picture may be old by now
    const NgScreens::State wanted = NgScreens::stateOf(m_handler->config());
    const NgScreens::State asked = NgScreens::difference(wanted, m_real);
    const auto target = fresh();
    const NgScreens::State now = NgScreens::stateOf(target);
    NgScreens::assign(target, asked);
    if (NgScreens::moves(asked)) {
        NgScreens::settle(target, {}, true);
    }
    const NgScreens::State next = NgScreens::stateOf(target);
    const NgScreens::State was = NgScreens::difference(now, next);
    if (was.isEmpty()) {
        m_real = wanted;
        if (m_trial && !m_trial->applied) {
            // (there and back before it began)
            keepAll();
        } else {
            showTried(true);
        }
        m_settle.start(60);
        return;
    }
    if (NgScreens::isRisky(was)) {
        if (!m_trial) {
            startTrial(now, NgScreens::difference(now, next, true));
            return;
        }
        // (it knows of a change before it is made)
        const NgScreens::State more = NgScreens::difference(now, next, true);
        NgScreens::merge(m_trial->was, more, false);
        showTried(false);
        m_trial->guard->write("was " + NgScreens::toJson(more) + '\n');
        if (!m_covered) {
            if (m_trial->until) {
                m_trial->until = 0;
                m_trial->what = m_what;
                m_trial->name = m_name;
                m_trial->guard->write("again\n");
                Q_EMIT questionChanged();
            }
            // (it goes when the guard is ready)
            return;
        }
    }
    m_covered = false;
    if (!KScreen::Config::canBeApplied(target, KScreen::Config::ValidityFlag::RequireAtLeastOneEnabledScreen)) {
        refused(u"it cannot be applied"_s);
        return;
    }
    Step step{0, m_what, m_name, was, NgScreens::difference(next, now), {}, m_drag};
    apply(target, wanted, step.after, [this, step](const QString &error) {
        error.isEmpty() ? sent(step) : refused(error);
    });
}

// "wanted": how the page will be; "mine": what is new in it
void KCMKScreen::apply(const KScreen::ConfigPtr &target, const NgScreens::State &wanted, const NgScreens::State &mine, const Answer &answer)
{
    m_sending = true;
    auto *op = new KScreen::SetConfigOperation(target, this);
    connect(op, &KScreen::SetConfigOperation::finished, this, [this, wanted, mine, answer, reading = m_reading](KScreen::ConfigOperation *op) {
        m_sending = false;
        const QString error = !op->hasError() ? QString() : op->errorString().isEmpty() ? u"error"_s : op->errorString();
        // (other screens may have been plugged in meanwhile)
        if (error.isEmpty() && reading == m_reading) {
            m_real = wanted;
            NgScreens::merge(m_mine, mine, true);
        }
        answer(error);
        // (KWin says it is done a little before the screens are told of)
        m_settle.start(250);
    });
}

void KCMKScreen::refused(const QString &error)
{
    qCWarning(KSCREEN_KCM) << "the change was refused:" << error;
    setTrouble(u"refused"_s);
    if (m_trial && !m_trial->back && !m_trial->applied) {
        // (nothing has changed: there is nothing to keep, or to put back)
        keepAll();
    } else {
        // (what was tried before this one is still there)
        showTried(true);
    }
    if (m_trial && m_trial->early) {
        // (it never came: the guard has put back all there was)
        trialEnded(*m_trial->early);
    }
    lookAgain();
}

void KCMKScreen::sent(Step step)
{
    m_own = true;
    // what is on trial is one change, when it is kept
    if (m_trial) {
        m_trial->applied = true;
        showTried(true);
        for (NgScreens::State *state : {&step.before, &step.after}) {
            for (auto it = state->begin(); it != state->end();) {
                it->removeIf([](const auto &setting) {
                    return setting.key() != "uuid"_L1 && NgScreens::isTried(setting.key());
                });
                it = it->size() < 2 ? state->erase(it) : std::next(it);
            }
        }
        if (std::exchange(m_trial->early, std::nullopt)) {
            // (it came after the guard had looked: another one takes it back at once)
            startGuard();
            m_trial->guard->write("back\n");
        }
    }
    if (!step.before.isEmpty()) {
        record(step, step.drag || (m_sinceStep.isValid() && m_sinceStep.elapsed() < 1500));
    }
    if (m_again) {
        m_again = false;
        send();
    }
}

void KCMKScreen::record(const Step &step, bool merge)
{
    if (merge && !m_steps.isEmpty() && m_steps.last().what == step.what && m_steps.last().name == step.name && m_steps.last().drag == step.drag) {
        // the same slider, further on
        NgScreens::merge(m_steps.last().before, step.before, false);
        NgScreens::merge(m_steps.last().after, step.after, true);
    } else {
        m_steps.append(step);
        m_steps.last().number = ++m_lastStep;
        if (m_steps.size() > 30) {
            m_steps.removeFirst();
        }
    }
    m_steps.last().news = ++m_news;
    m_sinceStep.start();
    Q_EMIT undoableChanged();
}

void KCMKScreen::undo(int number)
{
    if (m_steps.isEmpty() || m_steps.last().number != number || m_trial || isClosed()) {
        return;
    }
    if (m_steps.last().own) {
        const Step step = m_steps.takeLast();
        if (step.what.startsWith("tearing"_L1)) {
            setTearing(*step.own);
        } else {
            setXwaylandScales(*step.own);
        }
        // (that wrote a step of its own)
        m_steps.removeLast();
        Q_EMIT undoableChanged();
        return;
    }
    if (m_sending || m_send.isActive()) {
        // (the change is still on its way)
        QTimer::singleShot(100, this, [this, number] {
            undo(number);
        });
        return;
    }
    // How it was is known to be good, so it is not on trial. The step goes away when it is done; what is asked for meanwhile
    // starts from how it will be
    const NgScreens::State back = m_steps.last().before;
    const auto target = fresh();
    const NgScreens::State now = NgScreens::stateOf(target);
    const bool offered = NgScreens::offers(target, back);
    for (const auto &config : {target, m_handler->config()}) {
        if (NgScreens::moves(back)) {
            NgScreens::put(config, back);
        } else {
            NgScreens::assign(config, back);
        }
    }
    apply(target, NgScreens::stateOf(m_handler->config()), NgScreens::difference(NgScreens::stateOf(target), now), [this, number, offered](const QString &error) {
        m_sinceStep.invalidate();
        if (!error.isEmpty()) {
            setTrouble(u"undo"_s);
            lookAgain();
            return;
        }
        m_steps.removeIf([number](const Step &step) {
            return step.number == number;
        });
        Q_EMIT undoableChanged();
        if (!offered) {
            setTrouble(u"gone"_s);
        }
        if (m_again) {
            m_again = false;
            send();
        }
    });
    setTrouble({});
    publish();
}

// The trial

void KCMKScreen::startTrial(const NgScreens::State &all, const NgScreens::State &was)
{
    m_trial = std::make_unique<Trial>();
    m_trial->all = all;
    m_trial->was = was;
    m_trial->closed = m_lidClosed;
    m_trial->what = m_what;
    m_trial->name = m_name;
    startGuard();
    Q_EMIT questionChanged();
}

void KCMKScreen::startGuard()
{
    m_trial->guard = std::make_unique<QProcess>();
    QProcess *guard = m_trial->guard.get();
    guard->setProcessChannelMode(QProcess::ForwardedErrorChannel);
    connect(guard, &QProcess::readyReadStandardOutput, this, &KCMKScreen::hear);
    connect(guard, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        trialEnded(status == QProcess::NormalExit ? code : 1);
    });
    connect(
        guard,
        &QProcess::errorOccurred,
        this,
        [this](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart) {
                trialEnded(2);
            }
        },
        Qt::QueuedConnection);
    QString path = QStandardPaths::findExecutable(Guard, {QStringLiteral(NG_LIBEXECDIR)});
    if (path.isEmpty()) {
        path = Guard;
    }
    guard->start(path, {QString::number(TrySeconds)});
    guard->write(NgScreens::WayBack(m_trial->all, m_trial->was, m_trial->closed).toJson() + '\n');
}

void KCMKScreen::hear()
{
    while (m_trial && m_trial->guard && m_trial->guard->canReadLine()) {
        const QByteArray line = m_trial->guard->readLine().trimmed();
        if (line.startsWith("ready ")) {
            m_trial->until = line.mid(6).toLongLong();
            m_covered = true;
            Q_EMIT questionChanged();
            send();
        } else if (line == "back") {
            // (the time is over: nothing more is asked until all is back)
            m_trial->back = true;
            m_again = false;
            m_send.stop();
            Q_EMIT questionChanged();
        } else if (line.startsWith("left ")) {
            m_trial->left = NgScreens::WayBack::fromJson(line.mid(5)).was();
        } else if (line == "waiting") {
            // the rest is back; what is unplugged will be too, and there is nothing to wait for here
            const Step rest{0, m_trial->what, m_trial->name, m_trial->left, {}, {}};
            QProcess *guard = m_trial->guard.get();
            trialEnded(NgScreens::Back);
            follow(guard, rest);
        }
    }
}

void KCMKScreen::showTried(bool seen)
{
    if (m_trial && m_trial->seen != seen) {
        m_trial->seen = seen;
        Q_EMIT questionChanged();
    }
}

// (not before the picture has changed: a "yes" to what one has not seen yet would leave no way back from a black screen)
void KCMKScreen::keep()
{
    if (m_trial && m_trial->until && m_trial->seen && !m_trial->back) {
        keepAll();
    }
}

void KCMKScreen::keepAll()
{
    m_trial->kept = true;
    m_trial->guard->write("keep\n");
}

void KCMKScreen::takeBack()
{
    if (m_trial && !m_trial->back) {
        m_trial->told = true;
        giveBack();
    }
}

void KCMKScreen::giveBack()
{
    if (m_trial && !m_trial->back && !m_trial->kept) {
        m_trial->back = true;
        m_again = false;
        m_send.stop();
        m_trial->guard->write("back\n");
        Q_EMIT questionChanged();
    }
}

void KCMKScreen::trialEnded(int code)
{
    if (!m_trial) {
        return;
    }
    if (QProcess *guard = m_trial->guard.release()) {
        guard->disconnect(this);
        if (guard->state() == QProcess::NotRunning) {
            guard->deleteLater();
        } else {
            guard->setParent(this);
        }
    }
    m_covered = false;
    if (m_sending && code != NgScreens::Kept) {
        // A slow system: the change is still to come, and nobody would be there to take it back. It is over when that is known
        m_trial->early = code;
        m_trial->back = true;
        m_again = false;
        m_send.stop();
        Q_EMIT questionChanged();
        return;
    }
    const auto trial = std::move(m_trial);
    if (code == NgScreens::Kept) {
        // what is still not as it was before
        const NgScreens::State was = NgScreens::difference(trial->was, m_real);
        if (!was.isEmpty()) {
            record({0, trial->what, trial->name, was, NgScreens::pick(was, m_real), {}}, false);
            m_sinceStep.invalidate();
            m_own = true;
        }
        Q_EMIT questionChanged();
        // (something may have been asked while this was being kept; if not, it looks at how things are)
        m_again = false;
        m_send.start(0);
        return;
    }
    if (code == NgScreens::Unusable && !trial->applied) {
        setTrouble(u"guard"_s);
    } else if (code == NgScreens::Partly) {
        setTrouble(u"gone"_s);
    } else if (code != NgScreens::Back) {
        // the guard could not
        setTrouble(u"back"_s);
        m_rest = Step{0, trial->what, trial->name, trial->was, {}, {}};
    } else if (trial->unplugged) {
        setTrouble(u"unplugged"_s);
    } else if (!trial->told) {
        setTrouble(u"wentBack"_s);
    }
    Q_EMIT questionChanged();
    lookAgain();
}

// (it goes on also without the page; what it says here is only for who is looking)
void KCMKScreen::follow(QProcess *guard, const Step &rest)
{
    const auto left = std::make_shared<Step>(rest);
    const auto listen = [guard, left] {
        while (guard->canReadLine()) {
            if (const QByteArray line = guard->readLine().trimmed(); line.startsWith("left ")) {
                left->before = NgScreens::WayBack::fromJson(line.mid(5)).was();
            }
        }
    };
    const auto ended = [this, guard, left, listen] {
        listen();
        guard->deleteLater();
        const int code = guard->exitStatus() == QProcess::NormalExit ? guard->exitCode() : int(NgScreens::Failed);
        if (code == NgScreens::Partly) {
            setTrouble(u"gone"_s);
        } else if (code != NgScreens::Back) {
            setTrouble(u"back"_s);
            m_rest = *left;
            m_settle.start(60);
        }
    };
    connect(guard, &QProcess::readyReadStandardOutput, this, listen);
    connect(guard, &QProcess::finished, this, ended);
    if (guard->state() == QProcess::NotRunning) {
        ended();
    }
}

// What is no screen's

bool KCMKScreen::xwaylandScales() const
{
    return GlobalScaleSettings::self()->xwaylandClientsScale();
}

void KCMKScreen::setXwaylandScales(bool scales)
{
    auto *settings = GlobalScaleSettings::self();
    if (settings->xwaylandClientsScale() != scales) {
        settings->setXwaylandClientsScale(scales);
        settings->save();
        globalStep(scales ? u"xwaylandOn"_s : u"xwaylandOff"_s, !scales);
    }
}

bool KCMKScreen::tearing() const
{
    return KWinCompositingSetting::self()->allowTearing();
}

void KCMKScreen::setTearing(bool tearing)
{
    auto *settings = KWinCompositingSetting::self();
    if (settings->allowTearing() != tearing) {
        settings->setAllowTearing(tearing);
        settings->save();
        QDBusConnection::sessionBus().send(QDBusMessage::createSignal(u"/KWin"_s, u"org.kde.KWin"_s, u"reloadConfig"_s));
        globalStep(tearing ? u"tearingOn"_s : u"tearingOff"_s, !tearing);
    }
}

void KCMKScreen::globalStep(const QString &what, bool was)
{
    record({0, what, {}, {}, {}, was, 0}, false);
    m_sinceStep.invalidate();
    Q_EMIT globalChanged();
}

void KCMKScreen::openPage(const QString &pluginId)
{
    QProcess::startDetached(QCoreApplication::applicationFilePath(), {pluginId});
}

void KCMKScreen::startHdrCalibrator(const QString &name)
{
    QProcess::startDetached(u"hdrcalibrator"_s, {name});
}

#include "kcm.moc"
#include "moc_kcm.cpp"
