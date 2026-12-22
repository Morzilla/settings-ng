/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QAbstractListModel>

// A Wi-Fi network as one sees it: a name, whatever the access points and the cards behind it
struct Network {
    enum Lock {
        Open,
        Password,
        Company, // (802.1x: a user name, a certificate…)
    };
    enum State {
        Idle,
        Connecting,
        Connected,
    };
    QString name;
    int signal = 0; // (percent)
    int lock = Open;
    bool wep = false;
    bool sae = false; // (WPA3 alone: its password may be of any length)
    bool known = false;
    int state = Idle;
    bool gone = false; // (no longer heard, but kept in its place while the list is held)
    QString connection; // (the saved one's path)
    QString device;
    QString accessPoint;

    bool operator==(const Network &other) const = default;
};

// The networks near you, the known ones first, then by signal. While the list is held (the pointer is over it, a row is
// open) nothing moves: what is new goes to the end, what is gone stays, marked.
class Nearby : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(bool held READ held WRITE setHeld NOTIFY heldChanged)
    Q_PROPERTY(QString filter READ filter WRITE setFilter NOTIFY filterChanged)
    // how many rows at most; 0: all
    Q_PROPERTY(int most READ most WRITE setMost NOTIFY mostChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    // how many there are, and how many answer the filter, before the cut
    Q_PROPERTY(int total READ total NOTIFY countChanged)
    Q_PROPERTY(int matches READ matches NOTIFY countChanged)

public:
    enum Role {
        NameRole = Qt::UserRole + 1,
        BarsRole,
        LockRole,
        WepRole,
        SaeRole,
        KnownRole,
        StateRole,
        GoneRole,
        ConnectionRole,
        DeviceRole,
        AccessPointRole,
    };

    using QAbstractListModel::QAbstractListModel;

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    // 0 to 4: finer than this, the order would change at every breath
    static int bars(int signal);
    // one entry per name, the strongest of those that share it; a known one wins over one that is not
    static QList<Network> merged(const QList<Network> &heard);

    void setNetworks(const QList<Network> &heard);
    const Network *find(const QString &name) const;

    bool held() const;
    void setHeld(bool held);
    QString filter() const;
    void setFilter(const QString &filter);
    int most() const;
    void setMost(int most);
    int count() const;
    int total() const;
    int matches() const;

Q_SIGNALS:
    void heldChanged();
    void filterChanged();
    void mostChanged();
    void countChanged();

private:
    void arrange();
    void updateInPlace();
    void show(const QList<Network> &wanted);

    QList<Network> m_all; // (as last heard, sorted)
    QList<Network> m_rows;
    QString m_filter;
    int m_most = 0;
    int m_matches = 0;
    bool m_held = false;
};
