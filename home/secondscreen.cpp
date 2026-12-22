/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "secondscreen.h"

#include <KScreen/ConfigMonitor>
#include <KScreen/GetConfigOperation>
#include <KScreen/Mode>
#include <KScreen/Output>
#include <KScreen/SetConfigOperation>

#include <QDebug>
#include <QProcess>
#include <QRect>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace
{
constexpr int TrySeconds = 15;

KScreen::OutputPtr named(const KScreen::ConfigPtr &config, const QString &name)
{
    if (config && !name.isEmpty()) {
        const auto outputs = config->outputs();
        for (const auto &output : outputs) {
            if (output->name() == name && output->isConnected()) {
                return output;
            }
        }
    }
    return {};
}

// every plugged screen, the main ones first
QList<KScreen::OutputPtr> plugged(const KScreen::ConfigPtr &config)
{
    QList<KScreen::OutputPtr> found;
    if (config) {
        const auto outputs = config->connectedOutputs();
        for (const auto &output : outputs) {
            found.append(output);
        }
    }
    std::stable_sort(found.begin(), found.end(), [](const auto &a, const auto &b) {
        if (a->isEnabled() != b->isEnabled()) {
            return a->isEnabled();
        }
        return a->priority() < b->priority();
    });
    return found;
}

QRect placeOf(const KScreen::ConfigPtr &config, const KScreen::OutputPtr &output)
{
    return QRect(output->pos(), config->logicalSizeForOutputInt(*output));
}

// (a screen that was off may have no resolution yet, and is refused without one)
bool turnOn(const KScreen::OutputPtr &output)
{
    if (!output->currentMode()) {
        QString mode = output->preferredModeId();
        if (!output->mode(mode)) {
            const auto modes = output->modes();
            const auto best = std::max_element(modes.cbegin(), modes.cend(), [](const auto &a, const auto &b) {
                const auto pixels = [](const auto &mode) {
                    return qint64(mode->size().width()) * mode->size().height();
                };
                return pixels(a) != pixels(b) ? pixels(a) < pixels(b) : a->refreshRate() < b->refreshRate();
            });
            if (best == modes.cend()) {
                return false;
            }
            mode = (*best)->id();
        }
        output->setCurrentModeId(mode);
    }
    output->setEnabled(true);
    return true;
}

// the desktop begins at 0,0; a copy sits where its original is
void normalize(const KScreen::ConfigPtr &config)
{
    const auto outputs = plugged(config);
    QPoint corner;
    bool any = false;
    for (const auto &output : outputs) {
        if (output->isPositionable()) {
            corner = any ? QPoint(std::min(corner.x(), output->pos().x()), std::min(corner.y(), output->pos().y())) : output->pos();
            any = true;
        }
    }
    for (const auto &output : outputs) {
        if (output->isPositionable()) {
            output->setPos(output->pos() - corner);
        }
    }
    for (const auto &output : outputs) {
        if (output->isEnabled() && output->replicationSource()) {
            if (const auto source = config->output(output->replicationSource())) {
                output->setPos(source->pos());
            }
        }
    }
}

QString titleOf(const KScreen::OutputPtr &output)
{
    const QString vendor = output->vendor();
    const QString model = output->model();
    return model.startsWith(vendor, Qt::CaseInsensitive) ? model : QString(vendor + u' ' + model).trimmed();
}
}

SecondScreen::SecondScreen(QObject *parent)
    : QObject(parent)
{
    m_timer.setInterval(1000);
    connect(&m_timer, &QTimer::timeout, this, [this] {
        --m_trying;
        if (m_trying <= 0) {
            stopTrying();
        } else {
            Q_EMIT tryingChanged();
        }
    });
}

SecondScreen::~SecondScreen()
{
    leave();
}

bool SecondScreen::ready() const
{
    return !named(m_config, m_first).isNull();
}

QString SecondScreen::first() const
{
    return m_first;
}

QString SecondScreen::firstTitle() const
{
    const auto output = named(m_config, m_first);
    return output ? titleOf(output) : QString();
}

bool SecondScreen::firstIsPanel() const
{
    const auto output = named(m_config, m_first);
    return output && output->type() == KScreen::Output::Panel;
}

QVariantList SecondScreen::others() const
{
    QVariantList found;
    const auto outputs = plugged(m_config);
    for (const auto &output : outputs) {
        if (output->name() != m_first) {
            found.append(QVariantMap{{u"name"_s, output->name()}, {u"title"_s, titleOf(output)}, {u"size"_s, output->enforcedModeSize()}});
        }
    }
    return found;
}

QString SecondScreen::second() const
{
    return m_second;
}

QString SecondScreen::now() const
{
    return useOf(m_config, m_first, m_second);
}

bool SecondScreen::canOnly() const
{
    return m_config && arrange(m_config->clone(), m_first, m_second, u"only"_s);
}

int SecondScreen::trying() const
{
    return m_trying;
}

bool SecondScreen::busy() const
{
    return m_applying > 0;
}

bool SecondScreen::canUndo() const
{
    return !m_before.isNull();
}

bool SecondScreen::unplugged() const
{
    return m_unplugged;
}

