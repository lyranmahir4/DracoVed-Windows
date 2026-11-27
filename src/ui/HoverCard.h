#pragma once

#include <QRectF>
#include <QString>
#include <utility>
#include <vector>

class QPainter;

// Small info card painted next to a hovered planet:
//   Mars                         Cap 19°37'
//   Long      289.6326°
//   Nak       Shravana 3 · Mo
struct CardData {
    QString title;                                   // "Mars"
    QString full;                                    // "Cap 19°37' R"
    std::vector<std::pair<QString, QString>> rows;   // key, value
    bool empty() const { return title.isEmpty(); }
};

// Paints the card next to anchor (below/right by default, flipped to stay inside bounds).
void paintHoverCard(QPainter& p, const QRectF& anchor, const QRectF& bounds, const CardData& card, double maxWidth = 340);
