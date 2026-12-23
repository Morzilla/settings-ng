/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>
#include <QVariantMap>

// The pointing devices as KWin describes them (the properties of org.kde.KWin.InputDevice): which ones are really
// pointers, of what kind, and what is left to point with if one of them is turned off
namespace NgPointers
{
enum class Kind {
    None,
    Touchpad,
    Mouse,
    Stick, // a TrackPoint, or the like of other makers
};

struct Device {
    QString sysName;
    Kind kind = Kind::None;
    QVariantMap properties;
    // the kernel's: which bus it is on (BUS_* of linux/input.h; 0: not known), and whether it comes through uhid
    uint bus = 0;
    bool uhid = false;

    QString name() const;
    bool enabled() const;
    // (made by a program: it moves nothing by hand. To KWin every Bluetooth device is one too: BlueZ makes them by uhid)
    bool isVirtual() const;
    // on USB or Bluetooth: it can be unplugged, or run out of battery
    bool isOutside() const;
    // whether it can do what one of KWin's writable properties sets
    bool supports(const QString &property) const;
};

// inputProperties: the kernel's bit field of the device (/sys/class/input/eventN/device/properties)
Kind kindOf(const QVariantMap &properties, const QByteArray &inputProperties);

// Touchpads on I2C often come with a "Mouse" that never sends anything: not a pointer to show, nor to count on
QList<Device> withoutGhosts(QList<Device> devices);

// A device as a person sees it: some mice are two devices to the system
struct Entry {
    QString id; // (the same after it has been unplugged and plugged in again)
    QString name;
    QStringList sysNames;
};
QList<Entry> entriesOf(const QList<Device> &devices, Kind kind);

enum class Left {
    Nothing,
    Outside, // a mouse, or a touchpad or stick on USB or Bluetooth: it may be a receiver whose mouse is elsewhere
    BuiltIn,
};
// What one can still surely point with, without the devices "away". A touchpad set to rest with a mouse is not counted
// if there is one at all: libinput puts it to rest as soon as it is told to, even if that mouse is off or elsewhere.
Left leftWithout(const QList<Device> &devices, const QStringList &away);
// nothing at all to point with (here a mouse that is off does not put the touchpad to rest: turning it off wakes it)
bool isStranded(const QList<Device> &devices);

// one that puts a touchpad to rest, as libinput counts them; "on": only those that are turned on
bool hasMouse(const QList<Device> &devices, bool on = false);
}
