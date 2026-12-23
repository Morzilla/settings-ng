/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "attention.h"
#include "checks.h"

#include <QDir>
#include <QProcess>
#include <QStandardPaths>
#include <QTimer>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace
{
const QString SpaceProgram = u"filelight"_s;
const QString UpdatesProgram = u"plasma-discover"_s;
constexpr int Looks = 4; // (who follows the settings takes a moment to read them again)
constexpr int Pause = 700;
constexpr int Opening = 4000; // (a program takes a moment to show itself: a second click would open another one)

// The facts in the order of what one loses by leaving them so: the work itself, then what others can see or do, then what
// is only a comfort
struct About {
    QLatin1StringView key;
    QLatin1StringView page;
};
constexpr About Order[] = {
    {"disk"_L1, "kcm_ngcontrol"_L1},   {"lock"_L1, "kcm_nglock"_L1},     {"updates"_L1, "kcm_updates"_L1},
    {"firewall"_L1, "kcm_firewall"_L1}, {"clock"_L1, "kcm_ngclock"_L1},    {"backup"_L1, "kcm_kup"_L1},
    {"battery"_L1, "kcm_ngpower"_L1},  {"nightLight"_L1, "kcm_ngnight"_L1}, {"search"_L1, "kcm_baloofile"_L1},
    {"bluetooth"_L1, "kcm_ngbluetooth"_L1},
};

bool isWell(const QVariant &fact)
{
    return fact.toMap().value(u"ok"_s).toBool();
}

// what fix() was asked for is there
bool isPutRight(const QString &key, const QVariantMap &facts)
{
    const QVariantMap fact = facts.value(key).toMap();
    return fact.value(u"ok"_s).toBool() || (key == "lock"_L1 && fact.value(u"on"_s).toBool()); // (the password is another matter)
}
}

Attention::Attention(const QSet<QString> &pages, QObject *parent)
    : QObject(parent)
    , m_can{pages, !QStandardPaths::findExecutable(SpaceProgram).isEmpty(), !QStandardPaths::findExecutable(UpdatesProgram).isEmpty()}
{
    m_opening.setSingleShot(true);
    m_opening.setInterval(Opening);
    connect(&m_opening, &QTimer::timeout, this, [this] {
        end(m_acting, u"started"_s);
    });
}

QVariantList Attention::itemsOf(const QVariantMap &facts, const Can &can)
{
    QVariantList items;
    for (const About &about : Order) {
        const QVariantMap fact = facts.value(about.key).toMap();
        if (fact.isEmpty() || isWell(fact)) {
            continue;
        }
        const QString page = can.pages.contains(about.page) ? QString(about.page) : QString();
        const bool fix = about.key == "nightLight"_L1 || (about.key == "lock"_L1 && !fact.value(u"on"_s).toBool() && !fact.value(u"locked"_s).toBool());
        const QString action = fix                          ? u"fix"_s
            : about.key == "disk"_L1 && can.space           ? u"space"_s
            : about.key == "updates"_L1 && can.updates      ? u"updates"_s
            : about.key == "bluetooth"_L1                   ? u"bluetooth"_s
            : page.isEmpty()                                ? QString()
                                                            : u"open"_s;
        items.append(QVariantMap{{u"key"_s, QString(about.key)}, {u"fact"_s, fact}, {u"page"_s, page}, {u"action"_s, action}});
    }
    return items;
}

QVariantMap Attention::known() const
{
    QVariantMap all = m_facts;
    if (!m_bluetooth.isEmpty() && m_ready) {
        all.insert(u"bluetooth"_s, m_bluetooth);
    }
    return all;
}

QVariantMap Attention::all() const
{
    QVariantMap all = known();
    all.removeIf([this](const auto &fact) {
        return m_ignored.contains(fact.key()) && !isWell(fact.value());
    });
    return all;
}

QStringList Attention::ignored() const
{
    QStringList keys = known().keys();
    const QVariantMap told = all();
    keys.removeIf([&told](const QString &key) {
        return told.contains(key);
    });
    return keys;
}

QString Attention::justIgnored() const
{
    return m_justIgnored;
}

bool Attention::stillIgnored() const
{
    return m_stillIgnored;
}

QVariantMap Attention::facts() const
{
    return m_facts;
}

bool Attention::ready() const
{
    return m_ready;
}

int Attention::total() const
{
    return int(all().size());
}

int Attention::good() const
{
    const QVariantMap facts = all();
    return int(std::count_if(facts.cbegin(), facts.cend(), isWell));
}

QVariantList Attention::items() const
{
    return itemsOf(all(), m_can);
}

QString Attention::acting() const
{
    return m_acting;
}

QVariantMap Attention::outcome() const
{
    return m_outcome;
}

void Attention::tellBluetooth(bool there, bool on)
{
    const QVariantMap fact = there ? QVariantMap{{u"ok"_s, on}} : QVariantMap();
    if (fact != m_bluetooth) {
        m_bluetooth = fact;
        Q_EMIT changed();
    }
}

