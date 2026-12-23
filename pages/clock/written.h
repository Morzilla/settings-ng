/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QByteArrayList>
#include <QString>

// How the hour is written, as far as there is a true source: the region (LC_TIME), which programs follow, and the settings
// of the panel's clock, which has its own. Both are only read here.
namespace NgWritten
{
struct Region {
    // of this session, as "it_IT"
    QString now;
    // in Plasma's settings, if it is another one: from the next login
    QString later;
};
Region region();
// the country of a region, or the language if it has none; in the user's language
QString regionName(const QString &region);

struct PanelClock {
    // Plasma's digital clock is on a panel or on the desktop
    bool there = false;
    // beside the city of the computer
    QByteArrayList cities;
    // 12 or 24 whatever the region says; 0: as the region
    int hours = 0;
};
// (as plasmashell last wrote it: it keeps its settings in memory, so that writing them here would be lost, or worse)
PanelClock panelClock();
QString panelFile();
QString regionFile();
}