QString SecondScreen::error() const
{
    return m_error;
}

void SecondScreen::load()
{
    connect(KScreen::ConfigMonitor::instance(), &KScreen::ConfigMonitor::configurationChanged, this, &SecondScreen::readScreens, Qt::UniqueConnection);
    readScreens();
}

void SecondScreen::readScreens()
{
    auto *operation = new KScreen::GetConfigOperation();
    connect(operation, &KScreen::GetConfigOperation::finished, this, [this](KScreen::ConfigOperation *done) {
        if (done->hasError()) {
            screensRead({}, done->errorString());
            return;
        }
        // (a cable plugged or pulled is told only about a configuration that is being watched)
        if (m_config) {
            KScreen::ConfigMonitor::instance()->removeConfig(m_config);
        }
        const auto config = qobject_cast<KScreen::GetConfigOperation *>(done)->config();
        KScreen::ConfigMonitor::instance()->addConfig(config);
        screensRead(config, {});
    });
}

void SecondScreen::screensRead(const KScreen::ConfigPtr &config, const QString &error)
{
    if (!config) {
        m_error = error;
        Q_EMIT changed();
        return;
    }
    m_config = config;
    const auto outputs = plugged(config);
    if (!named(config, m_first)) {
        const auto panel = std::find_if(outputs.cbegin(), outputs.cend(), [](const auto &output) {
            return output->type() == KScreen::Output::Panel;
        });
        m_first = panel != outputs.cend() ? (*panel)->name() : outputs.isEmpty() ? QString() : outputs.first()->name();
    }
    const bool gone = m_trying > 0 && !named(config, m_second);
    if (m_second.isEmpty() || m_second == m_first || (!named(config, m_second) && m_trying <= 0)) {
        m_second.clear();
        for (const auto &output : outputs) {
            if (output->name() != m_first) {
                m_second = output->name();
                break;
            }
        }
    }
    if (gone) {
        m_unplugged = true;
        stopTrying();
    }
    Q_EMIT changed();
}

void SecondScreen::choose(const QString &name)
{
    if (name != m_first && named(m_config, name)) {
        stopTrying();
        m_second = name;
        m_unplugged = false;
        Q_EMIT changed();
    }
}

QString SecondScreen::useOf(const KScreen::ConfigPtr &config, const QString &firstName, const QString &secondName)
{
    const auto first = named(config, firstName);
    const auto second = named(config, secondName);
    if (!first || !second || !second->isEnabled()) {
        return u"off"_s;
    }
    if (!first->isEnabled()) {
        const auto outputs = plugged(config);
        const auto on = std::count_if(outputs.cbegin(), outputs.cend(), [](const auto &output) {
            return output->isEnabled();
        });
        return on == 1 ? u"only"_s : u"other"_s;
    }
    if (second->replicationSource() == first->id() || first->replicationSource() == second->id()) {
        return u"same"_s;
    }
    if (second->replicationSource() || first->replicationSource()) {
        return u"other"_s;
    }
    const QRect a = placeOf(config, first);
    const QRect b = placeOf(config, second);
    return b.x() >= a.x() + a.width() ? u"right"_s : a.x() >= b.x() + b.width() ? u"left"_s : u"other"_s;
}

bool SecondScreen::arrange(const KScreen::ConfigPtr &config, const QString &firstName, const QString &secondName, const QString &use)
{
    const auto first = named(config, firstName);
    const auto second = named(config, secondName);
    if (!first || !second || first == second || !turnOn(second)) {
        return false;
    }
    const auto outputs = plugged(config);
    if (use == "only"_L1) {
        for (const auto &output : outputs) {
            output->setReplicationSource(0);
            output->setEnabled(output == second);
        }
        second->setPriority(1);
        normalize(config);
        return useOf(config, firstName, secondName) == use; // (there are screens that cannot be turned off)
    }
    if (use != "same"_L1 && use != "right"_L1 && use != "left"_L1) {
        return false;
    }
    const bool firstWasOn = first->isEnabled();
    if (!turnOn(first)) {
        return false;
    }
    first->setReplicationSource(0);
    second->setReplicationSource(use == "same"_L1 ? first->id() : 0);
    if (!firstWasOn) {
        first->setPos(QPoint());
    }
    if (use != "same"_L1) {
        // beside all that is on, so that a third screen is not covered
        QRect desk;
        for (const auto &output : outputs) {
            if (output != second && output->isPositionable()) {
                desk |= placeOf(config, output);
            }
        }
        const int x = use == "right"_L1 ? desk.x() + desk.width() : desk.x() - config->logicalSizeForOutputInt(*second).width();
        second->setPos(QPoint(x, first->pos().y()));
    }
    // the panel stays where it was; it is on the first screen again if the second had been the only one
    if (!firstWasOn) {
        first->setPriority(1);
        second->setPriority(2);
    } else if (second->priority() <= first->priority()) {
        second->setPriority(uint32_t(outputs.size()) + 1);
    }
    normalize(config);
    return true;
}

