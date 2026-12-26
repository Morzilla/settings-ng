/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "layouts.h"

#include <KPluginMetaData>

#include <QDir>
#include <QStandardPaths>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace NgWindows
{
namespace
{
const QString Usual = u"thumbnail_grid"_s;
// (KDE's own in one order, whatever the language)
const QStringList Known{Usual, u"compact"_s, u"big_icons"_s, u"sidebar"_s, u"flipswitch"_s, u"coverswitch"_s};
}

QList<Layout> layouts()
{
    QList<Layout> all;
    const auto look = [&all](const QString &folder, const QString &drawing) {
        const QStringList roots = QStandardPaths::locateAll(QStandardPaths::GenericDataLocation, folder, QStandardPaths::LocateDirectory);
        for (const QString &root : roots) {
            const QStringList each = QDir(root).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
            for (const QString &id : each) {
                const QString file = root + u'/' + id + drawing;
                const bool there = std::ranges::any_of(all, [&id](const Layout &layout) {
                    return layout.id == id;
                });
                if (!there && QFile::exists(file)) {
                    const auto data = KPluginMetaData::fromJsonFile(root + u'/' + id + "/metadata.json"_L1);
                    all.append({id, data.isValid() && !data.name().isEmpty() ? data.name() : id, file});
                }
            }
        }
    };
    // (a theme's own comes first, as in KWin)
    look(u"plasma/look-and-feel"_s, u"/contents/windowswitcher/WindowSwitcher.qml"_s);
    look(u"kwin/tabbox"_s, u"/contents/ui/main.qml"_s);
    std::ranges::sort(all, [](const Layout &one, const Layout &other) {
        // (not there: -1, which is the last as unsigned)
        const auto here = size_t(Known.indexOf(one.id));
        const auto there = size_t(Known.indexOf(other.id));
        return here != there ? here < there : one.name.localeAwareCompare(other.name) < 0;
    });
    return all;
}

QString shownLayout(const QString &chosen, const QList<Layout> &all)
{
    const bool there = std::ranges::any_of(all, [&chosen](const Layout &layout) {
        return layout.id == chosen;
    });
    return there ? chosen : Usual;
}
}
