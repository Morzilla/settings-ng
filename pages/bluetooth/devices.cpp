/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "devices.h"

#include <algorithm>

using namespace Qt::StringLiterals;

namespace
{
qsizetype indexOf(const QList<BluetoothDevice> &list, const QString &path, qsizetype from = 0)
{
    for (qsizetype i = from; i < list.size(); ++i) {
        if (list.at(i).path == path) {
            return i;
        }
    }
    return -1;
}
}

bool BluetoothDevice::isInput() const
{
    if (icon.startsWith("input-"_L1)) {
        return icon != "input-gaming"_L1;
    }
    const uint major = deviceClass >> 8 & 0x1f;
    // (0x3c1 to 0x3c5, without the joystick and the gamepad: keyboard, mouse, tablet)
    return (major == 5 && (deviceClass & 0xc0)) || appearance == 0x3c1 || appearance == 0x3c2 || appearance == 0x3c5;
}

void BluetoothDevice::sort(QList<BluetoothDevice> &devices)
{
    std::stable_sort(devices.begin(), devices.end(), [](const BluetoothDevice &a, const BluetoothDevice &b) {
        if (a.connected != b.connected) {
            return a.connected;
        }
        const int names = QString::localeAwareCompare(a.name, b.name);
        return names != 0 ? names < 0 : a.path < b.path;
    });
}

QString BluetoothDevice::reasonOf(const QString &error, const QString &message)
{
    const auto says = [&message](std::initializer_list<QLatin1StringView> words) {
        return std::any_of(words.begin(), words.end(), [&message](QLatin1StringView word) {
            return message.contains(word, Qt::CaseInsensitive);
        });
    };
    const QString name = error.section(u'.', -1);
    if (name == "NotReady"_L1 || says({"not-powered"_L1, "adapter-not-powered"_L1})) {
        return u"off"_s;
    }
    if (name == "InProgress"_L1 || says({"connection-busy"_L1})) {
        return u"busy"_s;
    }
    if (name == "DoesNotExist"_L1 || name == "UnknownObject"_L1 || name == "UnknownMethod"_L1) {
        return u"gone"_s;
    }
    if (says({"key-missing"_L1})) {
        return u"keys"_s;
    }
    if (name == "AuthenticationFailed"_L1) {
        return u"code"_s;
    }
    if (name == "AuthenticationRejected"_L1 || name == "AuthenticationCanceled"_L1 || name == "Rejected"_L1 || says({"refused"_L1})) {
        return u"refused"_s;
    }
    if (name == "NotAvailable"_L1 || name == "ProfileUnavailable"_L1 || says({"profile-unavailable"_L1, "protocol not available"_L1})) {
        return u"service"_s;
    }
    if (name == "NoReply"_L1 || name == "TimedOut"_L1 || name == "Timeout"_L1 || name == "AuthenticationTimeout"_L1 || name == "ConnectionAttemptFailed"_L1
        || says({"timeout"_L1, "host is down"_L1, "abort-by-local"_L1, "unknown-error"_L1})) {
        return u"silent"_s;
    }
    return u"other"_s;
}

int Devices::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

QVariant Devices::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid)) {
        return {};
    }
    const BluetoothDevice &device = m_rows.at(index.row());
    switch (role) {
    case PathRole:
        return device.path;
    case Qt::DisplayRole:
    case NameRole:
        return device.name;
    case NamedRole:
        return device.named;
    case AddressRole:
        return device.address;
    case IconRole:
        return device.icon;
    case ClassRole:
        return device.deviceClass;
    case AppearanceRole:
        return device.appearance;
    case UuidsRole:
        return device.uuids;
    case BatteryRole:
        return device.battery;
    case ConnectedRole:
        return device.connected;
    case TrustedRole:
        return device.trusted;
    case BlockedRole:
        return device.blocked;
    case ActionRole:
        return device.action;
    case FailureRole:
        return device.failure;
    case GoneRole:
        return device.gone;
    case InputRole:
        return device.isInput();
    }
    return {};
}

QHash<int, QByteArray> Devices::roleNames() const
{
    return {
        {PathRole, "path"},
        {NameRole, "deviceName"},
        {NamedRole, "named"},
        {AddressRole, "address"},
        {IconRole, "bluezIcon"},
        {ClassRole, "deviceClass"},
        {AppearanceRole, "appearance"},
        {UuidsRole, "uuids"},
        {BatteryRole, "battery"},
        {ConnectedRole, "connected"},
        {TrustedRole, "trusted"},
        {BlockedRole, "blocked"},
        {ActionRole, "action"},
        {FailureRole, "failure"},
        {GoneRole, "gone"},
        {InputRole, "input"},
    };
}

void Devices::setDevices(const QList<BluetoothDevice> &devices)
{
    if (devices == m_all) {
        return;
    }
    m_all = devices;
    if (m_held) {
        updateInPlace();
    } else {
        arrange();
    }
}

void Devices::drop(const QString &path)
{
    const auto known = indexOf(m_all, path);
    if (known >= 0) {
        m_all.removeAt(known);
    }
    const int row = indexOf(m_rows, path);
    if (row >= 0) {
        beginRemoveRows({}, row, row);
        m_rows.removeAt(row);
        endRemoveRows();
        Q_EMIT countChanged();
    }
}

void Devices::updateInPlace()
{
    const auto before = m_rows.size();
    for (int row = 0; row < m_rows.size(); ++row) {
        const auto now = indexOf(m_all, m_rows.at(row).path);
        BluetoothDevice next = now < 0 ? m_rows.at(row) : m_all.at(now);
        if (now < 0) {
            next.gone = true;
            next.connected = false;
            next.battery = -1;
            next.action.clear();
        }
        if (next != m_rows.at(row)) {
            m_rows[row] = next;
            Q_EMIT dataChanged(index(row), index(row));
        }
    }
    for (const BluetoothDevice &device : std::as_const(m_all)) {
        if (indexOf(m_rows, device.path) < 0) {
            beginInsertRows({}, m_rows.size(), m_rows.size());
            m_rows.append(device);
            endInsertRows();
        }
    }
    if (m_rows.size() != before) {
        Q_EMIT countChanged();
    }
}

// from the rows of now to the wanted ones, by moves: a row that stays keeps its item, and with it the focus
void Devices::arrange()
{
    const auto before = m_rows.size();
    for (int row = m_rows.size() - 1; row >= 0; --row) {
        if (indexOf(m_all, m_rows.at(row).path) < 0) {
            beginRemoveRows({}, row, row);
            m_rows.removeAt(row);
            endRemoveRows();
        }
    }
    for (int row = 0; row < m_all.size(); ++row) {
        const int now = indexOf(m_rows, m_all.at(row).path, row);
        if (now < 0) {
            beginInsertRows({}, row, row);
            m_rows.insert(row, m_all.at(row));
            endInsertRows();
            continue;
        }
        if (now != row) {
            beginMoveRows({}, now, now, {}, row);
            m_rows.move(now, row);
            endMoveRows();
        }
        if (m_rows.at(row) != m_all.at(row)) {
            m_rows[row] = m_all.at(row);
            Q_EMIT dataChanged(index(row), index(row));
        }
    }
    if (m_rows.size() != before) {
        Q_EMIT countChanged();
    }
}

bool Devices::held() const
{
    return m_held;
}

void Devices::setHeld(bool held)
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

int Devices::count() const
{
    return m_rows.size();
}
