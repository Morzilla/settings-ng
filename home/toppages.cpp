/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "toppages.h"
#include "pagevalues.h"

#include <KConfigGroup>
#include <KDirWatch>

#include <KScreen/Config>
#include <KScreen/ConfigMonitor>
#include <KScreen/GetConfigOperation>
#include <KScreen/Mode>
#include <KScreen/Output>

#include <QSet>
#include <QStandardPaths>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace
{
// (in the program's own settings, beside whether all the pages are shown)
const QString Group = u"NG"_s;
constexpr char Key[] = "PinnedPages";

const QStringList Usual{u"kcm_ngscreens"_s, u"kcm_ngsound"_s, u"kcm_keys"_s, u"kcm_fonts"_s, u"kcm_ngapps"_s, u"kcm_ngnetwork"_s, u"kcm_nglook"_s, u"kcm_ngpower"_s, u"kcm_ngnotifications"_s};

const QString Screens = u"kcm_ngscreens"_s;
}

TopPages::TopPages(const QVariantList &all, QObject *parent)
    : QObject(parent)
{
    know(all);
    m_pinned = KSharedConfig::openConfig()->group(Group).readEntry(Key, QStringList());

    m_soon.setSingleShot(true);
    m_soon.setInterval(120);
    connect(&m_soon, &QTimer::timeout, this, &TopPages::readValues);
    auto *files = new KDirWatch(this);
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    for (const QString &name : {u"/kdeglobals"_s, u"/mimeapps.list"_s, u"/kglobalshortcutsrc"_s}) {
        files->addFile(folder + name);
    }
    connect(files, &KDirWatch::dirty, &m_soon, qOverload<>(&QTimer::start));
    connect(files, &KDirWatch::created, &m_soon, qOverload<>(&QTimer::start));
    connect(files, &KDirWatch::deleted, &m_soon, qOverload<>(&QTimer::start));
    connect(KScreen::ConfigMonitor::instance(), &KScreen::ConfigMonitor::configurationChanged, &m_soon, qOverload<>(&QTimer::start));
    place();
}

QStringList TopPages::choose(const QStringList &pinned, const QStringList &frequent, const QStringList &usual, const QStringList &all)
{
    QStringList chosen;
    for (const QStringList &list : {pinned, frequent, usual}) {
        for (const QString &id : list) {
            if (chosen.size() < Most && all.contains(id) && !chosen.contains(id)) {
                chosen.append(id);
            }
        }
    }
    return chosen;
}

TopPages::~TopPages()
{
    if (m_config) {
        KScreen::ConfigMonitor::instance()->removeConfig(m_config);
    }
}

void TopPages::place()
{
    const QStringList shown = choose(m_pinned, m_frequent, Usual, m_ids);
    if (shown != m_shown) {
        m_shown = shown;
        m_soon.start(); // (once, also when several things are being told at the opening)
    }
    Q_EMIT pagesChanged();
}

void TopPages::know(const QVariantList &all)
{
    m_all = all;
    m_ids.clear();
    for (const QVariant &page : all) {
        m_ids.append(page.toMap().value(u"id"_s).toString());
    }
}

void TopPages::setAll(const QVariantList &all)
{
    know(all);
    place();
}

void TopPages::setFrequent(const QStringList &frequent)
{
    if (frequent != m_frequent) {
        m_frequent = frequent;
        place();
    }
}

QVariantList TopPages::pages() const
{
    QVariantList pages;
    for (const QString &id : m_shown) {
        QVariantMap page = m_all.at(m_ids.indexOf(id)).toMap();
        page.insert(u"pinned"_s, m_pinned.contains(id));
        pages.append(page);
    }
    return pages;
}

QStringList TopPages::pinned() const
{
    QStringList here;
    std::copy_if(m_pinned.cbegin(), m_pinned.cend(), std::back_inserter(here), [this](const QString &id) {
        return m_ids.contains(id);
    });
    return here;
}

