/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "standin.h"

#include <QFontMetricsF>
#include <QPainter>
#include <QStyle>

#include <cmath>

StandIn::StandIn(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("ngSkeleton"));
    // (nothing to use in it, nor to be told of by a screen reader: the page tells of itself when it is there)
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setFocusPolicy(Qt::NoFocus);
    hide();
}

void StandIn::setPage(const QString &title, qreal headerHeight)
{
    m_title = title;
    // (a page puts its line and a hair more under it, and its title in the middle of both)
    m_headerHeight = headerHeight + 4;
    update();
}

void StandIn::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const bool dark = palette().color(QPalette::Window).lightnessF() < 0.5;

    // the title, where the page's own is (Kirigami's heading of the first level, in a header as high as the sidebar's)
    QFont heading = font();
    heading.setPointSizeF(font().pointSizeF() * 1.35);
    painter.setFont(heading);
    // (Kirigami's grid: the height of a line of text, always even)
    const qreal unit = QFontMetrics(font()).height() + QFontMetrics(font()).height() % 2;
    const QRect titleRect = QRect(QPoint(0, 0), QSizeF(width(), m_headerHeight).toSize()).adjusted(18, 0, -18, 0);
    style()->drawItemText(&painter,
                          QStyle::visualRect(layoutDirection(), rect(), titleRect),
                          int(QStyle::visualAlignment(layoutDirection(), Qt::AlignLeft | Qt::AlignVCenter)) | Qt::TextSingleLine,
                          palette(),
                          true,
                          m_title,
                          QPalette::WindowText);

    // the cards: as see-through as those of the pages
    const QColor card = dark ? QColor::fromRgbF(1, 1, 1, 0.07) : QColor::fromRgbF(1, 1, 1, 0.34);
    const QColor edge = dark ? QColor::fromRgbF(1, 1, 1, 0.10) : QColor::fromRgbF(1, 1, 1, 0.55);
    QColor ink = palette().color(QPalette::WindowText);
    ink.setAlphaF(0.09);
    const qreal margin = unit * 1.5;
    const QRectF ground(margin, m_headerHeight + unit, width() - margin * 2, height() - m_headerHeight - unit);
    if (ground.width() < unit * 6) {
        return;
    }
    const auto mirrored = [this](QRectF r) {
        if (layoutDirection() == Qt::RightToLeft) {
            r.moveLeft(width() - r.right());
        }
        return r;
    };
    const auto bar = [&](qreal x, qreal y, qreal w, qreal h) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(ink);
        painter.drawRoundedRect(mirrored(QRectF(x, y, w, h)), h / 2, h / 2);
    };
    qreal y = ground.top();
    // (three cards of a few rows each, not alike: a real page has them so)
    static constexpr int rows[] = {2, 1, 3, 2, 3};
    static constexpr qreal lengths[] = {0.34, 0.26, 0.42, 0.30, 0.38, 0.24};
    int line = 0;
    for (const int count : rows) {
        if (y > height()) {
            break;
        }
        const qreal row = unit * 2.4;
        const QRectF box(ground.left(), y, ground.width(), unit * 2.6 + row * count);
        painter.setPen(QPen(edge, 1));
        painter.setBrush(card);
        painter.drawRoundedRect(mirrored(box.adjusted(0.5, 0.5, -0.5, -0.5)), 14, 14);
        bar(box.left() + 16, box.top() + 20, unit * 6, 9);
        for (int i = 0; i < count; ++i, ++line) {
            const qreal middle = box.top() + unit * 2.6 + row * i + row / 2 - unit * 0.3;
            bar(box.left() + 16, middle - 4, box.width() * lengths[line % std::size(lengths)], 8);
            bar(box.right() - 16 - unit * 2.2, middle - 9, unit * 2.2, 18);
        }
        y = box.bottom() + 6;
    }
    painter.end();
    Q_EMIT painted();
}

#include "moc_standin.cpp"
