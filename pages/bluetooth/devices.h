/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QAbstractListModel>
#include <QStringList>

struct BluetoothDevice {
    QString path;
    QString name;
    bool named = true; // (nameless: its address is all there is)
    QString address;
    QString icon; // (as BlueZ calls it: audio-headset, input-mouse…)
    uint deviceClass = 0;
    int appearance = 0; // (what a Low Energy device says it is)
    QStringList uuids;
    int battery = -1;
    bool connected = false;
    bool trusted = false;
    bool blocked = false;
    QString action; // "connecting", "disconnecting" or ""
    QString failure; // how the last attempt ended, one of reasonOf's words
    bool gone = false; // (no longer there, but kept in its place while the list is held)

    bool operator==(const BluetoothDevice &other) const = default;

    // a mouse, a keyboard, a pen: one may be using it to give orders to this very page
    bool isInput() const;
    // the ones connected first, then by name
    static void sort(QList<BluetoothDevice> &devices);
    // BlueZ's error, in one word: "off", "busy", "silent" (did not answer), "refused", "code" (wrong), "keys" (it no
    // longer knows this computer), "service" (nothing here to use it with), "gone", "other"
    static QString reasonOf(const QString &error, const QString &message);
};

// Some devices, in the order they are given. While the list is held (the pointer is over it, a row is open) nothing
// moves: what is new goes to the end, what is gone stays, marked.
class Devices : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(bool held READ held WRITE setHeld NOTIFY heldChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    enum Role {
        PathRole = Qt::UserRole + 1,
        NameRole,
        NamedRole,
        AddressRole,
        IconRole,
        ClassRole,
        AppearanceRole,
        UuidsRole,
        BatteryRole,
        ConnectedRole,
        TrustedRole,
        BlockedRole,
        ActionRole,
        FailureRole,
        GoneRole,
        InputRole,
    };

    using QAbstractListModel::QAbstractListModel;

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setDevices(const QList<BluetoothDevice> &devices);
    // its row goes at once, also while the list is held: one asked for it
    void drop(const QString &path);

    bool held() const;
    void setHeld(bool held);
    int count() const;

Q_SIGNALS:
    void heldChanged();
    void countChanged();

private:
    void arrange();
    void updateInPlace();

    QList<BluetoothDevice> m_all;
    QList<BluetoothDevice> m_rows;
    bool m_held = false;
};