void Attention::check()
{
    if (m_checking) {
        m_checkAgain = true; // (what is being read may be from before what was just done)
        return;
    }
    m_checking = true;
    NgChecks::read(this, [this](const QVariantMap &facts) {
        m_checking = false;
        const bool old = std::exchange(m_checkAgain, false);
        read(facts);
        if (old) {
            check();
        }
    });
}

void Attention::read(const QVariantMap &found)
{
    QVariantMap facts = found;
    // (the fact is what is written: until who locks the screen has read it, all is as it was)
    if (m_acting == "lock"_L1 && !m_lockHeard) {
        facts.insert(m_acting, m_facts.value(m_acting));
    }
    const bool news = facts != m_facts;
    const QStringList ignored = NgChecks::stillIgnored(facts); // (it may have been changed in the page "Check-up")
    const bool otherIgnored = ignored != m_ignored;
    m_ignored = ignored;
    if (!m_ignored.contains(m_justIgnored)) {
        m_justIgnored.clear();
        m_stillIgnored = false;
    }
    const bool first = !std::exchange(m_ready, true);
    m_facts = facts;
    // (what came of it goes with what it was about: the same thing may be back one day)
    const QVariantList left = items();
    const bool over = !m_outcome.isEmpty() && std::none_of(left.cbegin(), left.cend(), [this](const QVariant &item) {
        return item.toMap().value(u"key"_s) == m_outcome.value(u"key"_s);
    });
    if (over) {
        m_outcome.clear();
    }
    if (!m_acting.isEmpty() && !m_opening.isActive()) {
        if (isPutRight(m_acting, facts)) {
            end(m_acting, u"done"_s);
        } else if (--m_looks <= 0) {
            end(m_acting, u"unsure"_s);
        } else {
            QTimer::singleShot(Pause, this, &Attention::check);
        }
    }
    if (news || first || over || otherIgnored) {
        Q_EMIT changed();
    }
    if (news) {
        Q_EMIT factsChanged();
    }
}

void Attention::end(const QString &key, const QString &result)
{
    m_outcome = {{u"key"_s, key}, {u"result"_s, result}}; // (first: the key may be the one being acted on)
    m_acting.clear();
    Q_EMIT changed();
}

void Attention::launch(const QString &key, const QString &program, const QStringList &arguments)
{
    if (!QProcess::startDetached(program, arguments)) {
        end(key, u"failed"_s);
        return;
    }
    m_acting = key;
    m_outcome.clear();
    m_opening.start();
    Q_EMIT changed();
}

void Attention::act(const QString &key)
{
    if (!m_acting.isEmpty()) {
        return;
    }
    QString action;
    const QVariantList items = this->items();
    for (const QVariant &item : items) {
        if (item.toMap().value(u"key"_s) == key) {
            action = item.toMap().value(u"action"_s).toString();
        }
    }
    if (action == "space"_L1) {
        launch(key, SpaceProgram, {QDir::homePath()});
    } else if (action == "updates"_L1) {
        launch(key, UpdatesProgram, {u"--mode"_s, u"update"_s});
    } else if (action == "fix"_L1) {
        m_lockHeard = false;
        const auto heard = [this](bool heard) {
            m_lockHeard = heard;
        };
        if (!(key == "lock"_L1 ? NgChecks::turnOnScreenLock(this, heard) : NgChecks::turnOnNightLight())) {
            end(key, u"failed"_s);
            check();
            return;
        }
        m_acting = key;
        m_looks = Looks;
        m_outcome.clear();
        Q_EMIT changed();
        QTimer::singleShot(Pause, this, &Attention::check);
    }
}

void Attention::ignore(const QString &key)
{
    const QVariantList items = this->items();
    if (!m_acting.isEmpty() || std::none_of(items.cbegin(), items.cend(), [&key](const QVariant &item) {
            return item.toMap().value(u"key"_s) == key;
        })) {
        return;
    }
    if (!NgChecks::setIgnored(key, true)) {
        end(key, u"unsaved"_s);
        return;
    }
    m_ignored = NgChecks::ignored();
    m_justIgnored = key;
    m_stillIgnored = false;
    if (m_outcome.value(u"key"_s) == key) {
        m_outcome.clear();
    }
    Q_EMIT changed();
}

void Attention::takeBack()
{
    if (m_justIgnored.isEmpty()) {
        return;
    }
    m_stillIgnored = !NgChecks::setIgnored(m_justIgnored, false);
    if (!m_stillIgnored) {
        m_ignored = NgChecks::ignored();
        m_justIgnored.clear();
    }
    Q_EMIT changed();
}

void Attention::dismiss()
{
    if (!m_outcome.isEmpty() || !m_justIgnored.isEmpty()) {
        m_outcome.clear();
        m_justIgnored.clear();
        m_stillIgnored = false;
        Q_EMIT changed();
    }
}

#include "moc_attention.cpp"
