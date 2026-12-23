/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The list of the networks near: one row per name, the order, and that nothing moves while it is held
#include "nearby.h"

#include <QAbstractItemModelTester>
#include <QSignalSpy>
#include <QTest>

using namespace Qt::StringLiterals;

namespace
{
Network net(const QString &name, int signal, bool known = false, int state = Network::Idle)
{
    Network network;
    network.name = name;
    network.signal = signal;
    network.known = known;
    network.state = state;
    network.accessPoint = name + QString::number(signal);
    return network;
}

QStringList names(const Nearby &model)
{
    QStringList result;
    for (int row = 0; row < model.rowCount(); ++row) {
        result.append(model.data(model.index(row), Nearby::NameRole).toString());
    }
    return result;
}
}

class NearbyTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void oneRowPerName();
    void knownFirstThenSignal();
    void theOneInUseIsNotListed();
    void nothingMovesWhileHeld();
    void theLastOneStaysWhileHeld();
    void theConnectedOneStaysWhileHeld();
    void aRowKeepsItsItem();
    void filterAndCut();
};

void NearbyTest::oneRowPerName()
{
    const auto merged = Nearby::merged({net(u"casa"_s, 40), net(u"casa"_s, 80), net(u""_s, 90), net(u"bar"_s, 30), net(u"casa"_s, 60)});
    QCOMPARE(merged.size(), 2);
    QCOMPARE(merged.at(0).accessPoint, u"casa80"_s);
    // (the one in use wins over a stronger one of the same name)
    const auto used = Nearby::merged({net(u"casa"_s, 80), net(u"casa"_s, 40, false, Network::Connected)});
    QCOMPARE(used.at(0).state, int(Network::Connected));
}

void NearbyTest::knownFirstThenSignal()
{
    Nearby model;
    QAbstractItemModelTester tester(&model);
    model.setNetworks({net(u"forte"_s, 90), net(u"nota"_s, 20, true), net(u"media"_s, 60), net(u"altra"_s, 88)});
    // (88 and 90 are as strong to the eye: by name)
    QCOMPARE(names(model), QStringList({u"nota"_s, u"altra"_s, u"forte"_s, u"media"_s}));
}

void NearbyTest::theOneInUseIsNotListed()
{
    Nearby model;
    model.setNetworks({net(u"casa"_s, 90, true, Network::Connected), net(u"bar"_s, 50)});
    QCOMPARE(names(model), QStringList({u"bar"_s}));
    QCOMPARE(model.total(), 2);
}

void NearbyTest::nothingMovesWhileHeld()
{
    Nearby model;
    QAbstractItemModelTester tester(&model);
    model.setNetworks({net(u"a"_s, 90), net(u"b"_s, 60), net(u"c"_s, 40)});
    model.setHeld(true);
    model.setNetworks({net(u"nuova"_s, 99), net(u"c"_s, 95), net(u"a"_s, 20)});
    QCOMPARE(names(model), QStringList({u"a"_s, u"b"_s, u"c"_s, u"nuova"_s}));
    QCOMPARE(model.data(model.index(1), Nearby::GoneRole).toBool(), true);
    QCOMPARE(model.data(model.index(2), Nearby::BarsRole).toInt(), 4);
    model.setHeld(false);
    QCOMPARE(names(model), QStringList({u"c"_s, u"nuova"_s, u"a"_s}));
}

void NearbyTest::theLastOneStaysWhileHeld()
{
    Nearby model;
    model.setNetworks({net(u"a"_s, 90)});
    model.setHeld(true);
    model.setNetworks({});
    // (nothing is heard, but there is a row to show)
    QCOMPARE(model.total(), 0);
    QCOMPARE(model.count(), 1);
    QCOMPARE(model.data(model.index(0), Nearby::GoneRole).toBool(), true);
    model.setHeld(false);
    QCOMPARE(model.count(), 0);
}

void NearbyTest::theConnectedOneStaysWhileHeld()
{
    Nearby model;
    model.setNetworks({net(u"a"_s, 90), net(u"b"_s, 60)});
    model.setHeld(true);
    model.setNetworks({net(u"a"_s, 90, true, Network::Connected), net(u"b"_s, 60)});
    QCOMPARE(names(model), QStringList({u"a"_s, u"b"_s}));
    QCOMPARE(model.data(model.index(0), Nearby::StateRole).toInt(), int(Network::Connected));
    model.setHeld(false);
    QCOMPARE(names(model), QStringList({u"b"_s}));
}

void NearbyTest::aRowKeepsItsItem()
{
    Nearby model;
    QAbstractItemModelTester tester(&model);
    model.setNetworks({net(u"a"_s, 90), net(u"b"_s, 60), net(u"c"_s, 40)});
    QSignalSpy removed(&model, &QAbstractItemModel::rowsRemoved);
    QSignalSpy reset(&model, &QAbstractItemModel::modelReset);
    model.setNetworks({net(u"a"_s, 20), net(u"b"_s, 60), net(u"c"_s, 95)});
    QCOMPARE(names(model), QStringList({u"c"_s, u"b"_s, u"a"_s}));
    QCOMPARE(removed.count() + reset.count(), 0);
}

void NearbyTest::filterAndCut()
{
    Nearby model;
    model.setMost(2);
    model.setNetworks({net(u"Casa"_s, 90), net(u"bar"_s, 60), net(u"casale"_s, 40)});
    QCOMPARE(names(model), QStringList({u"Casa"_s, u"bar"_s}));
    QCOMPARE(model.matches(), 3);
    model.setHeld(true);
    model.setFilter(u"CASA"_s);
    QCOMPARE(names(model), QStringList({u"Casa"_s, u"casale"_s}));
    QCOMPARE(model.matches(), 2);
}

QTEST_GUILESS_MAIN(NearbyTest)
#include "nearbytest.moc"
