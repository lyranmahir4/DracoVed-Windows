#include "IndianChartWidget.h"

#include "Theme.h"
#include "astro/Format.h"

#include <QFontMetricsF>
#include <QMouseEvent>
#include <QPainter>
#include <QPolygonF>
#include <algorithm>

IndianChartWidget::IndianChartWidget(QWidget* parent) : QWidget(parent)
{
    setAttribute(Qt::WA_OpaquePaintEvent);
    setMouseTracking(true);
}

int IndianChartWidget::hitAt(const QPointF& pos) const
{
    for (const auto& h : m_hits)
        if (h.first.contains(pos)) return h.second;
    return -1;
}

void IndianChartWidget::mouseMoveEvent(QMouseEvent* e)
{
    int h = hitAt(e->position());
    if (h != m_hover) {
        m_hover = h;
        setCursor(h >= 0 && m_items[h].id >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
        update();
    }
}

void IndianChartWidget::mousePressEvent(QMouseEvent* e)
{
    int h = hitAt(e->position());
    if (e->button() == Qt::LeftButton && h >= 0 && m_items[h].id >= 0)
        emit itemClicked(m_items[h].id + (m_items[h].transit ? 100 : 0));   // blue (transit) planets: 100 + id
}

void IndianChartWidget::leaveEvent(QEvent*)
{
    if (m_hover >= 0) {
        m_hover = -1;
        update();
    }
}

void IndianChartWidget::setData(int ascSign, const QString& ascLabel, const std::vector<Item>& items,
                                const std::vector<CenterLine>& center)
{
    m_asc = ascSign;
    m_ascLabel = ascLabel;
    m_items = items;
    m_center = center;
    m_hover = -1;
    update();
}

void IndianChartWidget::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    p.fillRect(rect(), theme::colors().line);

    m_hits.clear();
    QRectF r = QRectF(rect());
    if (m_style == Style::North) {
        p.fillRect(r, theme::colors().bg);
        paintNorth(p, r.adjusted(6, 6, -6, -6));
    } else {
        paintSouth(p, r);
    }

    if (m_hover >= 0 && m_hover < static_cast<int>(m_items.size())) {
        for (const auto& h : m_hits)
            if (h.second == m_hover) {
                paintHoverCard(p, h.first, r, m_items[m_hover].card);
                break;
            }
    }
}

