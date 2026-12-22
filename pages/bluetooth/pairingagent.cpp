/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "pairingagent.h"

#include <QDBusConnection>

using namespace Qt::StringLiterals;

namespace
{
constexpr auto Rejected = "org.bluez.Error.Rejected"_L1;
}

PairingAgent::PairingAgent(QObject *parent)
    : QObject(parent)
{
    // (two pages may be alive at once, in one program)
    static int number = 0;
    m_path = u"/org/ng/settings/BluetoothAgent%1"_s.arg(++number);
}

PairingAgent::~PairingAgent()
{
    end();
}

bool PairingAgent::begin(const QString &device, const QString &bluez)
{
    end();
    m_device = device;
    m_bluez = bluez;
    m_registered = QDBusConnection::systemBus().registerObject(m_path, this, QDBusConnection::ExportAllSlots);
    return m_registered;
}

void PairingAgent::end()
{
    refuse();
    if (m_registered) {
        QDBusConnection::systemBus().unregisterObject(m_path);
        m_registered = false;
    }
    m_device.clear();
}

QString PairingAgent::path() const
{
    return m_path;
}

QString PairingAgent::digits(uint passkey)
{
    return u"%1"_s.arg(passkey, 6, 10, QLatin1Char('0'));
}

bool PairingAgent::mine(const QDBusObjectPath &device)
{
    if (calledFromDBus() && message().service() == m_bluez && !m_device.isEmpty() && device.path() == m_device) {
        return true;
    }
    if (calledFromDBus()) {
        sendErrorReply(Rejected, u"Not the device being paired"_s);
    }
    return false;
}

void PairingAgent::ask(const QString &kind, const QString &code)
{
    refuse();
    setDelayedReply(true);
    m_question = message();
    m_kind = kind;
    Q_EMIT asked(kind, code, 0);
}

void PairingAgent::accept()
{
    if (m_kind == "confirm"_L1 || m_kind == "allow"_L1) {
        m_kind.clear();
        QDBusConnection::systemBus().send(m_question.createReply());
    }
}

void PairingAgent::write(const QString &code)
{
    if (m_kind == "pin"_L1) {
        m_kind.clear();
        QDBusConnection::systemBus().send(m_question.createReply(code));
    } else if (m_kind == "digits"_L1) {
        m_kind.clear();
        QDBusConnection::systemBus().send(m_question.createReply(code.toUInt()));
    }
}

void PairingAgent::refuse()
{
    if (!m_kind.isEmpty()) {
        m_kind.clear();
        QDBusConnection::systemBus().send(m_question.createErrorReply(Rejected, u"Refused"_s));
    }
}

void PairingAgent::Release()
{
}

QString PairingAgent::RequestPinCode(const QDBusObjectPath &device)
{
    if (mine(device)) {
        ask(u"pin"_s);
    }
    return {};
}

void PairingAgent::DisplayPinCode(const QDBusObjectPath &device, const QString &code)
{
    if (mine(device)) {
        Q_EMIT asked(u"type"_s, code, 0);
    }
}

uint PairingAgent::RequestPasskey(const QDBusObjectPath &device)
{
    if (mine(device)) {
        ask(u"digits"_s);
    }
    return 0;
}

void PairingAgent::DisplayPasskey(const QDBusObjectPath &device, uint passkey, ushort entered)
{
    if (mine(device)) {
        Q_EMIT asked(u"type"_s, digits(passkey), entered);
    }
}

void PairingAgent::RequestConfirmation(const QDBusObjectPath &device, uint passkey)
{
    if (mine(device)) {
        ask(u"confirm"_s, digits(passkey));
    }
}

void PairingAgent::RequestAuthorization(const QDBusObjectPath &device)
{
    if (mine(device)) {
        ask(u"allow"_s);
    }
}

void PairingAgent::AuthorizeService(const QDBusObjectPath &device, const QString &uuid)
{
    // (the device that one has just asked to pair: its own services are what it is wanted for)
    Q_UNUSED(uuid)
    mine(device);
}

void PairingAgent::Cancel()
{
    if (calledFromDBus() && message().service() == m_bluez) {
        m_kind.clear();
        Q_EMIT withdrawn();
    }
}
