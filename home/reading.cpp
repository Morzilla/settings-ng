/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "reading.h"

#include <KConfigGroup>
#include <KScreen/GetConfigOperation>
#include <KScreen/Output>
#include <KScreen/SetConfigOperation>
#include <KSharedConfig>

#include <QDBusConnection>
#include <QDBusMessage>
#include <QFont>
#include <QProcess>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace
{
constexpr int TrySeconds = 15;

// KDE's fonts and the values they have when nobody set them (kcm_fonts')
struct FontKey {
    QLatin1String group;
    QLatin1String key;
    QLatin1String family;
    int size;
    bool text; // running text of the interface: the one made heavier
};
constexpr FontKey fontKeys[] = {
    {"General"_L1, "font"_L1, "Noto Sans"_L1, 10, true},
    {"General"_L1, "menuFont"_L1, "Noto Sans"_L1, 10, true},
    {"General"_L1, "toolBarFont"_L1, "Noto Sans"_L1, 10, true},
    {"General"_L1, "smallestReadableFont"_L1, "Noto Sans"_L1, 8, true},
    {"General"_L1, "fixed"_L1, "Hack"_L1, 10, false},
    {"WM"_L1, "activeFont"_L1, "Noto Sans"_L1, 10, false},
};

KSharedConfig::Ptr globals()
{
    auto config = KSharedConfig::openConfig(u"kdeglobals"_s);
    config->reparseConfiguration();
    return config;
}

// false: nothing was written, and what was asked is not left waiting for the next one who writes
bool written(const KSharedConfig::Ptr &config)
{
    if (config->sync()) {
        return true;
    }
    config->markAsClean();
    config->reparseConfiguration();
    return false;
}

void announceFonts()
{
    // (as KDE's own font page does it: the running programs read their fonts again)
    QDBusConnection::sessionBus().send(QDBusMessage::createSignal(u"/KDEPlatformTheme"_s, u"org.kde.KDEPlatformTheme"_s, u"refreshFonts"_s));
}
}

Reading::Reading(QObject *parent)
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

Reading::~Reading()
{
    leave();
}

void Reading::leave()
{
    if (m_trying <= 0 || !output()) {
        return;
    }
    // left, or closed, during a try: the screen goes back by a program that outlives this one
    QStringList arguments{u"output.%1.scale.%2"_s.arg(output()->name()).arg(m_scaleBeforeTry)};
    for (auto it = m_positionsBeforeTry.cbegin(); it != m_positionsBeforeTry.cend(); ++it) {
        if (const auto other = m_config->output(it.key()); other && other->isEnabled()) {
            arguments << u"output.%1.position.%2,%3"_s.arg(other->name()).arg(it->x()).arg(it->y());
        }
    }
    endTry();
    QProcess::startDetached(u"kscreen-doctor"_s, arguments);
}

KScreen::OutputPtr Reading::output() const
{
    return m_config ? m_config->output(m_outputId) : KScreen::OutputPtr();
}

bool Reading::ready() const
{
    return !output().isNull();
}

qreal Reading::scale() const
{
    return output() ? output()->scale() : 1.0;
}

qreal Reading::maximumScale() const
{
    if (!output()) {
        return 1.0;
    }
    // room for a window of 900 x 500 at least
    const QSize pixels = output()->enforcedModeSize();
    const qreal most = std::min(std::max(pixels.width(), pixels.height()) / 900.0, std::min(pixels.width(), pixels.height()) / 500.0);
    return std::clamp(most, 1.0, 3.0);
}

QString Reading::screenName() const
{
    return output() ? output()->name() : QString();
}

int Reading::trying() const
{
    return m_trying;
}

bool Reading::canUndo() const
{
    return m_canUndo;
}

QString Reading::error() const
{
    return m_error.isEmpty() && m_fontsFailed ? u"fonts"_s : m_error;
}

void Reading::load(const QString &screen)
{
    m_wanted = screen;
    auto *operation = new KScreen::GetConfigOperation();
    connect(operation, &KScreen::GetConfigOperation::finished, this, [this](KScreen::ConfigOperation *done) {
        if (done->hasError()) {
            m_error = done->errorString();
            Q_EMIT changed();
            return;
        }
        m_error.clear();
        m_config = qobject_cast<KScreen::GetConfigOperation *>(done)->config();
        m_outputId = -1;
        uint first = 0;
        const auto outputs = m_config->outputs();
        for (const auto &candidate : outputs) {
            if (!candidate->isConnected() || !candidate->isEnabled()) {
                continue;
            }
            if (candidate->name() == m_wanted) {
                m_outputId = candidate->id();
                break;
            }
            if (m_outputId < 0 || candidate->priority() < first) {
                m_outputId = candidate->id();
                first = candidate->priority();
            }
        }
        Q_EMIT changed();
    });
}

