/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "batteries.h"

#include <algorithm>

using namespace Qt::StringLiterals;

namespace
{
// (UPower's own numbers)
enum Type : uint { LinePower = 1, Battery = 2, Ups = 3 };
enum State : uint { Unknown = 0, Charging = 1, Discharging = 2, Empty = 3, Full = 4, PendingCharge = 5, PendingDischarge = 6 };

QString kindOf(uint type)
{
    switch (type) {
    case 5:
        return u"mouse"_s;
    case 6:
        return u"keyboard"_s;
    case 7:
    case 8:
        return u"phone"_s;
    case 10:
        return u"tablet"_s;
    case 12:
        return u"gamepad"_s;
    case 13:
        return u"pen"_s;
    case 14:
        return u"touchpad"_s;
    case 17:
    case 19:
        return u"headphones"_s;
    case 18:
    case 21:
        return u"speaker"_s;
    default:
        return u"other"_s;
    }
}

QString levelOf(uint level)
{
    switch (level) {
    case 3:
    case 4:
    case 5:
        return u"low"_s;
    case 6:
        return u"normal"_s;
    case 7:
        return u"high"_s;
    case 8:
        return u"full"_s;
    default:
        return {}; // (unknown, or a battery that says its per cent)
    }
}

int percentOf(const QVariantMap &device)
{
    return std::clamp(qRound(device.value(u"Percentage"_s).toDouble()), 0, 100);
}

// (a threshold that is not there comes as 0 or as the largest number)
int threshold(const QVariantMap &device, const QString &name)
{
    const uint value = device.value(name).toUInt();
    return value <= 100 ? int(value) : 0;
}

QString stateOf(uint state, bool plugged, int percent, int from, int limit)
{
    switch (state) {
    case Charging:
        return u"charging"_s;
    case Discharging:
    case Empty:
    case PendingDischarge:
        // (over the limit some computers let it go down, plugged in, until it is there)
        return !plugged ? u"discharging"_s : limit > 0 && percent > limit ? u"held"_s : u"draining"_s;
    case Full:
    case PendingCharge:
        if (limit > 0 && limit < 100 && percent >= from) {
            return u"held"_s;
        }
        return state == Full ? u"full"_s : u"idle"_s;
    default:
        return u"unknown"_s;
    }
}

void addWear(QVariantMap &to, const QVariantMap &device)
{
    const double capacity = device.value(u"Capacity"_s).toDouble();
    // (some report nothing, and a few more than when they were new)
    if (capacity > 0) {
        to.insert(u"health"_s, std::min(100, qRound(capacity)));
    }
    if (const int cycles = device.value(u"ChargeCycles"_s).toInt(); cycles > 0) {
        to.insert(u"cycles"_s, cycles);
    }
}
}

