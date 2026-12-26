/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "secondscreen.h"
#include "screennames.h"

#include <KScreen/ConfigMonitor>
#include <KScreen/GetConfigOperation>
#include <KScreen/Mode>
#include <KScreen/Output>
#include <KScreen/SetConfigOperation>

#include <QCoreApplication>
#include <QDebug>
#include <QFile>
#include <QHash>
#include <QLocale>
#include <QProcess>
#include <QRect>
#include <QStandardPaths>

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

// two screens the pointer can go between: they share more than a corner (one dot is lost in rounding a scale)
bool touch(const QRect &a, const QRect &b)
{
    const int across = std::min(a.x() + a.width(), b.x() + b.width()) - std::max(a.x(), b.x());
    const int down = std::min(a.y() + a.height(), b.y() + b.height()) - std::max(a.y(), b.y());
    return across >= -1 && down >= -1 && (across > 0 || down > 0);
}

// from any screen that is on the pointer reaches all the others
bool allReached(const KScreen::ConfigPtr &config)
{
    QList<QRect> left;
    const auto outputs = plugged(config);
    for (const auto &output : outputs) {
        if (output->isPositionable()) {
            left.append(placeOf(config, output));
        }
    }
    QList<QRect> reached = left.isEmpty() ? left : QList<QRect>{left.takeFirst()};
    for (qsizetype i = 0; i < reached.size(); ++i) {
        const QRect here = reached.at(i);
        for (auto it = left.begin(); it != left.end();) {
            if (touch(here, *it)) {
                reached.append(*it);
                it = left.erase(it);
            } else {
                ++it;
            }
        }
    }
    return left.isEmpty();
}

// the screens in one row without holes, in the order they have, with the given one at an end if it is not a copy; "besides":
// one that is not in the row
void inARow(const KScreen::ConfigPtr &config, const KScreen::OutputPtr &atTheEnd, bool right, const KScreen::OutputPtr &besides = {})
{
    QList<KScreen::OutputPtr> row;
    const auto outputs = plugged(config);
    std::copy_if(outputs.cbegin(), outputs.cend(), std::back_inserter(row), [&besides](const auto &output) {
        return output != besides && output->isPositionable();
    });
    std::stable_sort(row.begin(), row.end(), [&](const auto &a, const auto &b) {
        if ((a == atTheEnd) != (b == atTheEnd)) {
            return (b == atTheEnd) == right;
        }
        return a->pos().x() < b->pos().x();
    });
    int x = 0;
    for (const auto &output : std::as_const(row)) {
        output->setPos(QPoint(x, 0));
        x += config->logicalSizeForOutputInt(*output).width();
    }
}