// Lines inside one house/sign box: optional Asc label, then one line per planet:
//   Ma R 19°37' Shra3
void IndianChartWidget::drawItems(QPainter& p, const QRectF& box, const std::vector<const Item*>& items,
                                  const QString& ascLabel, double scale, Qt::Alignment align)
{
    const auto& c = theme::colors();
    const int lines = static_cast<int>(items.size()) + (ascLabel.isEmpty() ? 0 : 1);
    if (lines == 0) return;

    // Fit: shrink when crowded (height) or when the longest line is wider than the box.
    double s = scale;
    if (19.0 * s * lines > box.height())
        s = std::max(0.6, box.height() / (lines * 19.0));
    auto widest = [&](double sc) {
        const QFontMetricsF a(theme::uiFont(13 * sc, true)), r(theme::uiFont(9 * sc, true)),
            d(theme::monoFont(12 * sc)), n(theme::uiFont(11 * sc));
        double mx = 0;
        for (const Item* it : items) {
            double w = a.horizontalAdvance(it->abbr) + (it->retro ? r.horizontalAdvance("R") + 1 : 0)
                       + (it->tag.isEmpty() ? 0 : r.horizontalAdvance(it->tag) + 2);
            if (!it->deg.isEmpty()) w += 4 * sc + d.horizontalAdvance(it->deg);
            if (!it->note.isEmpty()) w += 4 * sc + n.horizontalAdvance(it->note);
            mx = std::max(mx, w);
        }
        return mx;
    };
    const double wNeed = widest(s);
    if (wNeed > box.width() && wNeed > 0)
        s = std::max(0.55, s * box.width() / wNeed);
    const double lineH = 19.0 * s;

    const QFont fAbbr = theme::uiFont(13 * s, true);
    const QFont fR = theme::uiFont(9 * s, true);
    const QFont fDeg = theme::monoFont(12 * s);
    const QFont fNote = theme::uiFont(11 * s);
    const QFont fAsc = theme::uiFont(10.5 * s, true);
    const QFontMetricsF mAbbr(fAbbr), mR(fR), mDeg(fDeg), mNote(fNote), mAsc(fAsc);
    const double gap = 4 * s;

    double y = box.top();
    if (align & Qt::AlignHCenter)
        y = box.center().y() - lineH * lines / 2.0;

    if (!ascLabel.isEmpty()) {
        p.setFont(fAsc);
        p.setPen(c.accent);
        double w = mAsc.horizontalAdvance(ascLabel);
        double x = (align & Qt::AlignHCenter) ? box.center().x() - w / 2 : box.left();
        p.drawText(QPointF(x, y + lineH * 0.72), ascLabel);
        y += lineH;
    }

    for (const Item* it : items) {
        const bool showR = it->retro;
        double w = mAbbr.horizontalAdvance(it->abbr);
        if (showR) w += mR.horizontalAdvance("R") + 1;
        if (!it->tag.isEmpty()) w += mR.horizontalAdvance(it->tag) + 2;
        if (!it->deg.isEmpty()) w += gap + mDeg.horizontalAdvance(it->deg);
        if (!it->note.isEmpty()) w += gap + mNote.horizontalAdvance(it->note);

        double x = (align & Qt::AlignHCenter) ? box.center().x() - w / 2 : box.left();
        const double base = y + lineH * 0.72;

        const int index = static_cast<int>(it - m_items.data());
        const QRectF hit(x - 3 * s, y, w + 6 * s, lineH);
        m_hits.push_back({ hit, index });
        const bool selected = it->id >= 0 && it->id + (it->transit ? 100 : 0) == m_selected;
        if (selected) p.fillRect(hit, c.accentBg);
        else if (index == m_hover && it->id >= 0) p.fillRect(hit, c.panel2);

        p.setFont(fAbbr);
        p.setPen(selected ? c.accent : it->transit ? c.transit : c.text);
        p.drawText(QPointF(x, base), it->abbr);
        x += mAbbr.horizontalAdvance(it->abbr);
        if (showR) {
            p.setFont(fR);
            p.setPen(c.bad);
            p.drawText(QPointF(x + 1, base - 4 * s), "R");
            x += mR.horizontalAdvance("R") + 1;
        }
        if (!it->tag.isEmpty()) {
            p.setFont(fR);
            p.setPen(it->tagBad ? c.bad : c.good);
            p.drawText(QPointF(x + 2, base - 4 * s), it->tag);
            x += mR.horizontalAdvance(it->tag) + 2;
        }
        if (!it->deg.isEmpty()) {
            x += gap;
            p.setFont(fDeg);
            p.setPen(it->transit && m_split ? c.transit : c.text);
            p.drawText(QPointF(x, base), it->deg);
            x += mDeg.horizontalAdvance(it->deg);
        }
        if (!it->note.isEmpty()) {
            x += gap;
            p.setFont(fNote);
            p.setPen(c.faint);
            p.drawText(QPointF(x, base), it->note);
        }
        y += lineH;
    }
}

void IndianChartWidget::paintCenter(QPainter& p, const QRectF& box, double scale)
{
    const auto& c = theme::colors();
    struct L { QFont f; QColor col; double h; bool rule; };
    auto spec = [&](CenterLine::Role r) -> L {
        switch (r) {
        case CenterLine::Title:   return { theme::uiFont(17 * scale, true), c.text, 24 * scale, false };
        case CenterLine::Caption: return { theme::uiFont(10.5 * scale, true), c.accent, 16 * scale, false };
        case CenterLine::Footer:  return { theme::uiFont(12 * scale), c.text, 21 * scale, true };
        default:                  return { theme::uiFont(12 * scale), c.dim, 17 * scale, false };
        }
    };
    double total = 0;
    for (const auto& l : m_center) total += spec(l.role).h;
    double y = box.center().y() - total / 2;
    for (const auto& l : m_center) {
        L s = spec(l.role);
        QString text = l.role == CenterLine::Caption ? l.text.toUpper() : l.text;
        if (s.rule) {
            p.setPen(QPen(c.line, 1));
            double w = std::min(box.width() * 0.7, QFontMetricsF(s.f).horizontalAdvance(text) + 16);
            p.drawLine(QPointF(box.center().x() - w / 2, y + 2), QPointF(box.center().x() + w / 2, y + 2));
        }
        p.setFont(s.f);
        p.setPen(s.col);
        QFontMetricsF fm(s.f);
        p.drawText(QRectF(box.left() + 4, y + (s.rule ? 3 : 0), box.width() - 8, s.h), Qt::AlignCenter,
                   fm.elidedText(text, Qt::ElideRight, box.width() - 8));
        y += s.h;
    }
}

