#include "GocharaGraph.h"

#include "DateFormat.h"
#include "HoverCard.h"
#include "Theme.h"
#include "astro/Format.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <algorithm>
#include <cmath>

using namespace astro;

namespace {

constexpr double kLeft = 50, kRight = 18, kTop = 22;
constexpr double kLaneH = 22, kLaneGap = 4, kLanesTop = 12;   // lanes below the plot
constexpr double kYearH = 20, kLegendH = 24;

QColor metalColor(Moorthy m)
{
    switch (m) {
    case Moorthy::Swarna: return QColor(0xe3, 0xb3, 0x41);   // gold
    case Moorthy::Rajatha: return QColor(0xc9, 0xce, 0xd6);  // silver
    case Moorthy::Tamra: return QColor(0xd0, 0x8b, 0x5b);    // copper
    case Moorthy::Loha: return QColor(0x6f, 0x78, 0x82);     // iron
    }
    return Qt::gray;
}
QColor metalText(Moorthy m) { return m == Moorthy::Loha ? QColor(Qt::white) : QColor(0x11, 0x11, 0x11); }

QString signedNum(double v, int prec)
{
    if (std::fabs(v) < 0.5 * std::pow(10.0, -prec)) v = 0;
    return (v > 0 ? QStringLiteral("+") : v < 0 ? QString::fromUtf8("−") : QString()) + QString::number(std::fabs(v), 'f', prec);
}

} // namespace

GocharaGraph::GocharaGraph(QWidget* parent) : QWidget(parent)
{
    setMouseTracking(true);
    setAttribute(Qt::WA_OpaquePaintEvent);
}

void GocharaGraph::setData(std::vector<Lane> lanes, int fromYear, int toYear, double nowJd, bool halving,
                           std::function<double(double)> offsetAt)
{
    m_lanes = std::move(lanes);
    m_fromYear = fromYear;
    m_toYear = toYear;
    m_now = nowJd;
    m_halving = halving;
    if (offsetAt) m_offsetAt = std::move(offsetAt);
    auto yearStart = [this](int y) {
        const double off = m_offsetAt(julianDayUt(y, 1, 1, 0.0, 0.0));
        return julianDayUt(y, 1, 1, 0.0, off);
    };
    m_start = yearStart(m_fromYear);
    m_end = yearStart(m_toYear + 1);
    rebuild();
    update();
}

int GocharaGraph::activeIndex(const Lane& l, double jd) const
{
    int idx = -1;
    for (int i = 0; i < static_cast<int>(l.ingresses.size()); ++i) {
        if (l.ingresses[i].jdUt <= jd) idx = i;
        else break;
    }
    return idx;
}

void GocharaGraph::rebuild()
{
    m_steps.clear();
    if (m_lanes.empty() || m_end <= m_start) return;
    std::vector<double> t { m_start, m_end };
    for (const Lane& l : m_lanes)
        for (const GocharaIngress& g : l.ingresses)
            if (g.jdUt > m_start && g.jdUt < m_end) t.push_back(g.jdUt);
    std::sort(t.begin(), t.end());
    t.erase(std::unique(t.begin(), t.end()), t.end());
    const double share = laneShare();
    for (size_t i = 0; i + 1 < t.size(); ++i) {
        const double mid = (t[i] + t[i + 1]) / 2;
        double total = 0;
        for (const Lane& l : m_lanes) {
            const int a = activeIndex(l, mid);
            total += share * (a >= 0 ? l.ingresses[a].score(m_halving) : neutral());   // unknown stay: neutral
        }
        if (!m_steps.empty() && std::fabs(m_steps.back().total - total) < 1e-12) m_steps.back().to = t[i + 1];
        else m_steps.push_back({ t[i], t[i + 1], total });
    }
}

QRectF GocharaGraph::plotRect() const
{
    const double lanes = m_lanes.size() * (kLaneH + kLaneGap);
    const double h = height() - kTop - kLanesTop - lanes - kYearH - kLegendH;
    return QRectF(kLeft, kTop, std::max(10.0, width() - kLeft - kRight), std::max(40.0, h));
}

QRectF GocharaGraph::laneRect(int i) const
{
    const QRectF pr = plotRect();
    return QRectF(pr.left(), pr.bottom() + kLanesTop + i * (kLaneH + kLaneGap), pr.width(), kLaneH);
}

double GocharaGraph::xOf(double jd) const
{
    const QRectF pr = plotRect();
    return pr.left() + (jd - m_start) / (m_end - m_start) * pr.width();
}

double GocharaGraph::jdAt(double x) const
{
    const QRectF pr = plotRect();
    return m_start + (x - pr.left()) / pr.width() * (m_end - m_start);
}

double GocharaGraph::yOf(double v) const
{
    const QRectF pr = plotRect();
    const double pad = 8;
    return pr.top() + pad + (1.0 - v) / 2.0 * (pr.height() - 2 * pad);
}