void SecondScreen::restore(const KScreen::ConfigPtr &config, const KScreen::ConfigPtr &before)
{
    const auto outputs = plugged(config);
    bool any = false;
    for (const auto &output : outputs) {
        const auto old = named(before, output->name());
        if (!old) {
            any = any || output->isEnabled();
            continue; // (plugged in later: it stays as it is)
        }
        if (output->mode(old->currentModeId())) {
            output->setCurrentModeId(old->currentModeId());
        }
        output->setEnabled(old->isEnabled() && (output->currentMode() || turnOn(output)));
        output->setPos(old->pos());
        output->setScale(old->scale());
        output->setRotation(old->rotation());
        output->setPriority(old->priority());
        // (the numbers of the screens may have changed meanwhile, their names have not)
        const auto source = old->replicationSource() ? before->output(old->replicationSource()) : KScreen::OutputPtr();
        const auto same = source ? named(config, source->name()) : KScreen::OutputPtr();
        output->setReplicationSource(same ? same->id() : 0);
        any = any || output->isEnabled();
    }
    for (const auto &output : outputs) {
        any = any || turnOn(output);
    }
    normalize(config);
}

QStringList SecondScreen::restoreArguments(const KScreen::ConfigPtr &config, const KScreen::ConfigPtr &before)
{
    const auto wanted = config->clone();
    restore(wanted, before);
    QStringList arguments;
    const auto outputs = plugged(wanted);
    for (const auto &output : outputs) {
        const QString start = u"output."_s + output->name() + u'.';
        if (!output->isEnabled()) {
            arguments << QString(start + u"disable"_s);
            continue;
        }
        const auto source = output->replicationSource() ? wanted->output(output->replicationSource()) : KScreen::OutputPtr();
        arguments << QString(start + u"enable"_s) << QString(start + u"mode."_s + output->currentModeId())
                  << QString(start + u"position.%1,%2"_s.arg(output->pos().x()).arg(output->pos().y())) << QString(start + u"mirror."_s + (source ? source->name() : u"none"_s))
                  << QString(start + u"priority.%1"_s.arg(std::max(1u, output->priority())));
    }
    return arguments;
}

void SecondScreen::applyScreens(const KScreen::ConfigPtr &config)
{
    if (!KScreen::Config::canBeApplied(config, KScreen::Config::ValidityFlag::RequireAtLeastOneEnabledScreen)) {
        screensApplied(u"KScreen: canBeApplied"_s);
        return;
    }
    auto *operation = new KScreen::SetConfigOperation(config);
    connect(operation, &KScreen::SetConfigOperation::finished, this, [this](KScreen::ConfigOperation *done) {
        screensApplied(done->hasError() ? done->errorString() : QString());
    });
}

void SecondScreen::screensApplied(const QString &error)
{
    m_applying = std::max(0, m_applying - 1);
    if (!error.isEmpty()) {
        qWarning() << "Second screen:" << error;
        m_error = error;
        if (m_trying > 0) {
            // (some of it may have been taken: all of it goes back)
            stopTrying();
        }
    }
    readScreens(); // (what the screens really do now)
    Q_EMIT changed();
}

void SecondScreen::tryUse(const QString &use)
{
    if (!ready() || busy()) {
        return;
    }
    const auto wanted = m_config->clone();
    if (!arrange(wanted, m_first, m_second, use)) {
        return;
    }
    if (m_trying <= 0) {
        m_beforeTry = m_config->clone();
    }
    m_error.clear();
    m_unplugged = false;
    m_trying = TrySeconds;
    m_timer.start();
    ++m_applying;
    Q_EMIT tryingChanged();
    Q_EMIT changed();
    applyScreens(wanted);
}

void SecondScreen::endTry()
{
    m_timer.stop();
    m_trying = 0;
    Q_EMIT tryingChanged();
}

void SecondScreen::goBackTo(const KScreen::ConfigPtr &before)
{
    const auto wanted = m_config->clone();
    restore(wanted, before);
    ++m_applying;
    Q_EMIT changed();
    applyScreens(wanted);
}

void SecondScreen::stopTrying()
{
    if (m_trying <= 0 && !m_timer.isActive()) {
        return;
    }
    const auto before = m_beforeTry;
    m_beforeTry.reset();
    endTry();
    goBackTo(before);
}

void SecondScreen::keep()
{
    if (m_trying <= 0 || busy()) {
        return;
    }
    m_before = m_beforeTry;
    m_beforeTry.reset();
    endTry();
    Q_EMIT changed();
}

void SecondScreen::undo()
{
    if (!m_before || busy()) {
        return;
    }
    const auto before = m_before;
    m_before.reset();
    m_error.clear();
    goBackTo(before);
}

void SecondScreen::leave()
{
    if (m_trying > 0 && m_config && m_beforeTry) {
        // left, or closed, during a try: the screens go back by a program that outlives this one
        const QStringList arguments = restoreArguments(m_config, m_beforeTry);
        m_beforeTry.reset();
        endTry();
        restoreDetached(arguments);
    }
    m_before.reset(); // (the undo is the page's: a new visit starts from how things are)
}

void SecondScreen::restoreDetached(const QStringList &arguments)
{
    QProcess::startDetached(u"kscreen-doctor"_s, arguments);
}

#include "moc_secondscreen.cpp"
