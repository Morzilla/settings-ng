/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "state.h"
#include "places.h"

#include <KScreen/Config>
#include <KScreen/Mode>
#include <KScreen/Output>

#include <QJsonDocument>
#include <QJsonObject>
#include <QRect>

#include <algorithm>
#include <cmath>

using namespace Qt::StringLiterals;

namespace NgScreens
{
namespace
{
const QString Identity = u"uuid"_s;
// whose picture a copy shows: the plug alone (copyOf) does not say it, if that screen comes back on another
const QString SourceIdentity = u"copyOfId"_s;

QString modeName(const KScreen::ModePtr &mode)
{
    return mode ? u"%1x%2@%3"_s.arg(mode->size().width()).arg(mode->size().height()).arg(qRound(mode->refreshRate() * 1000)) : QString();
}

KScreen::ModePtr modeOf(const KScreen::OutputPtr &output, const QString &name)
{
    const QSize size(name.section(u'x', 0, 0).toInt(), name.section(u'x', 1).section(u'@', 0, 0).toInt());
    const int rate = name.section(u'@', 1).toInt();
    KScreen::ModePtr nearest;
    const auto modes = output->modes();
    for (const auto &mode : modes) {
        const auto off = [rate](const KScreen::ModePtr &one) {
            return std::abs(qRound(one->refreshRate() * 1000) - rate);
        };
        // (two may differ by a thousandth of a hertz)
        if (mode->size() == size && off(mode) < 60 && (!nearest || off(mode) < off(nearest))) {
            nearest = mode;
        }
    }
    return nearest;
}

KScreen::OutputPtr find(const KScreen::ConfigPtr &config, const QString &name, const QString &uuid)
{
    KScreen::OutputPtr same;
    const auto outputs = config->connectedOutputs();
    for (const auto &output : outputs) {
        // (another screen may be on that plug now, or the same one on another plug)
        const bool known = !uuid.isEmpty() && !output->uuid().isEmpty();
        if (output->name() == name && (!known || output->uuid() == uuid)) {
            return output;
        }
        if (known && output->uuid() == uuid) {
            same = output;
        }
    }
    return same;
}

template<typename Enum>
Enum as(const QVariant &value)
{
    return static_cast<Enum>(value.toInt());
}
}

bool isRisky(const QString &setting)
{
    static const QStringList risky{u"on"_s,     u"mode"_s, u"x"_s,         u"y"_s,      u"scale"_s, u"rotation"_s, u"copyOf"_s, u"vrr"_s,      u"hdr"_s,   u"wcg"_s,
                                   u"source"_s, u"icc"_s,  u"hdrSource"_s, u"hdrIcc"_s, u"bits"_s,  u"power"_s,    u"range"_s,  u"overscan"_s};
    return risky.contains(setting);
}

bool isTried(const QString &setting)
{
    // (the main screen changes with the one that is turned off)
    return setting == "priority"_L1 || setting == SourceIdentity || isRisky(setting);
}

bool isPlace(const QString &setting)
{
    return setting == "on"_L1 || setting == "x"_L1 || setting == "y"_L1 || setting == "priority"_L1 || setting == "copyOf"_L1 || setting == SourceIdentity;
}

bool moves(const State &some)
{
    return std::any_of(some.cbegin(), some.cend(), [](const QVariantMap &values) {
        return std::any_of(values.keyBegin(), values.keyEnd(), [](const QString &setting) {
            return setting == "mode"_L1 || setting == "scale"_L1 || setting == "rotation"_L1 || (isPlace(setting) && setting != "priority"_L1);
        });
    });
}

void merge(State &state, const State &more, bool over)
{
    for (const auto &[name, values] : more.asKeyValueRange()) {
        QVariantMap &there = state[name];
        for (const auto &[setting, value] : values.asKeyValueRange()) {
            if (over || !there.contains(setting)) {
                there.insert(setting, value);
            }
        }
    }
}

State stateOf(const KScreen::ConfigPtr &config)
{
    State state;
    const auto outputs = config->connectedOutputs();
    for (const auto &output : outputs) {
        const auto source = output->replicationSource() ? config->output(output->replicationSource()) : KScreen::OutputPtr();
        state.insert(output->name(),
                     {
                         {Identity, output->uuid()},
                         {u"on"_s, output->isEnabled()},
                         {u"mode"_s, modeName(output->currentMode())},
                         {u"x"_s, output->pos().x()},
                         {u"y"_s, output->pos().y()},
                         // (as KWin counts it, in 120ths)
                         {u"scale"_s, qRound(output->scale() * 120)},
                         {u"rotation"_s, int(output->rotation())},
                         {u"priority"_s, int(output->priority())},
                         {u"copyOf"_s, source ? source->name() : QString()},
                         {SourceIdentity, source ? source->uuid() : QString()},
                         {u"autoRotate"_s, int(output->autoRotatePolicy())},
                         {u"overscan"_s, int(output->overscan())},
                         {u"vrr"_s, int(output->vrrPolicy())},
                         {u"range"_s, int(output->rgbRange())},
                         // (the page turns them on and off together, another program may not)
                         {u"hdr"_s, output->isHdrEnabled()},
                         {u"wcg"_s, output->isWcgEnabled()},
                         {u"source"_s, int(output->colorProfileSource())},
                         {u"icc"_s, output->iccProfilePath()},
                         {u"hdrSource"_s, int(output->hdrColorProfileSource())},
                         {u"hdrIcc"_s, output->hdrIccProfilePath()},
                         {u"gamut"_s, qRound(output->sdrGamutWideness() * 1000)},
                         {u"brightness"_s, qRound(output->brightness() * 1000)},
                         {u"autoBrightness"_s, output->automaticBrightness()},
                         {u"ddc"_s, output->ddcCiAllowed()},
                         {u"power"_s, int(output->colorPowerPreference())},
                         {u"bits"_s, int(output->maxBitsPerColor())},
                         {u"edr"_s, int(output->edrPolicy())},
                         {u"sharpness"_s, qRound(output->sharpness() * 1000)},
                         {u"abm"_s, int(output->abmLevel())},
                     });
    }
    return state;
}

State difference(const State &before, const State &after, bool triedOnly)
{
    State different;
    for (const auto &[name, values] : before.asKeyValueRange()) {
        const auto now = after.constFind(name);
        if (now == after.cend()) {
            continue;
        }
        QVariantMap changed;
        for (const auto &[setting, value] : values.asKeyValueRange()) {
            if (setting != Identity && (!triedOnly || isTried(setting)) && now->value(setting) != value) {
                changed.insert(setting, value);
            }
        }
        if (!changed.isEmpty()) {
            changed.insert(Identity, values.value(Identity));
            different.insert(name, changed);
        }
    }
    return different;
}

bool isRisky(const State &difference)
{
    return std::any_of(difference.cbegin(), difference.cend(), [](const QVariantMap &values) {
        const QStringList settings = values.keys();
        return std::any_of(settings.cbegin(), settings.cend(), [](const QString &setting) {
            return isRisky(setting);
        });
    });
}

bool holds(const State &some, const State &now)
{
    for (const auto &[name, values] : some.asKeyValueRange()) {
        const QVariantMap there = now.value(name);
        for (const auto &[setting, value] : values.asKeyValueRange()) {
            // (a rounding is not a change)
            const bool counted = setting == "brightness"_L1 || setting == "sharpness"_L1 || setting == "gamut"_L1;
            if (counted ? std::abs(there.value(setting).toInt() - value.toInt()) > 5 : there.value(setting) != value) {
                return false;
            }
        }
    }
    return true;
}

bool turnOn(const KScreen::OutputPtr &output)
{
    if (!output->currentMode()) {
        KScreen::ModePtr mode = output->preferredMode();
        if (!mode) {
            const auto modes = output->modes();
            const auto best = std::max_element(modes.cbegin(), modes.cend(), [](const auto &a, const auto &b) {
                const auto dots = [](const auto &one) {
                    return qint64(one->size().width()) * one->size().height();
                };
                return dots(a) != dots(b) ? dots(a) < dots(b) : a->refreshRate() < b->refreshRate();
            });
            if (best == modes.cend()) {
                return false;
            }
            mode = *best;
        }
        output->setCurrentModeId(mode->id());
    }
    output->setEnabled(true);
    return true;
}

bool assign(const KScreen::ConfigPtr &config, const State &state, bool triedOnly)
{
    bool all = true;
    for (const auto &[name, values] : state.asKeyValueRange()) {
        const auto output = find(config, name, values.value(Identity).toString());
        if (!output) {
            continue;
        }
        // (a map goes by the alphabet, and turning on wants the resolution first)
        for (const auto &[setting, value] : values.asKeyValueRange()) {
            if (triedOnly && !isTried(setting)) {
                continue;
            }
            if (setting == "mode"_L1) {
                if (const auto mode = modeOf(output, value.toString())) {
                    output->setCurrentModeId(mode->id());
                } else {
                    all = all && value.toString().isEmpty();
                }
            } else if (setting == "scale"_L1) {
                output->setScale(value.toInt() / 120.0);
            } else if (setting == "rotation"_L1) {
                output->setRotation(as<KScreen::Output::Rotation>(value));
            } else if (setting == "priority"_L1) {
                output->setPriority(value.toUInt());
            } else if (setting == "copyOf"_L1) {
                const QString of = value.toString();
                const auto source = of.isEmpty() ? KScreen::OutputPtr() : find(config, of, values.value(SourceIdentity).toString());
                output->setReplicationSource(source ? source->id() : 0);
            } else if (setting == "autoRotate"_L1) {
                output->setAutoRotatePolicy(as<KScreen::Output::AutoRotatePolicy>(value));
            } else if (setting == "overscan"_L1) {
                output->setOverscan(value.toUInt());
            } else if (setting == "vrr"_L1) {
                output->setVrrPolicy(as<KScreen::Output::VrrPolicy>(value));
            } else if (setting == "range"_L1) {
                output->setRgbRange(as<KScreen::Output::RgbRange>(value));
            } else if (setting == "hdr"_L1) {
                output->setHdrEnabled(value.toBool());
            } else if (setting == "wcg"_L1) {
                output->setWcgEnabled(value.toBool());
            } else if (setting == "source"_L1) {
                output->setColorProfileSource(as<KScreen::Output::ColorProfileSource>(value));
            } else if (setting == "icc"_L1) {
                output->setIccProfilePath(value.toString());
            } else if (setting == "hdrSource"_L1) {
                output->setHdrColorProfileSource(as<KScreen::Output::ColorProfileSource>(value));
            } else if (setting == "hdrIcc"_L1) {
                output->setHdrIccProfilePath(value.toString());
            } else if (setting == "gamut"_L1) {
                output->setSdrGamutWideness(value.toInt() / 1000.0);
            } else if (setting == "brightness"_L1) {
                output->setBrightness(value.toInt() / 1000.0);
            } else if (setting == "autoBrightness"_L1) {
                output->setAutomaticBrightness(value.toBool());
            } else if (setting == "ddc"_L1) {
                output->setDdcCiAllowed(value.toBool());
            } else if (setting == "power"_L1) {
                output->setColorPowerPreference(as<KScreen::Output::ColorPowerTradeoff>(value));
            } else if (setting == "bits"_L1) {
                output->setMaxBitsPerColor(value.toUInt());
            } else if (setting == "edr"_L1) {
                output->setEdrPolicy(as<KScreen::Output::EdrPolicy>(value));
            } else if (setting == "sharpness"_L1) {
                output->setSharpness(value.toInt() / 1000.0);
            } else if (setting == "abm"_L1) {
                output->setAbmLevel(value.toUInt());
            }
        }
        if (values.contains(u"x"_s) || values.contains(u"y"_s)) {
            output->setPos({values.value(u"x"_s, output->pos().x()).toInt(), values.value(u"y"_s, output->pos().y()).toInt()});
        }
        if (values.contains(u"on"_s)) {
            if (values.value(u"on"_s).toBool()) {
                all = turnOn(output) && all;
            } else {
                output->setEnabled(false);
            }
        }
    }
    return all;
}

bool put(const KScreen::ConfigPtr &config, const State &state, bool triedOnly)
{
    const bool all = assign(config, state, triedOnly);
    settle(config, {}, !missing(config, state).isEmpty());
    return all;
}

bool offers(const KScreen::ConfigPtr &config, const State &state)
{
    return assign(config->clone(), state, true);
}

State pick(const State &some, const State &from)
{
    State picked;
    for (const auto &[name, values] : some.asKeyValueRange()) {
        const QVariantMap there = from.value(name);
        for (const QString &setting : values.keys()) {
            picked[name].insert(setting, there.value(setting));
        }
    }
    return picked;
}

QStringList missing(const KScreen::ConfigPtr &config, const State &state)
{
    QStringList names;
    for (const auto &[name, values] : state.asKeyValueRange()) {
        if (!find(config, name, values.value(Identity).toString())) {
            names.append(name);
        }
    }
    return names;
}

void settle(const KScreen::ConfigPtr &config, const KScreen::OutputPtr &still, bool tidy)
{
    const auto outputs = config->connectedOutputs();
    // never all of them off
    if (std::none_of(outputs.cbegin(), outputs.cend(), [](const auto &output) {
            return output->isEnabled();
        })) {
        for (const auto &output : outputs) {
            if (turnOn(output)) {
                output->setReplicationSource(0);
                break;
            }
        }
    }
    QList<KScreen::OutputPtr> shown;
    QList<QRect> places;
    for (const auto &output : outputs) {
        // (a copy of a screen that is off, or of another copy, would show nothing)
        if (output->isEnabled() && output->replicationSource()) {
            const auto source = config->output(output->replicationSource());
            if (!source || !source->isEnabled() || source->replicationSource() || source == output) {
                output->setReplicationSource(0);
            }
        }
        output->setExplicitLogicalSize(config->logicalSizeForOutput(*output));
        if (output->isEnabled() && !output->replicationSource()) {
            shown.append(output);
            places.append(QRect(output->pos(), config->logicalSizeForOutputInt(*output)));
        }
    }
    if (tidy && !places.isEmpty()) {
        const auto main = std::min_element(shown.cbegin(), shown.cend(), [](const auto &a, const auto &b) {
            return a->priority() < b->priority();
        });
        places = tidied(places, shown.contains(still) ? shown.indexOf(still) : main - shown.cbegin());
    }
    QPoint corner = places.isEmpty() ? QPoint() : places.constFirst().topLeft();
    for (const QRect &place : std::as_const(places)) {
        corner = {std::min(corner.x(), place.x()), std::min(corner.y(), place.y())};
    }
    for (qsizetype i = 0; i < shown.size(); ++i) {
        shown.at(i)->setPos(places.at(i).topLeft() - corner);
    }
    for (const auto &output : outputs) {
        if (output->isEnabled() && output->replicationSource()) {
            output->setPos(config->output(output->replicationSource())->pos());
        }
    }
    config->adjustPriorities();
}

QByteArray toJson(const State &state)
{
    QJsonObject all;
    for (const auto &[name, values] : state.asKeyValueRange()) {
        all.insert(name, QJsonObject::fromVariantMap(values));
    }
    return QJsonDocument(all).toJson(QJsonDocument::Compact);
}

State fromJson(const QByteArray &json)
{
    State state;
    const QJsonObject all = QJsonDocument::fromJson(json).object();
    for (auto it = all.begin(); it != all.end(); ++it) {
        state.insert(it.key(), it.value().toObject().toVariantMap());
    }
    return state;
}
}
