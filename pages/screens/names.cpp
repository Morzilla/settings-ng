/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "names.h"

#include <QRegularExpression>

#include <cmath>

using namespace Qt::StringLiterals;

namespace NgScreens
{
QString brandOf(const QString &vendor)
{
    const QString name = vendor.simplified();
    // (the lists of makers have the name of the company, sometimes one it had long ago)
    static constexpr struct {
        QLatin1String start;
        QLatin1String brand;
    } Known[] = {
        {"goldstar"_L1, "LG"_L1},
        {"lg "_L1, "LG"_L1},
        {"ancor"_L1, "ASUS"_L1},
        {"asus"_L1, "ASUS"_L1},
        {"hewlett"_L1, "HP"_L1},
        {"hp "_L1, "HP"_L1},
        {"hpn"_L1, "HP"_L1},
        {"dell"_L1, "Dell"_L1},
        {"samsung"_L1, "Samsung"_L1},
        {"top victory"_L1, "AOC"_L1},
        {"aoc"_L1, "AOC"_L1},
        {"philips"_L1, "Philips"_L1},
        {"koninklijke philips"_L1, "Philips"_L1},
        {"acer"_L1, "Acer"_L1},
        {"benq"_L1, "BenQ"_L1},
        {"iiyama"_L1, "iiyama"_L1},
        {"lenovo"_L1, "Lenovo"_L1},
        {"sony"_L1, "Sony"_L1},
        {"panasonic"_L1, "Panasonic"_L1},
        {"matsushita"_L1, "Panasonic"_L1},
        {"micro-star"_L1, "MSI"_L1},
        {"microstep"_L1, "MSI"_L1},
        {"giga-byte"_L1, "Gigabyte"_L1},
        {"eizo"_L1, "EIZO"_L1},
        {"apple"_L1, "Apple"_L1},
    };
    for (const auto &known : Known) {
        if (name.startsWith(known.start, Qt::CaseInsensitive)) {
            return known.brand;
        }
    }
    if (name.isEmpty() || name.compare("unknown"_L1, Qt::CaseInsensitive) == 0) {
        return {};
    }
    // "Something Electronics Co., Ltd." is Something
    static const QRegularExpression company(uR"([,\s]+(inc|incorporated|corp|corporation|co|company|ltd|limited|gmbh|ag|bv|b\.v|llc|electronics?|electric|displays?|technolog(y|ies)|computers?|international|industr(y|ies)|group)\b\.?.*$)"_s,
                                            QRegularExpression::CaseInsensitiveOption);
    const QString shorter = QString(name).remove(company).trimmed();
    return shorter.isEmpty() ? name : shorter;
}

int inchesOf(const QSize &millimetres)
{
    const double inches = std::hypot(millimetres.width(), millimetres.height()) / 25.4;
    // (televisions and projectors often tell only their shape: 16 by 9, or 160 by 90)
    const bool shape = millimetres == QSize(160, 90) || millimetres == QSize(160, 100) || millimetres == QSize(1600, 900) || millimetres == QSize(1600, 1000);
    return millimetres.isEmpty() || shape || inches < 6 || inches > 130 ? 0 : qRound(inches);
}

QString modelOf(const QString &model, const QString &vendor)
{
    QString name = model.simplified();
    const QString brand = brandOf(vendor);
    if (!brand.isEmpty() && name.size() > brand.size() && name.startsWith(brand + u' ', Qt::CaseInsensitive)) {
        name = name.mid(brand.size() + 1);
    }
    return name;
}

QString shapeOf(const QSize &size)
{
    static constexpr struct {
        int width;
        int height;
        double ratio;
    } Shapes[] = {{16, 9, 16 / 9.0}, {16, 10, 1.6}, {21, 9, 2.37}, {32, 9, 32 / 9.0}, {4, 3, 4 / 3.0}, {5, 4, 1.25}, {3, 2, 1.5}};
    if (!size.isEmpty()) {
        const double ratio = double(size.width()) / size.height();
        for (const auto &shape : Shapes) {
            // (1366 by 768 is 16:9 too, and 3440 by 1440 is 21:9)
            if (std::abs(ratio / shape.ratio - 1) < 0.02) {
                return u"%1:%2"_s.arg(shape.width).arg(shape.height);
            }
        }
    }
    return {};
}

Plug plugOf(const QString &name)
{
    static const QRegularExpression plug(u"^(HDMI|DP|DVI|VGA|USB)(?:-[A-Z]+)?-(\\d+)(?:-\\d+)*$"_s);
    const auto found = plug.match(name);
    if (!found.hasMatch()) {
        return {};
    }
    const QString kind = found.captured(1);
    return {kind == "DP"_L1 ? u"DisplayPort"_s : kind == "USB"_L1 ? u"USB-C"_s : kind, found.captured(2).toInt()};
}
}