void Reading::setScale(qreal scale, const QHash<int, QPoint> &positions)
{
    const auto target = output();
    if (!target) {
        return;
    }
    // (never a size the screen cannot be used at, whatever the page asks for)
    scale = std::clamp(scale, 0.5, 3.0);
    const QRect before = target->geometry();
    target->setScale(scale);
    if (positions.isEmpty()) {
        // the screens beside and below stay attached to this one's edge
        const QSizeF now = QSizeF(target->enforcedModeSize()) / scale;
        const QSize size = target->isHorizontal() ? now.toSize() : now.toSize().transposed();
        const auto outputs = m_config->outputs();
        for (const auto &other : outputs) {
            if (other == target || !other->isEnabled()) {
                continue;
            }
            QPoint pos = other->pos();
            if (pos.x() >= before.x() + before.width()) {
                pos.rx() += size.width() - before.width();
            } else if (pos.y() >= before.y() + before.height()) {
                pos.ry() += size.height() - before.height();
            }
            other->setPos(pos);
        }
    } else {
        for (auto it = positions.cbegin(); it != positions.cend(); ++it) {
            if (const auto other = m_config->output(it.key())) {
                other->setPos(*it);
            }
        }
    }
    auto *operation = new KScreen::SetConfigOperation(m_config);
    connect(operation, &KScreen::SetConfigOperation::finished, this, [this](KScreen::ConfigOperation *done) {
        m_error = done->hasError() ? done->errorString() : QString();
        if (done->hasError()) {
            load(m_wanted); // (what the screen really has)
        }
        Q_EMIT changed();
    });
    Q_EMIT changed();
}

namespace
{
QHash<int, QPoint> positionsOf(const KScreen::ConfigPtr &config)
{
    QHash<int, QPoint> positions;
    const auto outputs = config->outputs();
    for (const auto &output : outputs) {
        if (output->isEnabled()) {
            positions.insert(output->id(), output->pos());
        }
    }
    return positions;
}
}

void Reading::tryScale(qreal scale)
{
    if (!ready()) {
        return;
    }
    if (m_trying == 0) {
        m_scaleBeforeTry = output()->scale();
        m_positionsBeforeTry = positionsOf(m_config);
    }
    m_trying = TrySeconds;
    m_timer.start();
    setScale(scale);
    Q_EMIT tryingChanged();
}

void Reading::endTry()
{
    m_timer.stop();
    m_trying = 0;
    Q_EMIT tryingChanged();
}

void Reading::stopTrying()
{
    if (m_timer.isActive()) {
        endTry();
        setScale(m_scaleBeforeTry, m_positionsBeforeTry);
    }
}

void Reading::apply(qreal scale, int points, bool heavier)
{
    if (!ready()) {
        return;
    }
    // (a try still running: what comes back with "undo" is what was there before it)
    const bool wasTrying = m_trying > 0;
    m_scaleBefore = wasTrying ? m_scaleBeforeTry : output()->scale();
    m_positionsBefore = wasTrying ? m_positionsBeforeTry : positionsOf(m_config);
    if (wasTrying) {
        endTry();
    }
    m_fontsBefore.clear();
    m_fontsFailed = (points != 0 || heavier) && !changeFonts(points, heavier);
    // (the scale of a try that was still running is on the screen already)
    m_canUndo = !m_fontsFailed || !qFuzzyCompare(output()->scale(), m_scaleBefore);
    if (!qFuzzyCompare(output()->scale(), scale)) {
        setScale(scale);
        m_canUndo = true;
    }
    Q_EMIT changed();
}

void Reading::undo()
{
    if (!m_canUndo) {
        return;
    }
    m_fontsFailed = !restoreFonts();
    m_canUndo = m_fontsFailed; // (it can be tried again)
    if (output() && !qFuzzyCompare(output()->scale(), m_scaleBefore)) {
        setScale(m_scaleBefore, m_positionsBefore);
    }
    Q_EMIT changed();
}

bool Reading::changeFonts(int points, bool heavier)
{
    const auto config = globals();
    // the user's own file alone, to tell a font set by hand from a theme's default
    const KConfig own(u"kdeglobals"_s, KConfig::SimpleConfig);
    for (const FontKey &entry : fontKeys) {
        KConfigGroup group = config->group(entry.group);
        const QString before = group.readEntry(entry.key.data(), QString());
        m_fontsBefore.append({entry.group, entry.key, before, own.group(entry.group).hasKey(entry.key.data()), {}});

        QFont font(entry.family, entry.size);
        if (!before.isEmpty()) {
            font.fromString(before);
        }
        if (font.pointSizeF() > 0) {
            font.setPointSizeF(font.pointSizeF() + points);
        }
        if (heavier && entry.text && font.weight() < QFont::Medium) {
            font.setWeight(QFont::Medium);
            font.setStyleName(QString()); // (a style's name, "Regular", would win over the weight)
        }
        m_fontsBefore.last().after = font.toString();
        group.writeEntry(entry.key.data(), font.toString(), KConfig::Notify);
    }
    if (!written(config)) {
        m_fontsBefore.clear();
        return false;
    }
    announceFonts();
    return true;
}

bool Reading::restoreFonts()
{
    if (m_fontsBefore.isEmpty()) {
        return true;
    }
    const auto config = globals();
    for (const Font &font : std::as_const(m_fontsBefore)) {
        KConfigGroup group = config->group(font.group);
        if (group.readEntry(font.key, QString()) != font.after) {
            continue; // (somebody has chosen another one meanwhile)
        }
        if (font.before.isEmpty()) {
            // (not set, or deleted on purpose over a value of the system's: a plain revert would bring that one out)
            group.deleteEntry(font.key, KConfig::Notify);
        } else if (font.own) {
            group.writeEntry(font.key, font.before, KConfig::Notify);
        } else {
            group.revertToDefault(font.key, KConfig::Notify);
        }
    }
    if (!written(config)) {
        return false;
    }
    m_fontsBefore.clear();
    announceFonts();
    return true;
}

#include "moc_reading.cpp"
