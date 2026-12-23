/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QDBusContext>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QObject>

// Who answers BlueZ's questions while a device is being paired from this page. BlueZ asks the agent of the program that
// began the pairing: this one is never made the system's (that stays Plasma's, for the requests that come from outside),
// it is there only as long as the pairing, and it speaks only for the device that one chose.
class PairingAgent : public QObject, protected QDBusContext
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.bluez.Agent1")

public:
    explicit PairingAgent(QObject *parent = nullptr);
    ~PairingAgent() override;

    // for this device, from BlueZ's own address on the bus; false: it could not be put on the bus
    bool begin(const QString &device, const QString &bluez);
    void end();
    QString path() const;

    // the answer to the question asked
    void accept();
    void refuse();
    void write(const QString &code);

Q_SIGNALS:
    // kind: "confirm" (is the code the same there?), "type" (write this code there), "pin" (what is its code?),
    // "digits" (the same, only numbers), "allow" (yes or no)
    void asked(const QString &kind, const QString &code, int entered);
    void withdrawn();

public Q_SLOTS:
    // org.bluez.Agent1
    void Release();
    QString RequestPinCode(const QDBusObjectPath &device);
    void DisplayPinCode(const QDBusObjectPath &device, const QString &code);
    uint RequestPasskey(const QDBusObjectPath &device);
    void DisplayPasskey(const QDBusObjectPath &device, uint passkey, ushort entered);
    void RequestConfirmation(const QDBusObjectPath &device, uint passkey);
    void RequestAuthorization(const QDBusObjectPath &device);
    void AuthorizeService(const QDBusObjectPath &device, const QString &uuid);
    void Cancel();

private:
    bool mine(const QDBusObjectPath &device);
    void ask(const QString &kind, const QString &code = {});
    static QString digits(uint passkey);

    QString m_path;
    QString m_device;
    QString m_bluez;
    QString m_kind; // (of the question that waits for an answer)
    QDBusMessage m_question;
    bool m_registered = false;
};