void GocharaGraph::paintEvent(QPaintEvent*)
{
    const auto& col = theme::colors();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), col.bg);
    if (m_lanes.empty()) {
        p.setPen(col.faint);
        p.setFont(theme::uiFont(12));
        p.drawText(rect(), Qt::AlignCenter, "Select one or more planets above.");
        return;
    }
    const QRectF pr = plotRect();
    const QFont axisF = theme::monoFont(10.5);
    const QFont laneF = theme::uiFont(11, true);
    const QFont segF = theme::uiFont(10.5);

    // ---- year grid
    const double pxPerYear = pr.width() / std::max(1, m_toYear - m_fromYear + 1);
    const int labelEvery = pxPerYear >= 42 ? 1 : pxPerYear >= 22 ? 2 : pxPerYear >= 9 ? 5 : 10;
    const double lanesBottom = m_lanes.empty() ? pr.bottom() : laneRect(static_cast<int>(m_lanes.size()) - 1).bottom();
    p.setFont(axisF);
    for (int y = m_fromYear; y <= m_toYear + 1; ++y) {
        const double off = m_offsetAt(julianDayUt(y, 1, 1, 0.0, 0.0));
        const double x = std::round(xOf(julianDayUt(y, 1, 1, 0.0, off))) + 0.5;
        p.setPen(QPen(col.panel2, 1));
        p.drawLine(QPointF(x, pr.top()), QPointF(x, lanesBottom));
        if ((y - m_fromYear) % labelEvery == 0) {
            p.setPen(col.faint);
            const QRectF lr(x - 30, lanesBottom + 3, 60, kYearH - 4);
            p.drawText(lr, Qt::AlignHCenter | Qt::AlignTop, QString::number(y));
        }
    }

    // ---- value grid: 0 is the neutral score, +1 every planet in its best Moorthy
    for (double v : { 1.0, 0.5, 0.0, -0.5, -1.0 }) {
        const double y = std::round(yOf(v)) + 0.5;
        p.setPen(QPen(v == 0.0 ? col.faint : col.panel2, 1));
        p.drawLine(QPointF(pr.left(), y), QPointF(pr.right(), y));
        p.setPen(col.faint);
        p.drawText(QRectF(0, y - 8, kLeft - 8, 16), Qt::AlignRight | Qt::AlignVCenter, signedNum(v, v == 0.0 ? 0 : 1));
    }

    // ---- score steps
    const double y0 = yOf(0);
    QColor goodFill = col.good, badFill = col.bad;
    goodFill.setAlpha(70);
    badFill.setAlpha(70);
    double prevY = -1;
    for (const Step& s : m_steps) {
        const double v = plotted(s.total);
        const double x1 = xOf(s.from), x2 = xOf(s.to), y = yOf(v);
        if (v > 1e-9 || v < -1e-9) {
            p.setPen(Qt::NoPen);
            p.setBrush(v > 0 ? goodFill : badFill);
            p.drawRect(QRectF(QPointF(x1, std::min(y, y0)), QPointF(x2, std::max(y, y0))));
        }
        p.setBrush(Qt::NoBrush);
        if (prevY >= 0) {
            p.setPen(QPen(col.faint, 1));
            p.drawLine(QPointF(x1, prevY), QPointF(x1, y));
        }
        p.setPen(QPen(v > 1e-9 ? col.good : v < -1e-9 ? col.bad : col.dim, 2, Qt::SolidLine, Qt::FlatCap));
        p.drawLine(QPointF(x1, y), QPointF(x2, y));
        prevY = y;
    }

    // ---- planet lanes
    for (int i = 0; i < static_cast<int>(m_lanes.size()); ++i) {
        const Lane& l = m_lanes[i];
        const QRectF lr = laneRect(i);
        p.setFont(laneF);
        p.setPen(col.dim);
        p.drawText(QRectF(0, lr.top(), kLeft - 8, lr.height()), Qt::AlignRight | Qt::AlignVCenter, bodyShort(l.body));
        for (size_t k = 0; k < l.ingresses.size(); ++k) {
            const GocharaIngress& g = l.ingresses[k];
            const double a = std::max(g.jdUt, m_start);
            const double b = k + 1 < l.ingresses.size() ? std::min(l.ingresses[k + 1].jdUt, m_end) : m_end;
            if (b <= a) continue;
            const QRectF r(QPointF(xOf(a), lr.top()), QPointF(xOf(b), lr.bottom()));
            p.setPen(Qt::NoPen);
            p.setBrush(metalColor(g.moorthy));
            p.drawRect(r);
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(col.bg, 1));
            p.drawLine(QPointF(r.left(), r.top()), QPointF(r.left(), r.bottom()));
            p.setFont(segF);
            const QFontMetricsF fm(segF);
            QString t = signShort(g.sign) + " " + QString::number(g.house);
            if (fm.horizontalAdvance(t) + 6 > r.width()) t = QString::number(g.house);
            if (fm.horizontalAdvance(t) + 4 <= r.width()) {
                p.setPen(metalText(g.moorthy));
                p.drawText(r, Qt::AlignCenter, t);
            }
        }
    }

    // ---- today
    if (m_now > m_start && m_now < m_end) {
        const double x = std::round(xOf(m_now)) + 0.5;
        p.setPen(QPen(col.accent, 1.5, Qt::DashLine));
        p.drawLine(QPointF(x, pr.top() - 4), QPointF(x, lanesBottom));
        p.setFont(theme::uiFont(10.5, true));
        p.setPen(col.accent);
        p.drawText(QRectF(x - 40, 2, 80, kTop - 6), Qt::AlignHCenter | Qt::AlignBottom, "Today");
    }

    // ---- legend
    {
        double x = kLeft;
        const double y = height() - kLegendH + 5;
        p.setFont(theme::uiFont(11));
        const QFontMetricsF fm(p.font());
        for (Moorthy m : { Moorthy::Swarna, Moorthy::Rajatha, Moorthy::Tamra, Moorthy::Loha }) {
            p.setPen(Qt::NoPen);
            p.setBrush(metalColor(m));
            p.drawRoundedRect(QRectF(x, y + 2, 12, 12), 2, 2);
            p.setBrush(Qt::NoBrush);
            p.setPen(col.dim);
            const QString t = moorthyName(m) + " (" + moorthyMetal(m) + ")";
            p.drawText(QPointF(x + 16, y + 12), t);
            x += 16 + fm.horizontalAdvance(t) + 14;
        }
        p.setPen(col.faint);
        p.drawText(QPointF(x + 6, y + 12), m_halving ? QStringLiteral("benefics: Swarna 1 · Rajatha ½ · Tamra ¼ · Loha ⅛   malefics: Rajatha 1 · Tamra ½ · Loha ¼ · Swarna ⅛")
                                                     : QStringLiteral("benefics: Swarna 1 · Rajatha ¾ · Tamra ½ · Loha ¼   malefics: Rajatha 1 · Tamra ¾ · Loha ½ · Swarna ¼"));
    }

    // ---- hover
    if (m_hoverX >= pr.left() && m_hoverX <= pr.right()) {
        const double jd = jdAt(m_hoverX);
        p.setPen(QPen(col.text, 1, Qt::DotLine));
        p.drawLine(QPointF(m_hoverX, pr.top()), QPointF(m_hoverX, lanesBottom));
        const double share = laneShare();
        double total = 0;
        CardData card;
        const double off = m_offsetAt(jd);
        card.title = datefmt::jd(jd, off, false);
        for (const Lane& l : m_lanes) {
            const int a = activeIndex(l, jd);
            if (a < 0) {
                total += share * neutral();
                card.rows.push_back({ bodyName(l.body), QString::fromUtf8("—") });
                continue;
            }
            const GocharaIngress& g = l.ingresses[a];
            const double frac = moorthyFraction(g.body, g.moorthy, m_halving);
            const double pts = share * frac;
            total += pts;
            const bool node = g.body == Body::Rahu || g.body == Body::Ketu;
            card.rows.push_back({ bodyName(l.body),
                                  QStringLiteral("%1 H%2 · %3 %4 · %5 / %6")
                                      .arg(signShort(g.sign) + (g.retro && !node ? " R" : ""))
                                      .arg(g.house)
                                      .arg(moorthyName(g.moorthy))
                                      .arg(frac, 0, 'g', 3)
                                      .arg(pts, 0, 'f', 3).arg(share, 0, 'f', 3) });
            card.rows.push_back({ QString(), QStringLiteral("since %1 · Moon %2 (%3)")
                                                 .arg(datefmt::jd(g.jdUt, m_offsetAt(g.jdUt), true, datefmt::Width::Compact))
                                                 .arg(signShort(g.moonSign)).arg(g.moonHouse) });
        }
        card.full = signedNum(plotted(total), 2) + QStringLiteral("  ·  %1 of 1.000").arg(total, 0, 'f', 3);
        const double y = yOf(plotted(total));
        p.setPen(Qt::NoPen);
        p.setBrush(total > neutral() + 1e-9 ? col.good : total < neutral() - 1e-9 ? col.bad : col.dim);
        p.drawEllipse(QPointF(m_hoverX, y), 4, 4);
        p.setBrush(Qt::NoBrush);
        paintHoverCard(p, QRectF(m_hoverX - 4, y - 4, 8, 8), QRectF(rect()), card, 480);
    }
}

void GocharaGraph::mouseMoveEvent(QMouseEvent* e)
{
    m_hoverX = e->position().x();
    update();
}

void GocharaGraph::leaveEvent(QEvent*)
{
    m_hoverX = -1;
    update();
}