Batteries Batteries::read(const QList<QVariantMap> &devices, const QVariantMap &together, const QVariantMap &computer, int stop)
{
    Batteries found;
    QList<QVariantMap> own;
    bool lines = false;
    bool online = false;
    for (const QVariantMap &device : devices) {
        const uint type = device.value(u"Type"_s).toUInt();
        if (type == LinePower) {
            lines = true;
            online = online || device.value(u"Online"_s).toBool();
        } else if (type == Ups || (type == Battery && device.value(u"PowerSupply"_s).toBool())) {
            if (device.value(u"IsPresent"_s).toBool()) {
                own.append(device);
            }
        } else if (type != 0) {
            const QString level = levelOf(device.value(u"BatteryLevel"_s).toUInt());
            const uint state = device.value(u"State"_s).toUInt();
            // (one that is off or away is kept with nothing in it)
            if (level.isEmpty() && percentOf(device) == 0 && state == Unknown) {
                continue;
            }
            QVariantMap item{{u"name"_s, device.value(u"Model"_s).toString().simplified()}, {u"kind"_s, kindOf(type)}, {u"charging"_s, state == Charging}};
            if (level.isEmpty()) {
                item.insert(u"percent"_s, percentOf(device));
            } else {
                item.insert(u"level"_s, level);
            }
            found.others.append(item);
        }
    }
    if (own.isEmpty()) {
        return found;
    }

    const bool plugged = lines ? online : !computer.value(u"OnBattery"_s).toBool();

    // the charge limit
    QList<QVariantMap> able;
    QList<QVariantMap> active;
    for (const QVariantMap &battery : std::as_const(own)) {
        if (!battery.value(u"ChargeThresholdSupported"_s).toBool()) {
            continue;
        }
        found.limited.insert(battery.value(u"path"_s).toString(), battery.value(u"ChargeThresholdEnabled"_s).toBool());
        able.append(battery);
        if (battery.value(u"ChargeThresholdEnabled"_s).toBool()) {
            active.append(battery);
        }
    }
    const bool supported = !able.isEmpty();
    const bool on = !active.isEmpty();
    const bool partly = on && active.size() < own.size();
    const auto common = [&of = on ? active : able](const QString &name) {
        const int first = of.isEmpty() ? 0 : threshold(of.first(), name);
        return std::all_of(of.cbegin(), of.cend(), [&](const QVariantMap &battery) {
            return threshold(battery, name) == first;
        }) ? first : 0;
    };
    const int start = common(u"ChargeStartThreshold"_s);
    const int end = common(u"ChargeEndThreshold"_s);
    const int elsewhere = !on && stop > 0 && stop < 100 ? stop : 0;
    if (supported || elsewhere > 0) {
        found.limit = {{u"supported"_s, supported}, {u"on"_s, on}, {u"partly"_s, partly}, {u"start"_s, start}, {u"end"_s, end}, {u"elsewhere"_s, elsewhere},
                       {u"stop"_s, partly ? 0 : on ? end : elsewhere}};
    }
    const int limit = found.limit.value(u"stop"_s).toInt();
    // (it stops at the limit, and charges again only when it is below the start)
    const int from = on && start > 0 ? start : limit - 5;

    // UPower's own sum of them, where it has one
    const uint sum = together.value(u"Type"_s).toUInt();
    const QVariantMap all = (sum == Battery || sum == Ups) && together.value(u"IsPresent"_s).toBool() ? together : own.first();
    const QString state = stateOf(all.value(u"State"_s).toUInt(), plugged, percentOf(all), from, limit);
    found.main = {{u"percent"_s, percentOf(all)}, {u"state"_s, state}, {u"ups"_s, own.first().value(u"Type"_s).toUInt() == Ups}};
    if (state != "unknown"_L1) {
        found.main.insert(u"plugged"_s, plugged);
    }
    // (with a limit UPower's time to full is not when it stops)
    const qlonglong seconds = state == "charging"_L1 ? (limit > 0 && limit < 100 ? 0 : all.value(u"TimeToFull"_s).toLongLong())
        : state == "discharging"_L1 || state == "draining"_L1 ? all.value(u"TimeToEmpty"_s).toLongLong() : 0;
    // (just after the plug is moved the numbers are wild)
    if (seconds > 0 && seconds < 48 * 3600) {
        found.main.insert(u"seconds"_s, int(seconds));
    }
    if (own.size() == 1) {
        addWear(found.main, own.first());
    } else {
        for (const QVariantMap &battery : std::as_const(own)) {
            // (each its own)
            const bool its = battery.value(u"ChargeThresholdEnabled"_s).toBool();
            const int stops = its ? threshold(battery, u"ChargeEndThreshold"_s) : elsewhere;
            const int starts = its ? threshold(battery, u"ChargeStartThreshold"_s) : 0;
            QVariantMap item{{u"percent"_s, percentOf(battery)},
                             {u"state"_s, stateOf(battery.value(u"State"_s).toUInt(), plugged, percentOf(battery), starts > 0 ? starts : stops - 5, stops)}};
            addWear(item, battery);
            found.each.append(item);
        }
    }
    return found;
}
