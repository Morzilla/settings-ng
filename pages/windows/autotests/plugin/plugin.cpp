/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// An effect of KWin's in name only: what the page finds on the disk when KWin does not answer
#include <QObject>
#include <QtPlugin>

class Pretend : public QObject
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.ng.test" FILE "better_blur_dx.json")
};

#include "plugin.moc"
