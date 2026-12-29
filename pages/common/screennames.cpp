/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "screennames.h"

#include <QRegularExpression>

#include <algorithm>
#include <cmath>

using namespace Qt::StringLiterals;

namespace NgScreenNames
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
        {"nec "_L1, "NEC"_L1},
        {"tcl"_L1, "TCL"_L1},
        {"jvc"_L1, "JVC"_L1},
    };
    for (const auto &known : Known) {
        if (name.startsWith(known.start, Qt::CaseInsensitive) || name.compare(known.brand, Qt::CaseInsensitive) == 0) {
            return known.brand;
        }
    }
    // (three letters that are in no list: "Invalid Vendor Codename - RTK", "PNP(RTK)", or the letters alone)
    static const QRegularExpression code(u"^(invalid vendor\\b.*|pnp\\b.*|unknown\\b.*|[A-Z]{3})$"_s, QRegularExpression::CaseInsensitiveOption);
    if (name.isEmpty() || code.match(name).hasMatch()) {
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

QString Name::whole() const
{
    return apart.isEmpty() ? plain : QString(plain + u" ("_s + apart + u')');
}

QList<Name> partsOf(const QList<Screen> &screens, bool italian)
{
    const auto t = [italian](const char *en, const char *it) {
        return QString::fromUtf8(italian ? it : en);
    };
    QStringList plain;
    for (const Screen &screen : screens) {
        const int inches = inchesOf(screen.millimetres);
        const QString brand = brandOf(screen.vendor);
        const QString across = inches > 0 ? t("%1-inch", "%1 pollici").arg(inches) : QString();
        plain << (screen.internal ? t("Built-in screen", "Schermo integrato")
                      : !brand.isEmpty() ? QString(brand + u' ' + (across.isEmpty() ? modelOf(screen.model, screen.vendor) : across)).trimmed()
                      : inches > 0 ? t("%1-inch screen", "Schermo da %1 pollici").arg(inches)
                                   : t("External screen", "Schermo esterno"));
    }
    QList<Name> names;
    for (qsizetype i = 0; i < screens.size(); ++i) {
        if (plain.count(plain[i]) < 2) {
            names << Name{plain[i], {}};
            continue;
        }
        // two of the same: the model, if only one of them has it, or the plug, or a number
        const auto alone = [&](const auto &of) {
            const QString mine = of(screens[i]);
            qsizetype same = 0;
            for (qsizetype j = 0; j < screens.size(); ++j) {
                same += plain[j] == plain[i] && of(screens[j]) == mine;
            }
            return mine.isEmpty() || same > 1 ? QString() : mine;
        };
        const QString model = brandOf(screens[i].vendor).isEmpty() ? QString() : alone([](const Screen &screen) {
            return modelOf(screen.model, screen.vendor);
        });
        const QString plug = alone([](const Screen &screen) {
            const Plug its = plugOf(screen.plug);
            return its.kind.isEmpty() ? QString() : QString(its.kind + u' ' + QString::number(its.number));
        });
        if (!model.isEmpty() && !plain[i].contains(model)) {
            names << Name{plain[i], model};
        } else if (!plug.isEmpty()) {
            names << Name{plain[i], plug};
        } else {
            // (by what KWin calls them, so that it is the same number whoever asks, in whatever order)
            qsizetype before = 0;
            for (qsizetype j = 0; j < screens.size(); ++j) {
                before += screens[j].plug < screens[i].plug || (screens[j].plug == screens[i].plug && j < i);
            }
            names << Name{t("Screen %1", "Schermo %1").arg(before + 1), {}};
        }
    }
    return names;
}

QStringList namesOf(const QList<Screen> &screens, bool italian)
{
    QStringList names;
    const QList<Name> parts = partsOf(screens, italian);
    for (const Name &name : parts) {
        names << name.whole();
    }
    return names;
}

qsizetype labelled(const QString &label, const QList<Screen> &screens)
{
    const QString said = label.simplified();
    qsizetype found = -1;
    qsizetype size = 0;
    bool two = false;
    for (qsizetype i = 0; i < screens.size(); ++i) {
        // (the longest that fits: "U2720Q" and "U2720QM" may both be there)
        for (const QString &own : {QString(screens[i].vendor + u' ' + screens[i].model).simplified(), screens[i].model.simplified()}) {
            const bool fits = !own.isEmpty() && (said == own || said.startsWith(own + u' ') || said.endsWith(u' ' + own));
            if (fits && own.size() >= size) {
                // (it says the same twice when it has no maker: that does not tell it from another)
                two = own.size() == size && (two || found != i);
                found = i;
                size = own.size();
            }
        }
    }
    return two ? -1 : found;
}
}
