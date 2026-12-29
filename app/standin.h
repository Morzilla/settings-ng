/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Settings NG: what is seen where a page is about to be: its title, as the page will have it, and a few empty cards in the
// look of our pages (see pages/common/Card.qml) and of NG Launch's pre-screen. It is still: the program can paint nothing
// while it makes the page, and what moved would stop half way.

#pragma once

#include <QWidget>

class StandIn : public QWidget
{
    Q_OBJECT
public:
    explicit StandIn(QWidget *parent);

    void setPage(const QString &title, qreal headerHeight);

Q_SIGNALS:
    void painted();

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QString m_title;
    qreal m_headerHeight = 0;
};
