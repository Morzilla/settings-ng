/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "nearby.h"

#include <algorithm>

int Nearby::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

QVariant Nearby::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid)) {
        return {};
    }
    const Network &network = m_rows.at(index.row());
    switch (role) {
    case Qt::DisplayRole:
    case NameRole:
        return network.name;
    case BarsRole:
        return network.gone ? 0 : bars(network.signal);
    case LockRole:
        return network.lock;
    case WepRole:
        return network.wep;
    case SaeRole:
        return network.sae;
    case KnownRole:
        return network.known;
    case StateRole:
        return network.state;
    case GoneRole:
        return network.gone;
    case ConnectionRole:
        return network.connection;
    case DeviceRole:
        return network.device;
    case AccessPointRole:
        return network.accessPoint;
    }
    return {};
}

QHash<int, QByteArray> Nearby::roleNames() const
{
    // ("network…": "name" and "state" are properties of every item)
    return {
        {NameRole, "networkName"},
        {BarsRole, "bars"},
        {LockRole, "lock"},
        {WepRole, "wep"},
        {SaeRole, "sae"},
        {KnownRole, "known"},
        {StateRole, "networkState"},
        {GoneRole, "gone"},
        {ConnectionRole, "connection"},
        {DeviceRole, "device"},
        {AccessPointRole, "accessPoint"},
    };
}

int Nearby::bars(int signal)
{
    return signal >= 75 ? 4 : signal >= 55 ? 3 : signal >= 35 ? 2 : signal >= 15 ? 1 : 0;
}

QList<Network> Nearby::merged(const QList<Network> &heard)
{
    QList<Network> result;
    for (const Network &one : heard) {
        // (a hidden network has no name)
        if (one.name.isEmpty()) {
            continue;
        }
        const auto same = std::find_if(result.begin(), result.end(), [&one](const Network &other) {
            return other.name == one.name;
        });
        if (same == result.end()) {
            result.append(one);
            continue;
        }
        const auto rank = [](const Network &network) {
            return std::make_tuple(network.state, network.known, network.signal);
        };
        if (rank(one) > rank(*same)) {
            *same = one;
        }
    }
    return result;
}

void Nearby::setNetworks(const QList<Network> &heard)
{
    QList<Network> all = merged(heard);
    std::stable_sort(all.begin(), all.end(), [](const Network &a, const Network &b) {
        if (a.known != b.known) {
            return a.known;
        }
        if (bars(a.signal) != bars(b.signal)) {
            return bars(a.signal) > bars(b.signal);
        }
        return QString::localeAwareCompare(a.name, b.name) < 0;
    });
    if (all == m_all) {
        return;
    }
    m_all = all;
    if (m_held) {
        updateInPlace();
    } else {
        arrange();
    }
}

const Network *Nearby::find(const QString &name) const
{
    for (const QList<Network> *list : {&m_all, &m_rows}) {
        const auto found = std::find_if(list->cbegin(), list->cend(), [&name](const Network &network) {
            return network.name == name;
        });
        if (found != list->cend()) {
            return &*found;
        }
    }
    return nullptr;
}

void Nearby::updateInPlace()
{
    for (int row = 0; row < m_rows.size(); ++row) {
        const auto now = std::find_if(m_all.cbegin(), m_all.cend(), [name = m_rows.at(row).name](const Network &network) {
            return network.name == name;
        });
        Network next = now != m_all.cend() ? *now : m_rows.at(row);
        if (now == m_all.cend()) {
            next.gone = true;
            next.state = Network::Idle;
        }
        if (next != m_rows.at(row)) {
            m_rows[row] = next;
            Q_EMIT dataChanged(index(row), index(row));
        }
    }
    int matches = 0;
    for (const Network &network : std::as_const(m_all)) {
        if (network.state == Network::Connected || !network.name.contains(m_filter, Qt::CaseInsensitive)) {
            continue;
        }
        ++matches;
        const bool shown = std::any_of(m_rows.cbegin(), m_rows.cend(), [&network](const Network &row) {
            return row.name == network.name;
        });
        if (!shown && (m_most == 0 || m_rows.size() < m_most)) {
            beginInsertRows({}, m_rows.size(), m_rows.size());
            m_rows.append(network);
            endInsertRows();
        }
    }
    m_matches = matches;
    Q_EMIT countChanged();
}

void Nearby::arrange()
{
    QList<Network> wanted;
    for (const Network &network : std::as_const(m_all)) {
        // (the one in use is at the top of the page)
        if (network.state != Network::Connected && network.name.contains(m_filter, Qt::CaseInsensitive)) {
            wanted.append(network);
        }
    }
    m_matches = wanted.size();
    if (m_most > 0 && wanted.size() > m_most) {
        wanted.resize(m_most);
    }
    show(wanted);
    Q_EMIT countChanged();
}

// from the rows of now to the wanted ones, by moves: a row that stays keeps its item, and with it the focus
void Nearby::show(const QList<Network> &wanted)
{
    const auto rowOf = [this](const QString &name, int from) {
        for (int row = from; row < m_rows.size(); ++row) {
            if (m_rows.at(row).name == name) {
                return row;
            }
        }
        return -1;
    };
    for (int row = m_rows.size() - 1; row >= 0; --row) {
        const bool stays = std::any_of(wanted.cbegin(), wanted.cend(), [name = m_rows.at(row).name](const Network &network) {
            return network.name == name;
        });
        if (!stays) {
            beginRemoveRows({}, row, row);
            m_rows.removeAt(row);
            endRemoveRows();
        }
    }
    for (int row = 0; row < wanted.size(); ++row) {
        const int now = rowOf(wanted.at(row).name, row);
        if (now < 0) {
            beginInsertRows({}, row, row);
            m_rows.insert(row, wanted.at(row));
            endInsertRows();
            continue;
        }
        if (now != row) {
            beginMoveRows({}, now, now, {}, row);
            m_rows.move(now, row);
            endMoveRows();
        }
        if (m_rows.at(row) != wanted.at(row)) {
            m_rows[row] = wanted.at(row);
            Q_EMIT dataChanged(index(row), index(row));
        }
    }
}

bool Nearby::held() const
{
    return m_held;
}

void Nearby::setHeld(bool held)
{
    if (m_held == held) {
        return;
    }
    m_held = held;
    Q_EMIT heldChanged();
    if (!m_held) {
        arrange();
    }
}

QString Nearby::filter() const
{
    return m_filter;
}

void Nearby::setFilter(const QString &filter)
{
    if (m_filter == filter) {
        return;
    }
    m_filter = filter;
    Q_EMIT filterChanged();
    // (asked for by hand: also while held)
    arrange();
}

int Nearby::most() const
{
    return m_most;
}

void Nearby::setMost(int most)
{
    if (m_most == most) {
        return;
    }
    m_most = most;
    Q_EMIT mostChanged();
    arrange();
}

int Nearby::count() const
{
    return m_rows.size();
}

int Nearby::total() const
{
    return m_all.size();
}

int Nearby::matches() const
{
    return m_matches;
}
