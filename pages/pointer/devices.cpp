/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "devices.h"

#include <QHash>

#include <algorithm>

#include <linux/input.h>

using namespace Qt::StringLiterals;

namespace NgPointers
{
namespace
{
bool flag(const QVariantMap &properties, const QString &name)
{
    return properties.value(name).toBool();
}

QString identityOf(const Device &device)
{
    return device.properties.value(u"vendor"_s).toString() + u':' + device.properties.value(u"product"_s).toString() + u':' + device.name();
}

// one thing in the hand: KWin keeps one configuration for both, or it is one device ("Razer X", "Razer X Mouse")
bool same(const Device &one, const Device &other)
{
    if (identityOf(one) == identityOf(other)) {
        return true;
    }
    const QString group = one.properties.value(u"deviceGroupId"_s).toString();
    return !group.isEmpty() && group == other.properties.value(u"deviceGroupId"_s).toString()
        && (one.name().startsWith(other.name()) || other.name().startsWith(one.name()));
}
}

QString Device::name() const
{
    return properties.value(u"name"_s).toString().simplified();
}

bool Device::enabled() const
{
    return properties.value(u"enabled"_s, true).toBool();
}

bool Device::isVirtual() const
{
    return flag(properties, u"isVirtual"_s) && !uhid;
}

bool Device::isOutside() const
{
    return bus == BUS_USB || bus == BUS_BLUETOOTH;
}

bool Device::supports(const QString &property) const
{
    if (property == "tapToClick"_L1) {
        return properties.value(u"tapFingerCount"_s).toInt() > 0;
    }
    // (KWin has no word for this one: what scrolls can scroll the other way)
    if (property == "scrollFactor"_L1) {
        return flag(properties, u"supportsNaturalScroll"_s);
    }
    static const QHash<QString, QString> twins = {
        {u"enabled"_s, u"supportsDisableEvents"_s},
        {u"pointerAcceleration"_s, u"supportsPointerAcceleration"_s},
        {u"naturalScroll"_s, u"supportsNaturalScroll"_s},
        {u"leftHanded"_s, u"supportsLeftHanded"_s},
        {u"disableWhileTyping"_s, u"supportsDisableWhileTyping"_s},
        {u"disableEventsOnExternalMouse"_s, u"supportsDisableEventsOnExternalMouse"_s},
    };
    const auto twin = twins.constFind(property);
    return twin != twins.cend() && flag(properties, *twin);
}

Kind kindOf(const QVariantMap &properties, const QByteArray &inputProperties)
{
    if (!flag(properties, u"pointer"_s)) {
        return Kind::None;
    }
    if (flag(properties, u"touchpad"_s)) {
        return Kind::Touchpad;
    }
    // The volume keys of a receiver ("Consumer Control") say they are a pointer too, for a wheel they do not have: what
    // moves no pointer and has no main button is not one
    const bool clicks = properties.value(u"supportedButtons"_s).toInt() & Qt::LeftButton;
    if (!clicks && !flag(properties, u"supportsPointerAcceleration"_s)) {
        return Kind::None;
    }
    // (INPUT_PROP_POINTING_STICK is bit 5; the last word of the field is the lowest)
    bool known = false;
    const uint bits = inputProperties.simplified().split(' ').last().toULongLong(&known, 16);
    if (known && (bits & 1u << 5)) {
        return Kind::Stick;
    }
    const QString name = properties.value(u"name"_s).toString();
    for (const auto word : {"trackpoint"_L1, "pointing stick"_L1, "pointingstick"_L1, "dualpoint stick"_L1}) {
        if (name.contains(word, Qt::CaseInsensitive)) {
            return Kind::Stick;
        }
    }
    return Kind::Mouse;
}

QList<Device> withoutGhosts(QList<Device> devices)
{
    const QList<Device> all = devices;
    devices.removeIf([&all](const Device &device) {
        const QString group = device.properties.value(u"deviceGroupId"_s).toString();
        return device.kind == Kind::Mouse && device.bus == BUS_I2C && !group.isEmpty() && std::any_of(all.cbegin(), all.cend(), [&group](const Device &other) {
            return other.kind == Kind::Touchpad && other.properties.value(u"deviceGroupId"_s).toString() == group;
        });
    });
    return devices;
}

QList<Entry> entriesOf(const QList<Device> &devices, Kind kind)
{
    QList<Entry> result;
    QList<const Device *> firsts;
    for (const Device &device : devices) {
        if (device.kind != kind) {
            continue;
        }
        const auto known = std::find_if(firsts.cbegin(), firsts.cend(), [&device](const Device *first) {
            return same(*first, device);
        });
        if (known != firsts.cend()) {
            Entry &entry = result[known - firsts.cbegin()];
            entry.sysNames.append(device.sysName);
            // (the shorter name is the thing's, the longer one says which part of it)
            if (device.name().size() < entry.name.size()) {
                entry.name = device.name();
                entry.id = identityOf(device);
            }
            continue;
        }
        firsts.append(&device);
        result.append({identityOf(device), device.name(), {device.sysName}});
    }
    return result;
}

bool hasMouse(const QList<Device> &devices, bool on)
{
    return std::any_of(devices.cbegin(), devices.cend(), [on](const Device &device) {
        // (a mouse on a bus that cannot be read is taken for one of these)
        const bool counts = (device.kind == Kind::Mouse && device.bus == 0) || (device.kind != Kind::Touchpad && device.kind != Kind::None && device.isOutside());
        return counts && !device.isVirtual() && (!on || device.enabled());
    });
}

namespace
{
Left left(const QList<Device> &devices, const QStringList &away, bool resting)
{
    Left best = Left::Nothing;
    for (const Device &device : devices) {
        if (device.kind == Kind::None || away.contains(device.sysName) || !device.enabled() || device.isVirtual()
            || (device.kind == Kind::Touchpad && resting && flag(device.properties, u"disableEventsOnExternalMouse"_s))) {
            continue;
        }
        if (device.kind != Kind::Mouse && !device.isOutside()) {
            return Left::BuiltIn;
        }
        best = Left::Outside;
    }
    return best;
}
}

Left leftWithout(const QList<Device> &devices, const QStringList &away)
{
    return left(devices, away, hasMouse(devices));
}

bool isStranded(const QList<Device> &devices)
{
    return !devices.isEmpty() && left(devices, {}, hasMouse(devices, true)) == Left::Nothing;
}
}
