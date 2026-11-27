#include "HoverCard.h"

#include "Theme.h"

#include <QFontMetricsF>
#include <QPainter>
#include <algorithm>

void paintHoverCard(QPainter& p, const QRectF& anchor, const QRectF& bounds, const CardData& card, double maxWidth)
{
    if (card.empty()) return;
    const auto& c = theme::colors();
    const QFont fTitle = theme::uiFont(12, true);
    const QFont fFull = theme::monoFont(12, true);
    const QFont fKey = theme::uiFont(11);
    const QFont fVal = theme::monoFont(11);
    const QFontMetricsF mKey(fKey), mVal(fVal), mTitle(fTitle), mFull(fFull);

    const double padX = 8, padY = 6, rowH = 15, headH = 22, gap = 8;
    double keyW = 0, valW = 0;
    for (const auto& r : card.rows) {
        keyW = std::max(keyW, mKey.horizontalAdvance(r.first));
        valW = std::max(valW, mVal.horizontalAdvance(r.second));
    }
    keyW = std::max(keyW, 52.0);
    const double headW = mTitle.horizontalAdvance(card.title) + 16 + mFull.horizontalAdvance(card.full);
    const double w = std::clamp(std::max(keyW + gap + valW, headW) + 2 * padX, 212.0, std::max(212.0, maxWidth));
    const double h = padY * 2 + headH + rowH * card.rows.size() + 1;

    // below-right of the anchor, flipped when it would leave the widget
    double x = anchor.left();
    double y = anchor.bottom() + 2;
    if (x + w > bounds.right() - 2) x = anchor.right() - w;
    if (y + h > bounds.bottom() - 2) y = anchor.top() - h - 2;
    x = std::clamp(x, bounds.left() + 2, std::max(bounds.left() + 2, bounds.right() - w - 2));
    y = std::clamp(y, bounds.top() + 2, std::max(bounds.top() + 2, bounds.bottom() - h - 2));
    const QRectF box(x, y, w, h);

    p.save();
    p.setRenderHint(QPainter::Antialiasing, false);
    // soft shadow
    for (int i = 1; i <= 4; ++i) {
        QColor s(0, 0, 0, 14 - i * 3);
        p.fillRect(box.translated(0, i + 1).adjusted(-i, 0, i, 0), s);
    }
    p.fillRect(box, c.bg);
    p.setPen(QPen(c.faint, 1));
    p.drawRect(box);

    const double inner = w - 2 * padX;
    double ty = y + padY;
    p.setFont(fTitle);
    p.setPen(c.text);
    p.drawText(QRectF(x + padX, ty, inner, headH - 4), Qt::AlignLeft | Qt::AlignVCenter, card.title);
    p.setFont(fFull);
    p.drawText(QRectF(x + padX, ty, inner, headH - 4), Qt::AlignRight | Qt::AlignVCenter, card.full);
    p.setPen(QPen(c.line, 1));
    p.drawLine(QPointF(x + padX, ty + headH - 3), QPointF(x + w - padX, ty + headH - 3));
    ty += headH;

    for (const auto& r : card.rows) {
        p.setFont(fKey);
        p.setPen(c.faint);
        p.drawText(QRectF(x + padX, ty, keyW, rowH), Qt::AlignLeft | Qt::AlignVCenter, r.first);
        p.setFont(fVal);
        p.setPen(c.text);
        const double vx = x + padX + keyW + gap;
        const double vw = x + w - padX - vx;
        p.drawText(QRectF(vx, ty, vw, rowH), Qt::AlignLeft | Qt::AlignVCenter,
                   mVal.elidedText(r.second, Qt::ElideRight, vw));
        ty += rowH;
    }
    p.restore();
}