void IndianChartWidget::paintSouth(QPainter& p, const QRectF& r)
{
    const auto& c = theme::colors();
    // sign -> (row, col) in the fixed 4x4 grid; Pisces top-left, Aries next to it.
    static const int pos[12][2] = {
        {0, 1}, {0, 2}, {0, 3}, {1, 3}, {2, 3}, {3, 3},
        {3, 2}, {3, 1}, {3, 0}, {2, 0}, {1, 0}, {0, 0}
    };
    const double cw = (r.width() - 3) / 4.0;    // 1px gaps between cells, grid colour shows through
    const double ch = (r.height() - 3) / 4.0;
    const double scale = std::clamp(std::min(cw, ch) / 135.0, 0.8, 1.45);
    auto cellRect = [&](int row, int col, int rs = 1, int cs = 1) {
        return QRectF(r.left() + col * (cw + 1), r.top() + row * (ch + 1), cs * cw + (cs - 1), rs * ch + (rs - 1));
    };

    const QFont fSign = theme::uiFont(11 * scale);
    const QFont fHouse = theme::monoFont(11 * scale);
    for (int s = 0; s < 12; ++s) {
        QRectF cell = cellRect(pos[s][0], pos[s][1]);
        p.fillRect(cell, c.bg);
        for (const auto& mk : m_marks)
            if (mk.first == s) {
                QColor tint = c.accentBg;
                tint.setAlpha(150);
                p.fillRect(cell, tint);
                p.setFont(theme::uiFont(10 * scale, true));
                p.setPen(c.accent);
                p.drawText(cell.adjusted(0, 0, -7 * scale, -4 * scale), Qt::AlignRight | Qt::AlignBottom, mk.second);
            }
        QRectF in = cell.adjusted(7 * scale, 4 * scale, -7 * scale, -3 * scale);
        const double headH = 16 * scale;
        p.setFont(fSign);
        p.setPen(c.faint);
        p.drawText(QRectF(in.left(), in.top(), in.width(), headH), Qt::AlignLeft | Qt::AlignVCenter, astro::signShort(s));
        p.setFont(fHouse);
        p.drawText(QRectF(in.left(), in.top(), in.width(), headH), Qt::AlignRight | Qt::AlignVCenter,
                   QString::number((s - m_asc + 12) % 12 + 1));

        std::vector<const Item*> natal, transit;
        for (const Item& it : m_items)
            if (it.sign == s) (m_split && it.transit ? transit : natal).push_back(&it);
        const QRectF area = in.adjusted(0, headH + 2 * scale, 0, 0);
        const QString asc = s == m_asc ? m_ascLabel : QString();
        if (!m_split) {
            drawItems(p, area, natal, asc, scale, Qt::AlignLeft);
            continue;
        }
        // Transit over natal: natal on the half facing the centre, transits on the outer half.
        const int row = pos[s][0], col = pos[s][1];
        QRectF inner, outer;
        QLineF divider;
        const double gap = 3 * scale;
        if (row == 0 || row == 3) {
            const double mid = area.top() + area.height() / 2;
            QRectF top(area.left(), area.top(), area.width(), mid - area.top() - gap);
            QRectF bottom(area.left(), mid + gap, area.width(), area.bottom() - mid - gap);
            outer = row == 0 ? top : bottom;
            inner = row == 0 ? bottom : top;
            divider = QLineF(area.left(), mid, area.right(), mid);
        } else {
            const double mid = area.left() + area.width() / 2;
            QRectF left(area.left(), area.top(), mid - area.left() - gap, area.height());
            QRectF right(mid + gap, area.top(), area.right() - mid - gap, area.height());
            outer = col == 0 ? left : right;
            inner = col == 0 ? right : left;
            divider = QLineF(mid, area.top(), mid, area.bottom());
        }
        p.setPen(QPen(c.line, 1, Qt::DashLine));
        p.drawLine(divider);
        drawItems(p, inner, natal, asc, scale, Qt::AlignLeft);
        drawItems(p, outer, transit, QString(), scale, Qt::AlignLeft);
    }

    QRectF centre = cellRect(1, 1, 2, 2);
    p.fillRect(centre, c.panel);
    paintCenter(p, centre, scale);
}

