/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// When a new password has proved right or wrong, from what NetworkManager says of the attempt and of the card
#include "unproven.h"

#include <QTest>

namespace NM = NetworkManager;
using Active = NM::ActiveConnection;
using Device = NM::Device;
using Verdict = Unproven::Verdict;

class UnprovenTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void verdict_data()
    {
        QTest::addColumn<int>("attempt");
        QTest::addColumn<int>("card");
        QTest::addColumn<int>("reason");
        QTest::addColumn<int>("verdict");
        const auto row = [](const char *name, Active::State attempt, Device::State card, Device::StateChangeReason reason, Verdict verdict) {
            QTest::newRow(name) << int(attempt) << int(card) << int(reason) << int(verdict);
        };
        row("not on the card yet", Active::Activating, Device::UnknownState, Device::NoReason, Verdict::Waiting);
        row("begins", Active::Activating, Device::ConfiguringHardware, Device::NoReason, Verdict::Waiting);
        // (the first time it is asked for is no refusal)
        row("asks", Active::Activating, Device::NeedAuth, Device::NoReason, Verdict::Waiting);
        row("asks again", Active::Activating, Device::NeedAuth, Device::AuthSupplicantDisconnectReason, Verdict::Over);
        row("refused", Active::Activating, Device::NeedAuth, Device::AuthSupplicantFailedReason, Verdict::Over);
        row("address", Active::Activating, Device::ConfiguringIp, Device::NoReason, Verdict::Right);
        row("connected", Active::Activated, Device::Activated, Device::NoReason, Verdict::Right);
        row("fails", Active::Activating, Device::Failed, Device::AuthSupplicantTimeoutReason, Verdict::Waiting);
        row("failed", Active::Deactivated, Device::Failed, Device::NoSecretsReason, Verdict::Over);
        row("goes away", Active::Deactivating, Device::Deactivating, Device::UserRequestedReason, Verdict::Over);
    }
    void verdict()
    {
        QFETCH(int, attempt);
        QFETCH(int, card);
        QFETCH(int, reason);
        QTEST(int(Unproven::verdict(Active::State(attempt), Device::State(card), Device::StateChangeReason(reason))), "verdict");
    }
};

QTEST_GUILESS_MAIN(UnprovenTest)
#include "unproventest.moc"
