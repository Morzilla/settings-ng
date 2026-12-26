/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "uses.h"
#include "state.h"

#include <KScreen/Config>
#include <KScreen/Output>

#include <QRect>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace NgScreens
{
namespace
{
const QString Only = u"only/"_s;

QList<KScreen::OutputPtr> inTurn(const KScreen::ConfigPtr &config)
{
    QList<KScreen::OutputPtr> all;
    const auto outputs = config->connectedOutputs();
    for (const auto &output : outputs) {
        all.append(output);
    }
    std::stable_sort(all.begin(), all.end(), [](const auto &a, const auto &b) {
        return a->isEnabled() != b->isEnabled() ? a->isEnabled() : a->priority() < b->priority();
    });
    return all;
}
}

KScreen::OutputPtr mainOf(const KScreen::ConfigPtr &config)
{
    const auto all = inTurn(config);
    return all.isEmpty() || !all.constFirst()->isEnabled() ? KScreen::OutputPtr() : all.constFirst();
}

void placeLast(const KScreen::ConfigPtr &config, const KScreen::OutputPtr &output)
{
    int edge = 0;
    const auto main = mainOf(config);
    const auto outputs = config->connectedOutputs();
    for (const auto &other : outputs) {
        if (other != output && other->isEnabled() && !other->replicationSource()) {
            edge = std::max(edge, other->pos().x() + config->logicalSizeForOutputInt(*other).width());
        }
    }
    output->setPos({edge, main && main != output ? main->pos().y() : 0});
}

bool use(const KScreen::ConfigPtr &config, const QString &how)
{
    const auto all = inTurn(config);
    if (all.isEmpty()) {
        return false;
    }
    if (how.startsWith(Only)) {
        const QString name = how.mid(Only.size());
        const auto chosen = std::find_if(all.cbegin(), all.cend(), [&name](const auto &output) {
            return output->name() == name;
        });
        if (chosen == all.cend() || !turnOn(*chosen)) {
            return false;
        }
        for (const auto &output : all) {
            output->setReplicationSource(0);
            if (output != *chosen) {
                if (output->isEnabled() && !(output->capabilities() & KScreen::Output::Capability::Disable)) {
                    return false;
                }
                output->setEnabled(false);
            }
        }
        (*chosen)->setPriority(1);
        settle(config, *chosen, false);
        return true;
    }
    if (how != "beside"_L1 && how != "same"_L1) {
        return false;
    }
    const auto main = mainOf(config) ? mainOf(config) : all.constFirst();
    if (!turnOn(main)) {
        return false;
    }
    main->setReplicationSource(0);
    uint32_t turn = main->priority();
    for (const auto &output : all) {
        turn = output->isEnabled() ? std::max(turn, output->priority()) : turn;
    }
    for (const auto &output : all) {
        if (output == main) {
            continue;
        }
        const bool stood = output->isEnabled() && !output->replicationSource();
        if (!output->isEnabled()) {
            output->setPriority(++turn);
        }
        if (!turnOn(output)) {
            return false;
        }
        if (how == "same"_L1) {
            output->setReplicationSource(main->id());
        } else {
            output->setReplicationSource(0);
            if (!stood) {
                placeLast(config, output);
            }
        }
    }
    settle(config, main, true);
    return true;
}

QString useOf(const KScreen::ConfigPtr &config)
{
    const auto all = inTurn(config);
    const auto on = std::count_if(all.cbegin(), all.cend(), [](const auto &output) {
        return output->isEnabled();
    });
    const auto copies = std::count_if(all.cbegin(), all.cend(), [](const auto &output) {
        return output->isEnabled() && output->replicationSource();
    });
    if (all.size() < 2 || on == 0) {
        return {};
    }
    if (on == 1) {
        return Only + all.constFirst()->name();
    }
    if (on < all.size()) {
        return {};
    }
    return copies == 0 ? u"beside"_s : copies == on - 1 ? u"same"_s : QString();
}
}