void IndianChartWidget::paintNorth(QPainter& p, const QRectF& r)
{
    const auto& c = theme::colors();
    const double W = r.width(), H = r.height();
    auto P = [&](double x, double y) { return QPointF(r.left() + x * W, r.top() + y * H); };
    const double scale = std::clamp(std::min(W, H) / 540.0, 0.8, 1.45);

    // house regions (unit square), used to shade marked signs
    static const std::vector<std::vector<QPointF>> regions = {
        { {0.5, 0}, {0.75, 0.25}, {0.5, 0.5}, {0.25, 0.25} }, { {0, 0}, {0.5, 0}, {0.25, 0.25} },
        { {0, 0}, {0.25, 0.25}, {0, 0.5} }, { {0, 0.5}, {0.25, 0.25}, {0.5, 0.5}, {0.25, 0.75} },
        { {0, 0.5}, {0.25, 0.75}, {0, 1} }, { {0, 1}, {0.25, 0.75}, {0.5, 1} },
        { {0.5, 1}, {0.25, 0.75}, {0.5, 0.5}, {0.75, 0.75} }, { {0.5, 1}, {0.75, 0.75}, {1, 1} },
        { {1, 1}, {0.75, 0.75}, {1, 0.5} }, { {1, 0.5}, {0.75, 0.75}, {0.5, 0.5}, {0.75, 0.25} },
        { {1, 0.5}, {0.75, 0.25}, {1, 0} }, { {1, 0}, {0.75, 0.25}, {0.5, 0} },
    };
    for (const auto& mk : m_marks) {
        const int h = (mk.first - m_asc + 12) % 12;
        QPolygonF poly;
        for (const QPointF& q : regions[h]) poly << P(q.x(), q.y());
        QColor tint = c.accentBg;
        tint.setAlpha(150);
        p.setPen(Qt::NoPen);
        p.setBrush(tint);
        p.drawPolygon(poly);
    }

    p.setPen(QPen(c.faint, 1.2));
    p.setBrush(Qt::NoBrush);
    p.drawRect(r);
    p.drawLine(P(0, 0), P(1, 1));
    p.drawLine(P(1, 0), P(0, 1));
    QPointF diamond[] = { P(0.5, 0), P(1, 0.5), P(0.5, 1), P(0, 0.5), P(0.5, 0) };
    p.drawPolyline(diamond, 5);

    // Content centres for houses 1..12 (counter-clockwise from the top diamond).
    struct Cell { double cx, cy, w, h; double nx, ny; };   // nx/ny = sign-number position
    const Cell cells[12] = {
        { 0.50, 0.25, 0.30, 0.30,  0.50, 0.44 },   // 1
        { 0.25, 0.09, 0.28, 0.13,  0.25, 0.20 },   // 2
        { 0.09, 0.25, 0.14, 0.26,  0.20, 0.25 },   // 3
        { 0.25, 0.50, 0.30, 0.30,  0.44, 0.50 },   // 4
        { 0.09, 0.75, 0.14, 0.26,  0.20, 0.75 },   // 5
        { 0.25, 0.91, 0.28, 0.13,  0.25, 0.80 },   // 6
        { 0.50, 0.75, 0.30, 0.30,  0.50, 0.56 },   // 7
        { 0.75, 0.91, 0.28, 0.13,  0.75, 0.80 },   // 8
        { 0.91, 0.75, 0.14, 0.26,  0.80, 0.75 },   // 9
        { 0.75, 0.50, 0.30, 0.30,  0.56, 0.50 },   // 10
        { 0.91, 0.25, 0.14, 0.26,  0.80, 0.25 },   // 11
        { 0.75, 0.09, 0.28, 0.13,  0.75, 0.20 },   // 12
    };

    const QFont numFont = theme::monoFont(11 * scale, true);
    for (int h = 0; h < 12; ++h) {
        const Cell& cl = cells[h];
        int sign = (m_asc + h) % 12;
        p.setFont(numFont);
        p.setPen(c.accent);
        QPointF np = P(cl.nx, cl.ny);
        p.drawText(QRectF(np.x() - 15, np.y() - 9, 30, 18), Qt::AlignCenter, QString::number(sign + 1));

        std::vector<const Item*> items;
        for (const Item& it : m_items)
            if (it.sign == sign) items.push_back(&it);
        QPointF cp = P(cl.cx, cl.cy);
        QRectF box(cp.x() - cl.w * W / 2, cp.y() - cl.h * H / 2, cl.w * W, cl.h * H);
        drawItems(p, box, items, h == 0 ? m_ascLabel : QString(), scale * 0.92, Qt::AlignHCenter);
    }
}