// over the first, or under it, in the middle: beyond all the screens that are in that column, so that a third is not covered
void placeInColumn(const KScreen::ConfigPtr &config, const KScreen::OutputPtr &first, const KScreen::OutputPtr &second, bool above)
{
    const QSize size = config->logicalSizeForOutputInt(*second);
    const QRect center = placeOf(config, first);
    const int x = center.x() + (center.width() - size.width()) / 2;
    QRect column;
    const auto outputs = plugged(config);
    for (const auto &output : outputs) {
        const QRect place = placeOf(config, output);
        if (output != second && output->isPositionable() && place.x() < x + size.width() && place.x() + place.width() > x) {
            column |= place;
        }
    }
    second->setPos(QPoint(x, above ? column.y() - size.height() : column.y() + column.height()));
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

// how the screens are set, to tell whether somebody has changed it (not their rotation: a tablet does it by itself)
QString layoutOf(const KScreen::ConfigPtr &config)
{
    QStringList parts;
    const auto outputs = plugged(config);
    for (const auto &output : outputs) {
        const auto mode = output->currentMode();
        parts << output->name() + u' ' + (output->isEnabled() ? u"%1,%2 %3 %4 %5 %6x%7"_s.arg(output->pos().x()).arg(output->pos().y()).arg(output->scale()).arg(output->priority()).arg(output->replicationSource()).arg(mode ? mode->size().width() : 0).arg(mode ? mode->size().height() : 0) : u"off"_s);
    }
    parts.sort();
    return parts.join(u'\n');
}

QStringList namesOf(const QString &layout)
{
    QStringList names;
    const QStringList lines = layout.split(u'\n');
    for (const QString &line : lines) {
        names << line.section(u' ', 0, 0);
    }
    return names;
}

// what to call each screen that is plugged in
QHash<QString, QString> titlesOf(const KScreen::ConfigPtr &config)
{
    QList<NgScreenNames::Screen> screens;
    auto outputs = plugged(config);
    // (always in the same order, or two that are alike would swap their numbers when one goes off)
    std::sort(outputs.begin(), outputs.end(), [](const auto &a, const auto &b) {
        return a->name() < b->name();
    });
    for (const auto &output : std::as_const(outputs)) {
        screens.append({output->name(), output->vendor(), output->model(), output->sizeMm(), output->type() == KScreen::Output::Panel});
    }
    const QStringList names = NgScreenNames::namesOf(screens, QLocale().language() == QLocale::Italian);
    QHash<QString, QString> titles;
    for (qsizetype i = 0; i < screens.size(); ++i) {
        titles.insert(screens[i].plug, names[i]);
    }
    return titles;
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
    return titlesOf(m_config).value(m_first);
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
    const auto titles = titlesOf(m_config);
    for (const auto &output : outputs) {
        if (output->name() != m_first) {
            found.append(QVariantMap{{u"name"_s, output->name()}, {u"title"_s, titles.value(output->name())}, {u"size"_s, output->enforcedModeSize()}});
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
    // (what was told on the visit before is over)
    m_error.clear();
    m_unplugged = false;
    Q_EMIT changed();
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
    if (!m_config) {
        m_error.clear(); // (they could not be read before)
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
    if (m_owed && m_trying <= 0 && m_applying == 0 && !missing(config, m_owed).isEmpty()) {
        const QString layout = layoutOf(config);
        if (m_left.isEmpty() || namesOf(m_left) != namesOf(layout)) {
            m_left = layout;
        } else if (m_left != layout) {
            m_owed.reset();
            m_unplugged = false; // (it is what the page promises)
        }
    }
    if (gone) {
        m_unplugged = true;
        stopTrying();
    } else if (m_owed && missing(config, m_owed).isEmpty()) {
        // (KWin remembers what was asked for these screens together: without this the try would come back, and stay)
        m_unplugged = false;
        goBackTo(std::exchange(m_owed, {}));
    }
    Q_EMIT changed();
}

QStringList SecondScreen::missing(const KScreen::ConfigPtr &config, const KScreen::ConfigPtr &before)
{
    QStringList names;
    const auto now = plugged(config);
    const auto then = plugged(before);
    for (const auto &old : then) {
        // (the same screen on another plug has another name)
        const bool there = std::any_of(now.cbegin(), now.cend(), [&old](const auto &output) {
            return output->name() == old->name() || (!old->uuid().isEmpty() && output->uuid() == old->uuid());
        });
        if (!there) {
            names.append(old->name());
        }
    }
    return names;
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
    // (one dot is lost in rounding a scale)
    const auto after = [](int start, int before, int size) {
        return start >= before + size - 1;
    };
    return after(b.x(), a.x(), a.width()) ? u"right"_s
        : after(a.x(), b.x(), b.width())  ? u"left"_s
        : after(a.y(), b.y(), b.height()) ? u"above"_s
        : after(b.y(), a.y(), a.height()) ? u"below"_s
                                          : u"other"_s;
}

bool SecondScreen::arrange(const KScreen::ConfigPtr &config, const QString &firstName, const QString &secondName, const QString &use)
{
    const auto first = named(config, firstName);
    const auto second = named(config, secondName);
    if (!first || !second || first == second) {
        return false;
    }
    const bool firstWasOn = first->isEnabled();
    const bool secondWasOn = second->isEnabled();
    if (!turnOn(second)) {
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
    const bool above = use == "above"_L1;
    const bool stacked = above || use == "below"_L1;
    if (use != "same"_L1 && use != "right"_L1 && use != "left"_L1 && !stacked) {
        return false;
    }
    if (!turnOn(first)) {
        return false;
    }
    const bool same = use == "same"_L1;
    first->setReplicationSource(0);
    second->setReplicationSource(same ? first->id() : 0);
    QRect others;
    for (const auto &output : outputs) {
        if (output != first && output != second && output->isPositionable()) {
            others |= placeOf(config, output);
        }
    }
    if (!firstWasOn) {
        first->setPos(others.isEmpty() ? QPoint() : QPoint(others.x() + others.width(), others.y()));
    }
    if (stacked) {
        placeInColumn(config, first, second, above);
    } else if (!same) {
        // beside all those it would meet on its way, so that a third screen is not covered
        const QSize size = config->logicalSizeForOutputInt(*second);
        QRect row;
        for (const auto &output : outputs) {
            const QRect place = placeOf(config, output);
            if (output != second && output->isPositionable() && place.y() < first->pos().y() + size.height() && place.y() + place.height() > first->pos().y()) {
                row |= place;
            }
        }
        second->setPos(QPoint(use == "right"_L1 ? row.x() + row.width() : row.x() - size.width(), first->pos().y()));
    }
    if (!allReached(config)) { // (the second has left a hole behind)
        inARow(config, second, use != "left"_L1, stacked ? second : KScreen::OutputPtr());
        if (stacked) {
            placeInColumn(config, first, second, above);
        }
    }
    // the panel stays where it was; it is on the first screen again if the second had been the only one
    if (!firstWasOn && others.isEmpty()) {
        first->setPriority(1);
        second->setPriority(2);
    } else {
        if (!firstWasOn) {
            first->setPriority(same && secondWasOn ? second->priority() : uint32_t(outputs.size()) + 1);
        }
        if ((!secondWasOn || same) && second->priority() <= first->priority()) {
            second->setPriority(std::max(uint32_t(outputs.size()), first->priority()) + 1);
        }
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
    // (without the resolution: a try does not change it, and its number is another in another program. The screens to
    // turn on come first: kscreen-doctor stops at the first thing it does not understand)
    QStringList arguments;
    QStringList rest;
    const auto outputs = plugged(wanted);
    for (const auto &output : outputs) {
        const QString start = u"output."_s + output->name() + u'.';
        if (!output->isEnabled()) {
            rest << QString(start + u"disable"_s);
            continue;
        }
        const auto source = output->replicationSource() ? wanted->output(output->replicationSource()) : KScreen::OutputPtr();
        arguments << QString(start + u"enable"_s);
        rest << QString(start + u"position.%1,%2"_s.arg(output->pos().x()).arg(output->pos().y())) << QString(start + u"mirror."_s + (source ? source->name() : u"none"_s))
             << QString(start + u"priority.%1"_s.arg(std::max(1u, output->priority())));
    }
    return arguments + rest;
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
    if (m_trying <= 0 && m_applying == 0) {
        endGuard(); // (all went back)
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
    endGuard();
    static int count = 0;
    m_guard = u"%1/ng-settings-screens-%2-%3"_s.arg(QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation)).arg(QCoreApplication::applicationPid()).arg(++count);
    startGuard(QCoreApplication::applicationPid(), m_guard, restoreArguments(m_config, m_beforeTry));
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
    m_left.clear();
    // (with a screen unplugged only a part can go back: the rest does when it is there again)
    m_owed = missing(m_config, before).isEmpty() ? KScreen::ConfigPtr() : before;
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
    m_owed.reset(); // (this is what is wanted now)
    endTry();
    endGuard();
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
        endGuard();
    }
    m_before.reset(); // (the undo is the page's: a new visit starts from how things are)
}

void SecondScreen::restoreDetached(const QStringList &arguments)
{
    QProcess::startDetached(u"kscreen-doctor"_s, arguments);
}

void SecondScreen::startGuard(qint64 program, const QString &mark, const QStringList &arguments)
{
    // It waits outside of this program, that may be killed or stop answering while the only screen left on shows
    // nothing. As long as the mark is there nobody has kept the try, nor taken it back.
    QFile file(mark);
    if (!file.open(QIODevice::WriteOnly)) {
        return;
    }
    file.close();
    const QString wait = u"p=$1; m=$2; shift 2; i=0; while [ $i -lt %1 ] && kill -0 \"$p\" 2>/dev/null; do sleep 1; [ -e \"$m\" ] || exit 0; i=$((i+1)); done; "
                         "[ -e \"$m\" ] && rm -f \"$m\" && exec kscreen-doctor \"$@\""_s.arg(TrySeconds + 10);
    QProcess::startDetached(u"/bin/sh"_s, QStringList{u"-c"_s, wait, u"sh"_s, QString::number(program), mark} + arguments);
}

void SecondScreen::endGuard()
{
    if (!m_guard.isEmpty()) {
        QFile::remove(m_guard);
        m_guard.clear();
    }
}

#include "moc_secondscreen.cpp"
