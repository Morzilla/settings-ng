/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "wayback.h"

#include <KScreen/Config>
#include <KScreen/Output>

#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace NgScreens
{
namespace
{
const QString Identity = u"uuid"_s;

QJsonObject object(const State &state)
{
    return QJsonDocument::fromJson(toJson(state)).object();
}

State state(const QJsonValue &object)
{
    return fromJson(QJsonDocument(object.toObject()).toJson(QJsonDocument::Compact));
}

// where the screens are and how much room they take
State desk(const State &of)
{
    State some = of;
    for (QVariantMap &values : some) {
        values.removeIf([](const auto &setting) {
            const QString &key = setting.key();
            return !isPlace(key) && key != "mode"_L1 && key != "scale"_L1 && key != "rotation"_L1;
        });
    }
    return some;
}
}

WayBack::WayBack(const State &all, const State &was, bool closed)
    : m_all(all)
    , m_was(was)
    , m_closed(closed)
{
}

void WayBack::add(const State &was)
{
    merge(m_was, was, false);
}

bool WayBack::isValid() const
{
    return !m_all.isEmpty();
}

QStringList WayBack::away(const KScreen::ConfigPtr &config, bool closed) const
{
    QStringList names = missing(config, m_all);
    if (closed && !m_closed) {
        const auto outputs = config->connectedOutputs();
        for (const auto &output : outputs) {
            const bool another = std::any_of(outputs.cbegin(), outputs.cend(), [&output](const auto &other) {
                return other != output && other->isEnabled();
            });
            if (output->type() == KScreen::Output::Panel && !output->isEnabled() && another && !names.contains(output->name())) {
                names.append(output->name());
            }
        }
    }
    return names;
}

bool WayBack::isWhole(const KScreen::ConfigPtr &config, bool closed) const
{
    return away(config, closed).isEmpty() && config->connectedOutputs().size() == m_all.size();
}

State WayBack::due(const KScreen::ConfigPtr &config, bool closed) const
{
    const QStringList gone = away(config, closed);
    const bool whole = isWhole(config, closed);
    State due;
    for (const auto &[name, values] : m_was.asKeyValueRange()) {
        if (gone.contains(name)) {
            continue;
        }
        QVariantMap now = values;
        if (m_waits && !whole) {
            now.removeIf([](const auto &setting) {
                return isPlace(setting.key());
            });
        }
        if (now.size() > (now.contains(Identity) ? 1 : 0)) {
            due.insert(name, now);
        }
    }
    return due;
}

bool WayBack::put(const KScreen::ConfigPtr &config, bool closed) const
{
    const State now = due(config, closed);
    if (now.isEmpty()) {
        return false;
    }
    NgScreens::put(config, now, true);
    // (some are missing, or somebody has changed another one meanwhile: they never stay one over the other)
    if (moves(now) && !(isWhole(config, closed) && holds(desk(m_all), stateOf(config)))) {
        settle(config, {}, true);
    }
    return true;
}

bool WayBack::isOffered(const KScreen::ConfigPtr &config, bool closed) const
{
    return offers(config, due(config, closed));
}

bool WayBack::lacks() const
{
    return m_lacks;
}

const State &WayBack::was() const
{
    return m_was;
}

bool WayBack::done(const KScreen::ConfigPtr &config, bool closed)
{
    m_lacks = m_lacks || !isOffered(config, closed);
    if (isWhole(config, closed)) {
        m_was.clear();
        return true;
    }
    const QStringList gone = away(config, closed);
    for (auto it = m_was.begin(); it != m_was.end();) {
        if (!gone.contains(it.key())) {
            it->removeIf([](const auto &setting) {
                return setting.key() != "uuid"_L1 && !isPlace(setting.key());
            });
        }
        it = it->size() > (it->contains(Identity) ? 1 : 0) ? std::next(it) : m_was.erase(it);
    }
    m_waits = true;
    return m_was.isEmpty();
}

QByteArray WayBack::toJson() const
{
    return QJsonDocument(QJsonObject{{u"all"_s, object(m_all)}, {u"was"_s, object(m_was)}, {u"closed"_s, m_closed}, {u"waits"_s, m_waits}, {u"lacks"_s, m_lacks}}).toJson(QJsonDocument::Compact);
}

WayBack WayBack::fromJson(const QByteArray &json)
{
    const QJsonObject way = QJsonDocument::fromJson(json).object();
    WayBack back(state(way.value("all"_L1)), state(way.value("was"_L1)), way.value("closed"_L1).toBool());
    back.m_waits = way.value("waits"_L1).toBool();
    back.m_lacks = way.value("lacks"_L1).toBool();
    return back;
}
}