bool TopPages::full() const
{
    return pinned().size() >= Most;
}

QVariantMap TopPages::values() const
{
    return m_values;
}

QString TopPages::pin(const QString &id, bool on)
{
    if (!m_ids.contains(id)) {
        return u"unknown"_s;
    }
    if (m_pinned.contains(id) == on) {
        return QString();
    }
    if (on && full()) {
        return u"full"_s;
    }
    QStringList wanted = m_pinned;
    if (on) {
        wanted.append(id);
    } else {
        wanted.removeAll(id);
    }
    const auto config = KSharedConfig::openConfig();
    KConfigGroup group = config->group(Group);
    if (group.isEntryImmutable(Key)) {
        return u"write"_s;
    }
    const auto put = [&group](const QStringList &pages) {
        if (pages.isEmpty()) {
            group.deleteEntry(Key);
        } else {
            group.writeEntry(Key, pages);
        }
    };
    put(wanted);
    // (read again from the disk: what is told as done is there)
    if (!config->sync() || KConfig(config->name(), KConfig::SimpleConfig).group(Group).readEntry(Key, QStringList()) != wanted) {
        put(m_pinned);
        return u"write"_s;
    }
    m_pinned = wanted;
    place();
    return QString();
}

void TopPages::refresh()
{
    m_soon.start();
}

void TopPages::setValue(const QString &id, const QVariantMap &value)
{
    if (m_values.value(id).toMap() != value) {
        if (value.isEmpty()) {
            m_values.remove(id);
        } else {
            m_values.insert(id, value);
        }
        Q_EMIT valuesChanged();
    }
}

void TopPages::readValues()
{
    // (only what is shown)
    static const std::pair<QString, QVariantMap (*)()> readers[] = {
        {u"kcm_fonts"_s, &PageValues::font},
        {u"kcm_ngapps"_s, qOverload<>(&PageValues::browser)},
        {u"kcm_icons"_s, &PageValues::icons},
        {u"kcm_colors"_s, &PageValues::colours},
        {u"kcm_keys"_s, [] { return PageValues::shortcuts(KConfig(u"kglobalshortcutsrc"_s, KConfig::SimpleConfig)); }},
    };
    for (const auto &[id, read] : readers) {
        setValue(id, m_shown.contains(id) ? read() : QVariantMap());
    }
    if (m_shown.contains(Screens)) {
        readScreens();
    }
}

void TopPages::readScreens()
{
    auto *operation = new KScreen::GetConfigOperation(KScreen::GetConfigOperation::NoEDID);
    connect(operation, &KScreen::GetConfigOperation::finished, this, [this](KScreen::ConfigOperation *done) {
        QVariantMap value;
        const auto config = done->hasError() ? KScreen::ConfigPtr() : qobject_cast<KScreen::GetConfigOperation *>(done)->config();
        // (a change is told only about a configuration that is being watched)
        if (m_config) {
            KScreen::ConfigMonitor::instance()->removeConfig(m_config);
        }
        m_config = config;
        if (config) {
            KScreen::ConfigMonitor::instance()->addConfig(config);
        }
        const auto outputs = config ? config->connectedOutputs() : KScreen::OutputList();
        KScreen::OutputPtr first;
        int count = 0;
        QSet<int> scales;
        for (const auto &output : outputs) {
            if (output->isEnabled() && output->currentMode()) {
                ++count;
                scales.insert(qRound(output->scale() * 100));
                if (!first || output->priority() < first->priority()) {
                    first = output;
                }
            }
        }
        if (first) {
            const QSize size = first->currentMode()->size();
            value = {{u"kind"_s, u"screen"_s}, {u"width"_s, size.width()}, {u"height"_s, size.height()}, {u"scale"_s, qRound(first->scale() * 100)}, {u"count"_s, count}, {u"alike"_s, scales.size() == 1}};
        }
        setValue(Screens, value);
    });
}

#include "moc_toppages.cpp"
