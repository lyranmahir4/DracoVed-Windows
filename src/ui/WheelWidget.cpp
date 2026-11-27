#include "WheelWidget.h"

#include "astro/Format.h"

#include "Theme.h"

#include <QFontMetricsF>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPolygonF>
#include <QResizeEvent>
#include <algorithm>
#include <cmath>
#include <vector>

using namespace astro;

static constexpr double kPi = 3.14159265358979323846;

// Ring radii as fractions of the outer radius (from the design: 252 / 220 / 124 / 100).
namespace ring {
constexpr double zodIn = 0.873;    // inner edge of the zodiac band
constexpr double signs = 0.937;    // sign glyphs
constexpr double planetIn = 0.492; // inner edge of the planet band = outer edge of the house-number ring
constexpr double split = 0.700;    // natal | transit boundary when a transit ring is shown
constexpr double houseNum = 0.444; // house numbers
constexpr double aspect = 0.397;   // aspect circle; house and angle lines start here
} // namespace ring

WheelWidget::WheelWidget(QWidget* parent) : QWidget(parent)
{
    setMinimumSize(360, 360);
    setMouseTracking(true);
}

int WheelWidget::hitAt(const QPointF& pos) const
{
    for (const Hit& h : m_hits)
        if (QLineF(pos, h.c).length() <= h.r) return h.key;
    return -1;
}

void WheelWidget::mouseMoveEvent(QMouseEvent* e)
{
    m_mouse = e->position();
    const int k = hitAt(m_mouse);
    // planets and angles first; otherwise the aspect line under the mouse
    const LineKey lk = k >= 0 ? LineKey {} : lineAt(m_mouse);
    if (k != m_hover || !(lk == m_hoverLine) || lk.valid()) {   // a hovered line's card follows the mouse
        m_hover = k;
        m_hoverLine = lk;
        setCursor(k >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
        update();
    }
}

void WheelWidget::mousePressEvent(QMouseEvent* e)
{
    int k = hitAt(e->position());
    if (e->button() != Qt::LeftButton) return;
    if (k < 0) {
        if (lineAt(e->position()).valid()) return;   // reading a line keeps the current focus
        emit emptyClicked();
        return;
    }
    if (k == kDsc) k = kAsc;        // the descendant / IC select their axis
    else if (k == kIc) k = kMc;
    emit bodyClicked(k);   // 100 + body for the outer ring
}

void WheelWidget::leaveEvent(QEvent*)
{
    if (m_hover >= 0 || m_hoverLine.valid()) {
        m_hover = -1;
        m_hoverLine = {};
        update();
    }
}

// The aspect line nearest the mouse (within a few pixels, inside the aspect circle). Near the
// ends, where many lines meet at one planet, a line only counts along its middle part, so the
// planet's own lines are told apart by where they lead. Faded lines lose to full-strength ones.
WheelWidget::LineKey WheelWidget::lineAt(const QPointF& pos) const
{
    if (!m_showAspects || m_lines.empty()) return {};
    const double rAsp = m_radius * ring::aspect;
    if (QLineF(pos, m_center).length() > rAsp + 5) return {};
    for (auto it = m_badges.rbegin(); it != m_badges.rend(); ++it)   // topmost symbol first
        if (QLineF(pos, it->c).length() <= it->r + 1.0) return it->key;
    const double tol = 5.0;
    double best = 1e9;
    LineKey res;
    for (const LineRec& l : m_lines) {
        double d;
        if (l.ring) {
            d = std::max(0.0, QLineF(pos, l.mid).length() - 4.5);
        } else {
            const QPointF v = l.p2 - l.p1;
            const double len = std::hypot(v.x(), v.y());
            if (len < 1e-6) continue;
            const double t = ((pos.x() - l.p1.x()) * v.x() + (pos.y() - l.p1.y()) * v.y()) / len;   // along the line, px
            const double end = std::min(7.0, len / 4);
            if (t < end || t > len - end) continue;
            d = std::fabs((pos.x() - l.p1.x()) * v.y() - (pos.y() - l.p1.y()) * v.x()) / len;
        }
        if (d > tol) continue;
        const double score = d + (l.prominent ? 0.0 : 3.0);
        if (score < best) {
            best = score;
            res = l.key;
        }
    }
    return res;
}

const WheelWidget::LineRec* WheelWidget::hoveredLine() const
{
    if (!m_hoverLine.valid()) return nullptr;
    for (const LineRec& l : m_lines)
        if (l.key == m_hoverLine) return &l;
    return nullptr;
}

QString WheelWidget::probeLine(int a, int b)
{
    grab();   // lays out the lines
    for (const LineRec& l : m_lines) {
        if (!((l.endA == a && l.endB == b) || (l.endA == b && l.endB == a))) continue;
        const QPointF pos = l.ring ? l.mid : l.p1 + (l.p2 - l.p1) * 0.4;
        m_mouse = pos;
        m_hover = hitAt(pos);
        m_hoverLine = m_hover >= 0 ? LineKey {} : lineAt(pos);
        update();
        const LineRec* h = hoveredLine();
        if (!h) return QStringLiteral("line %1-%2 found, but the hit test at (%3, %4) found nothing (hover %5)")
                           .arg(a).arg(b).arg(pos.x(), 0, 'f', 1).arg(pos.y(), 0, 'f', 1).arg(m_hover);
        const CardData c = lineCard(*h);
        QString s = QStringLiteral("hit %1-%2 at (%3, %4): %5 | %6").arg(h->endA).arg(h->endB)
                        .arg(pos.x(), 0, 'f', 1).arg(pos.y(), 0, 'f', 1).arg(c.title, c.full);
        for (const auto& r : c.rows) s += " | " + r.first + ": " + r.second;
        return s;
    }
    QStringList have;
    for (const LineRec& l : m_lines) have << QStringLiteral("%1-%2").arg(l.endA).arg(l.endB);
    return QStringLiteral("no line %1-%2; drawn: %3").arg(a).arg(b).arg(have.join(' '));
}

double WheelWidget::pointLon(int key) const
{
    if (key == kAsc) return m_natal->asc;
    if (key == kMc) return m_natal->mc;
    if (key >= 100 && m_transit) return m_transit->get(static_cast<Body>(key - 100)).lon;
    return m_natal->get(static_cast<Body>(key % 100)).lon;
}

QString WheelWidget::pointName(int key, bool withChart) const
{
    const QString n = key == kAsc ? QStringLiteral("Ascendant") : key == kMc ? QStringLiteral("Midheaven")
                                                                 : bodyName(static_cast<Body>(key % 100));
    if (!withChart) return n;
    const QString chart = key >= 100 ? m_outerName : m_innerName;
    return chart.isEmpty() ? n : chart + " " + n;
}

CardData WheelWidget::lineCard(const LineRec& l) const
{
    CardData card;
    if (!l.def || !m_natal) return card;
    const bool two = !m_outerName.isEmpty() && m_transit.has_value();
    const double lonA = pointLon(l.endA), lonB = pointLon(l.endB);
    auto where = [&](int key, double lon) {
        QString s = pointName(key, two) + "  " + formatLonShort(lon);
        if (key != kAsc && key != kMc) s += " · H" + QString::number(m_natal->houseOf(lon));
        return s;
    };
    QString nature;
    switch (l.def->type) {
    case AspectType::Trine:
    case AspectType::Sextile: nature = QStringLiteral("positive"); break;
    case AspectType::Square:
    case AspectType::Opposition: nature = QStringLiteral("negative"); break;
    default: nature = QStringLiteral("neutral"); break;
    }
    double apart = std::fabs(normDeg(lonA - lonB));
    if (apart > 180) apart = 360 - apart;

    card.title = pointName(l.endA, false) + QString::fromUtf8(" – ") + pointName(l.endB, false);
    card.full = QString::fromLatin1(l.def->name) + " " + formatDeg(l.orb);
    card.rows.push_back({ "From", where(l.endA, lonA) });
    card.rows.push_back({ "To", where(l.endB, lonB) });
    card.rows.push_back({ "Aspect", QStringLiteral("%1 (%2°) · %3").arg(QString::fromLatin1(l.def->name)).arg(l.def->angle, 0, 'f', 0).arg(nature) });
    card.rows.push_back({ "Apart", formatDeg(apart) });
    card.rows.push_back({ "Orb", formatDeg(l.orb) + (l.applying ? QStringLiteral(" · applying") : QStringLiteral(" · separating")) });
    QString kind;
    switch (l.key.kind) {
    case OuterInner: kind = m_outerName + QString::fromUtf8(" → ") + m_innerName + (l.ring ? QStringLiteral(" (arc)") : QStringLiteral(" (solid)")); break;
    case OuterOuter: kind = m_outerName + QString::fromUtf8(" → ") + m_outerName + (l.ring ? QStringLiteral(" (dashed arc)") : QStringLiteral(" (dashed)")); break;
    case ToAngle: kind = QStringLiteral("to the ") + (l.endB == kMc ? QStringLiteral("MC / IC axis") : QStringLiteral("AC / DC axis")); break;
    default: kind = m_innerName + QStringLiteral(" chart"); break;
    }
    card.rows.push_back({ "Line", kind });
    if (l.key.kind == ToAngle && l.def->type == AspectType::Opposition)
        card.rows.push_back({ "Note", l.endB == kMc ? QStringLiteral("conjunct the IC") : QStringLiteral("conjunct the Descendant") });
    return card;
}

void WheelWidget::setData(const Chart& natal, const std::optional<Chart>& transit,
                          const std::vector<Aspect>& aspects, bool includeOuter)
{
    m_natal = natal;
    m_transit = transit;
    m_aspects = aspects;
    m_angleAspects.clear();
    m_outerAspects.clear();
    m_legendSolid = m_legendDashed = false;
    m_includeOuter = includeOuter;
    m_hover = -1;
    m_hoverLine = {};
    update();
}

// Ascendant sits at 9 o'clock; longitude increases counter-clockwise.
QPointF WheelWidget::pt(double r, double lon) const
{
    double a = (180.0 + lon - m_asc) * kPi / 180.0;
    return m_center + QPointF(r * std::cos(a), -r * std::sin(a));
}

// Display longitudes for glyphs so that neighbours are at least minSep apart, keeping their
// order and staying as close as possible to the true positions. The circle is cut at its widest
// empty arc and unrolled; crowded glyphs are merged into clusters laid out evenly around the
// mean of their true positions (clusters keep merging until none overlap).
static std::vector<double> spread(const std::vector<double>& lons, double minSep)
{
    const int n = static_cast<int>(lons.size());
    std::vector<double> res(lons.begin(), lons.end());
    if (n < 2 || minSep <= 0) return res;
    minSep = std::min(minSep, 360.0 / n);

    std::vector<int> order(n);
    for (int i = 0; i < n; ++i) order[i] = i;
    std::sort(order.begin(), order.end(), [&](int a, int b) { return normDeg(lons[a]) < normDeg(lons[b]); });

    // cut after the widest gap
    int cut = 0;
    double widest = -1;
    for (int k = 0; k < n; ++k) {
        const double gap = normDeg(normDeg(lons[order[(k + 1) % n]]) - normDeg(lons[order[k]]));
        if (gap > widest) { widest = gap; cut = (k + 1) % n; }
    }
    std::vector<int> seq(n);
    std::vector<double> x(n);   // unrolled true positions, increasing
    const double base = normDeg(lons[order[cut]]);
    for (int k = 0; k < n; ++k) {
        seq[k] = order[(cut + k) % n];
        x[k] = base + normDeg(normDeg(lons[seq[k]]) - base);
    }

    struct Cluster { int first, count; double sum; };
    // first position of a cluster: centred on the mean of its members' true positions
    auto start = [minSep](const Cluster& c) { return c.sum / c.count - (c.count - 1) * minSep / 2.0; };
    std::vector<Cluster> cl;
    for (int k = 0; k < n; ++k) {
        cl.push_back({ k, 1, x[k] });
        // merge backwards while the last two clusters overlap
        while (cl.size() > 1) {
            Cluster& b = cl.back();
            Cluster& a = cl[cl.size() - 2];
            const double aEnd = start(a) + (a.count - 1) * minSep;
            if (start(b) - aEnd >= minSep - 1e-9) break;
            a.count += b.count;
            a.sum += b.sum;
            cl.pop_back();
        }
    }
    for (const Cluster& c : cl)
        for (int i = 0; i < c.count; ++i)
            res[seq[c.first + i]] = normDeg(start(c) + i * minSep);
    return res;
}
void WheelWidget::drawBodies(QPainter& p, const Chart& c, Ring band, const QColor& color, bool transit)
{
    const auto& col = theme::colors();
    std::vector<const BodyPos*> bodies;
    for (const BodyPos& b : c.bodies)
        if (m_includeOuter || !isOuter(b.body))
            bodies.push_back(&b);

    std::vector<double> lons;
    for (auto* b : bodies) lons.push_back(b->lon);

    // Radial stack inside the band, outside in: tick, glyph, degree label. The glyph size is
    // chosen so the whole stack fits the band (the transit and natal bands are narrower).
    const double width = band.outer - band.inner;
    const double tick = std::clamp(width * 0.13, 4.0, m_radius * 0.056);
    const double glyphPx = std::clamp(std::min(m_radius * 0.075, (width - tick) / 2.55), 11.0, 34.0);
    const double glyphR = band.outer - tick - glyphPx * 0.80;
    const double degPx = std::max(8.0, glyphPx * 0.50);
    const double textR = glyphR - glyphPx * 1.22;
    const QFont degFont = theme::monoFont(degPx);
    // minimum angular separation: neither glyphs nor degree labels of neighbours may touch
    const double labelW = QFontMetricsF(degFont).horizontalAdvance(QStringLiteral("29°59'R"));
    const double minSep = std::max(glyphPx * 1.2 / std::max(glyphR, 1.0), labelW * 0.95 / std::max(textR, 1.0)) * 180.0 / kPi;
    std::vector<double> disp = spread(lons, minSep);
    // the two points of a hovered aspect line are marked like a hovered planet
    const LineRec* hl = m_hover < 0 ? hoveredLine() : nullptr;

    QFont glyphFont("Segoe UI Symbol");
    glyphFont.setPixelSize(static_cast<int>(glyphPx));

    for (size_t i = 0; i < bodies.size(); ++i) {
        const BodyPos& b = *bodies[i];
        const int key = static_cast<int>(b.body) + (transit ? 100 : 0);
        const bool selected = key == m_selected;
        const QColor ink = selected ? col.accent : color;

        // tick at the true position on the outer edge of the band, leader to the glyph if it was moved
        p.setPen(QPen(ink, 1.2));
        p.drawLine(pt(band.outer, b.lon), pt(band.outer - tick, b.lon));
        if (std::fabs(normDeg(disp[i] - b.lon + 180.0) - 180.0) > 0.3) {
            p.setPen(QPen(col.faint, 0.6));
            p.drawLine(pt(band.outer - tick, b.lon), pt(glyphR + glyphPx * 0.55, disp[i]));
        }

        const QPointF g = pt(glyphR, disp[i]);
        const double hitR = glyphPx * 0.74;
        m_hits.push_back({ g, hitR, key });
        {
            const bool lit = selected || key == m_hover || (hl && (key == hl->endA || key == hl->endB));
            p.setPen(Qt::NoPen);
            p.setBrush(selected ? col.accentBg : lit ? col.panel2 : col.bg);
            p.drawEllipse(g, lit ? hitR : glyphPx * 0.6, lit ? hitR : glyphPx * 0.6);
            p.setBrush(Qt::NoBrush);
        }
        p.setFont(glyphFont);
        p.setPen(ink);
        p.drawText(QRectF(g.x() - glyphPx, g.y() - glyphPx * 0.75, glyphPx * 2, glyphPx * 1.5), Qt::AlignCenter,
                   bodyGlyph(b.body) + QChar(0xFE0E));

        // degree and minute within the sign, R for retrograde
        const QPointF t = pt(textR, disp[i]);
        const bool retro = b.retro() && b.body != Body::Rahu && b.body != Body::Ketu;
        const QString degText = formatDeg(std::fmod(b.lon, 30.0)) + (retro ? QStringLiteral("R") : QString());
        const double tw = QFontMetricsF(degFont).horizontalAdvance(degText) + 2;
        p.setPen(Qt::NoPen);
        p.setBrush(col.bg);
        p.drawRect(QRectF(t.x() - tw / 2, t.y() - degPx * 0.55, tw, degPx * 1.1));
        p.setBrush(Qt::NoBrush);
        p.setFont(degFont);
        p.setPen(selected ? col.accent : transit ? color : col.dim);
        p.drawText(QRectF(t.x() - glyphPx * 1.6, t.y() - degPx * 0.7, glyphPx * 3.2, degPx * 1.4), Qt::AlignCenter, degText);
    }
}

CardData WheelWidget::angleCard(int key) const
{
    const Chart& c = *m_natal;
    CardData card;
    const double lon = key == kDsc ? normDeg(c.asc + 180) : normDeg(c.mc + 180);
    const double axis = key == kDsc ? c.asc : c.mc;
    card.title = key == kDsc ? QStringLiteral("Descendant") : QStringLiteral("Imum Coeli (IC)");
    card.full = formatLonShort(lon);
    card.rows.push_back({ "Long", QString::number(lon, 'f', 4) + QString::fromUtf8("°") });
    card.rows.push_back({ "Opposite", (key == kDsc ? "Asc " : "MC ") + formatLonShort(axis) });
    card.rows.push_back({ "Meaning", key == kDsc ? QStringLiteral("western horizon, cusp of the 7th in quadrant houses")
                                                 : QStringLiteral("lowest point, cusp of the 4th in quadrant houses") });
    return card;
}

void WheelWidget::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    const auto& col = theme::colors();
    p.fillRect(rect(), col.bg);
    m_hits.clear();

    if (!m_natal) return;
    const Chart& c = *m_natal;

    m_center = QPointF(width() / 2.0, height() / 2.0);
    m_asc = c.asc;

    // The four angles, always from the real Asc / MC (in whole-sign or equal houses the cusps
    // of houses 1/4/7/10 are not the angles). Their labels sit just outside the wheel, where
    // no planet can cover them; the wheel radius leaves exactly enough room for them.
    struct Angle { int key; double lon; QString text; double w, h, dx, dy, ext; };
    const QFont lblFont = theme::monoFont(11.5, true);
    const QFontMetricsF lm(lblFont);
    const double lblGap = 9;
    std::vector<Angle> angles;
    struct Def { int key; double lon; const char* name; };
    const Def defs[] = { { kAsc, c.asc, "AC" }, { kDsc, normDeg(c.asc + 180), "DC" },
                         { kMc, c.mc, "MC" }, { kIc, normDeg(c.mc + 180), "IC" } };
    for (const Def& df : defs) {
        Angle an { df.key, df.lon, QString::fromLatin1(df.name) + " " + formatLonShort(df.lon), 0, 0, 0, 0, 0 };
        const double lon = df.lon;
        an.w = lm.horizontalAdvance(an.text) + 10;
        an.h = lm.height() + 4;
        const double a = (180.0 + lon - m_asc) * kPi / 180.0;
        an.dx = std::cos(a);
        an.dy = -std::sin(a);
        an.ext = an.w / 2 * std::fabs(an.dx) + an.h / 2 * std::fabs(an.dy);   // half-size along the axis
        angles.push_back(an);
    }
    double R = std::min(width(), height()) / 2.0 - 10;
    for (const Angle& an : angles) {   // keep every label box inside the widget
        if (std::fabs(an.dx) > 1e-6) R = std::min(R, (width() / 2.0 - 4 - an.w / 2) / std::fabs(an.dx) - lblGap - an.ext);
        if (std::fabs(an.dy) > 1e-6) R = std::min(R, (height() / 2.0 - 4 - an.h / 2) / std::fabs(an.dy) - lblGap - an.ext);
    }
    if (R < 60) return;
    m_radius = R;

    const bool hasT = m_transit.has_value();
    const double rZod = R * ring::zodIn;
    const double rPlanetIn = R * ring::planetIn;
    const double rAsp = R * ring::aspect;
    const Ring natalBand = hasT ? Ring{ rPlanetIn, R * ring::split } : Ring{ rPlanetIn, rZod };
    const Ring transitBand { R * ring::split, rZod };

    // ---- inner disc (house numbers + aspect area) tinted like the design
    p.setPen(Qt::NoPen);
    p.setBrush(col.panel);
    p.drawEllipse(m_center, rPlanetIn, rPlanetIn);
    p.setBrush(Qt::NoBrush);

    // ---- zodiac band: sign borders, glyphs, 5° / 10° ticks
    QFont signFont("Segoe UI Symbol");
    signFont.setPixelSize(std::max(12, static_cast<int>(R * 0.068)));
    for (int s = 0; s < 12; ++s) {
        const double a0 = s * 30.0;
        p.setPen(QPen(col.faint, 1));
        p.drawLine(pt(R, a0), pt(rZod, a0));
        p.setFont(signFont);
        p.setPen(col.dim);
        const QPointF m = pt(R * ring::signs, a0 + 15);
        const double h = R - rZod;
        p.drawText(QRectF(m.x() - h, m.y() - h / 2, 2 * h, h), Qt::AlignCenter, signGlyph(s) + QChar(0xFE0E));
    }
    p.setPen(QPen(col.faint, 0.7));
    for (int d = 0; d < 360; d += 5)
        if (d % 30) p.drawLine(pt(rZod, d), pt(rZod - R * (d % 10 == 0 ? 0.024 : 0.016), d));
    p.setPen(QPen(col.faint, 1));
    p.drawEllipse(m_center, R, R);
    p.drawEllipse(m_center, rZod, rZod);
    if (hasT) {
        p.setPen(QPen(col.line, 1, Qt::DashLine));
        p.drawEllipse(m_center, transitBand.inner, transitBand.inner);
    }
    p.setPen(QPen(col.line, 1));
    p.drawEllipse(m_center, rPlanetIn, rPlanetIn);
    p.setPen(QPen(col.faint, 1));
    p.drawEllipse(m_center, rAsp, rAsp);

    // ---- house cusps (thin) and numbers. Angles are drawn separately below: in non-quadrant
    // systems (whole sign, equal) the cusps of houses 1/4/7/10 are not the angles.
    const QFont houseFont = theme::monoFont(std::max(9.0, R * 0.040));
    for (int i = 0; i < 12; ++i) {
        p.setPen(QPen(col.line, 1));
        p.drawLine(pt(rAsp, c.cusps[i]), pt(rZod, c.cusps[i]));
        const double mid = c.cusps[i] + normDeg(c.cusps[(i + 1) % 12] - c.cusps[i]) / 2.0;
        const QPointF hp = pt(R * ring::houseNum, mid);
        p.setFont(houseFont);
        p.setPen(col.faint);
        p.drawText(QRectF(hp.x() - 14, hp.y() - 9, 28, 18), Qt::AlignCenter, QString::number(i + 1));
    }

    // ---- aspect lines: the hovered (else selected) planet's aspects stand out, the rest fade
    const Chart& aChart = hasT ? *m_transit : c;
    int focus = -1;
    bool focusTransit = false;
    if (m_hover >= 0 && m_hover < kAsc + 100 && m_hover % 100 < kAsc) { focus = m_hover % 100; focusTransit = m_hover >= 100; }
    else if (m_selected >= 0 && m_selected < kAsc) focus = m_selected;
    else if (m_selected >= 100 && m_selected < 100 + kAsc) { focus = m_selected - 100; focusTransit = true; }
    // an angle in focus: -1 none, 0 Ascendant axis, 1 Midheaven axis
    int angleFocus = -1;
    if (m_hover == kAsc || m_hover == kDsc) angleFocus = 0;
    else if (m_hover == kMc || m_hover == kIc) angleFocus = 1;
    else if (m_hover < 0 && m_selected == kAsc) angleFocus = 0;
    else if (m_hover < 0 && m_selected == kMc) angleFocus = 1;
    if (angleFocus >= 0) focus = -1;
    // Every line is collected first (with its look), then drawn: a hovered line is drawn last,
    // on top and stronger, with the others dimmed. m_lines keeps them for hovering.
    struct Draw {
        LineRec rec;
        QColor color;
        double w;
        Qt::PenStyle style;
        Qt::PenCapStyle cap;
        int blueDots;      // 0 none, 1 at p1, 2 at both ends (transit ends)
        bool angleDot;     // filled dot at the planet end of a line to an angle
    };
    std::vector<Draw> draws;
    const int tOff = hasT ? 100 : 0;   // hit key offset of the first point of outer-ring lines
    // A conjunction has no line (both points are at nearly the same place on the aspect circle):
    // it is a short arc along the circle between them with a small ring halfway.
    auto setConj = [&](LineRec& r, double lonA, double lonB) {
        r.ring = true;
        r.lonA = lonA;
        r.lonB = lonB;
        r.midLon = normDeg(lonA + std::remainder(lonB - lonA, 360.0) / 2.0);
        r.mid = pt(rAsp, r.midLon);
    };
    for (const Aspect& a : m_aspects) {
        if (!m_showAspects) break;
        if (m_majorOnly && a.def->type == AspectType::Quincunx) continue;
        bool involved = false;
        if (focus >= 0) {
            if (!hasT) involved = static_cast<int>(a.a) == focus || static_cast<int>(a.b) == focus;
            else involved = focusTransit ? static_cast<int>(a.a) == focus : static_cast<int>(a.b) == focus;
        }
        QColor ac = aspectColor(a.def->type);
        double w = a.orb < 1.0 ? 1.6 : 1.0;
        ac.setAlpha(a.orb < 1.0 ? 220 : 140);
        if (focus >= 0) {
            ac.setAlpha(involved ? 255 : 26);
            if (involved) w = 2.0;
        }
        if (angleFocus >= 0) ac.setAlpha(26);   // the angle's aspects stand out instead
        LineRec r;
        r.key = { hasT ? OuterInner : InnerInner, static_cast<int>(a.a), static_cast<int>(a.b), static_cast<int>(a.def->type) };
        r.p1 = pt(rAsp, aChart.get(a.a).lon);
        r.p2 = pt(rAsp, c.get(a.b).lon);
        r.prominent = ac.alpha() >= 100;
        r.def = a.def;
        r.orb = a.orb;
        r.applying = a.applying;
        r.endA = tOff + static_cast<int>(a.a);
        r.endB = static_cast<int>(a.b);
        if (a.def->type == AspectType::Conjunction) setConj(r, aChart.get(a.a).lon, c.get(a.b).lon);
        // quincunx dotted: dashes mean transit-to-transit; the transit end gets a blue dot
        draws.push_back({ r, ac, w, a.def->type == AspectType::Quincunx ? Qt::DotLine : Qt::SolidLine, Qt::RoundCap, hasT ? 1 : 0, false });
    }
    // aspects within the outer ring (transit to transit): dashed, both ends blue
    for (const Aspect& a : m_outerAspects) {
        if (!m_showAspects || !hasT) break;
        if (m_majorOnly && a.def->type == AspectType::Quincunx) continue;
        const bool involved = focus >= 0 && focusTransit && (static_cast<int>(a.a) == focus || static_cast<int>(a.b) == focus);
        QColor ac = aspectColor(a.def->type);
        double w = a.orb < 1.0 ? 1.6 : 1.1;
        ac.setAlpha(a.orb < 1.0 ? 220 : 150);
        if (focus >= 0) {
            ac.setAlpha(involved ? 255 : 26);
            if (involved) w = 2.0;
        }
        if (angleFocus >= 0) ac.setAlpha(26);
        LineRec r;
        r.key = { OuterOuter, static_cast<int>(a.a), static_cast<int>(a.b), static_cast<int>(a.def->type) };
        r.p1 = pt(rAsp, m_transit->get(a.a).lon);
        r.p2 = pt(rAsp, m_transit->get(a.b).lon);
        r.prominent = ac.alpha() >= 100;
        r.def = a.def;
        r.orb = a.orb;
        r.applying = a.applying;
        r.endA = 100 + static_cast<int>(a.a);
        r.endB = 100 + static_cast<int>(a.b);
        if (a.def->type == AspectType::Conjunction) setConj(r, m_transit->get(a.a).lon, m_transit->get(a.b).lon);
        draws.push_back({ r, ac, w, Qt::DashLine, Qt::FlatCap, 2, false });
    }
    // aspects to the angles: a line from the planet to the AC (or MC) point; a conjunction gets a
    // ring. Always drawn, like the other lines; a focused angle or planet brings its own forward.
    for (const AngleAspect& a : m_angleAspects) {
        if (!m_showAspects) break;
        if (m_majorOnly && a.def->type == AspectType::Quincunx) continue;
        bool involved = false;
        if (angleFocus >= 0) involved = (a.mc ? 1 : 0) == angleFocus;
        else if (focus >= 0) involved = static_cast<int>(a.body) == focus && focusTransit == hasT;
        QColor ac = aspectColor(a.def->type);
        double w = a.orb < 1.0 ? 1.6 : 1.0;
        ac.setAlpha(a.orb < 1.0 ? 220 : 140);
        if (focus >= 0 || angleFocus >= 0) {
            ac.setAlpha(involved ? 255 : 26);
            if (involved) w = 2.0;
        }
        LineRec r;
        r.key = { ToAngle, static_cast<int>(a.body), a.mc ? kMc : kAsc, static_cast<int>(a.def->type) };
        r.p1 = pt(rAsp, aChart.get(a.body).lon);
        r.p2 = pt(rAsp, a.mc ? c.mc : c.asc);
        if (a.def->type == AspectType::Conjunction) setConj(r, aChart.get(a.body).lon, a.mc ? c.mc : c.asc);
        r.def = a.def;
        r.orb = a.orb;
        r.applying = a.applying;
        r.endA = tOff + static_cast<int>(a.body);
        r.endB = a.mc ? kMc : kAsc;
        r.prominent = ac.alpha() >= 100;
        draws.push_back({ r, ac, w, a.def->type == AspectType::Quincunx ? Qt::DotLine : Qt::SolidLine,
                          Qt::RoundCap, 0, true });
    }
    m_lines.clear();
    for (const Draw& d : draws) m_lines.push_back(d.rec);
    const LineRec* hovLine = m_hover < 0 ? hoveredLine() : nullptr;
    auto drawLine = [&](const Draw& d, bool hl) {
        QColor ac = d.color;
        double w = d.w;
        if (hl) {
            ac.setAlpha(255);
            w = std::max(w, 2.0) + 1.4;
        } else if (hovLine) {
            ac.setAlpha(std::min(ac.alpha(), 40));   // another line is being read
        }
        if (d.rec.ring) {
            // arc along the aspect circle between the two points (Qt angles: counter-clockwise
            // from 3 o'clock, as pt() places longitudes), then the ring halfway
            const double span = std::remainder(d.rec.lonB - d.rec.lonA, 360.0);
            if (std::fabs(span) > 0.05) {
                p.setPen(QPen(ac, hl ? 4.0 : 3.0, d.style == Qt::DashLine ? Qt::DashLine : Qt::SolidLine, Qt::FlatCap));
                const double a0 = 180.0 + d.rec.lonA - m_asc;
                p.drawArc(QRectF(m_center.x() - rAsp, m_center.y() - rAsp, 2 * rAsp, 2 * rAsp),
                          static_cast<int>(std::lround(a0 * 16)), static_cast<int>(std::lround(span * 16)));
            }
            p.setPen(QPen(ac, hl ? 3.0 : 2.0));
            p.setBrush(col.panel);
            p.drawEllipse(d.rec.mid, 4.5, 4.5);
            p.setBrush(Qt::NoBrush);
            return;
        }
        p.setPen(QPen(ac, w, d.style, d.cap));
        p.drawLine(d.rec.p1, d.rec.p2);
        p.setPen(Qt::NoPen);
        if (d.blueDots) {
            QColor tc = col.transit;
            tc.setAlpha(ac.alpha());
            p.setBrush(tc);
            const double dr = hl ? 3.2 : 2.4;
            p.drawEllipse(d.rec.p1, dr, dr);
            if (d.blueDots == 2) p.drawEllipse(d.rec.p2, dr, dr);
        }
        if (d.angleDot) {
            p.setBrush(ac);
            p.drawEllipse(d.rec.p1, hl ? 3.2 : 2.5, hl ? 3.2 : 2.5);
        }
        p.setBrush(Qt::NoBrush);
    };
    const Draw* hovDraw = nullptr;
    for (const Draw& d : draws) {
        if (hovLine && d.rec.key == hovLine->key) { hovDraw = &d; continue; }
        drawLine(d, false);
    }
    if (hovDraw) drawLine(*hovDraw, true);
    p.setBrush(Qt::NoBrush);

    // ---- aspect symbols: a small disc with the aspect's glyph in the middle of each line, in
    // the line's colour. Placed in order of strength (tightest orb first); a symbol that would
    // cover another slides along its line, and is left out if there is no room. The placement
    // does not depend on the hovered line, so symbols stay put while lines are read.
    m_badges.clear();
    if (m_showAspects && m_showGlyphs) {
        const double gPx = std::clamp(R * 0.036, 9.0, 15.0);
        const double br = gPx * 0.68;   // disc radius
        QFont gFont("Segoe UI Symbol");
        gFont.setPixelSize(static_cast<int>(std::lround(br * 1.6)));
        std::vector<const Draw*> order;
        for (const Draw& d : draws)
            if (d.color.alpha() >= 100) order.push_back(&d);   // faded lines carry no symbol
        std::stable_sort(order.begin(), order.end(), [](const Draw* x, const Draw* y) {
            const bool fx = x->color.alpha() == 255, fy = y->color.alpha() == 255;   // in focus first
            if (fx != fy) return fx;
            return x->rec.orb < y->rec.orb;
        });
        static const double kTry[] = { 0.5, 0.42, 0.58, 0.34, 0.66, 0.27, 0.73 };
        auto place = [&](const LineRec& l, bool force) -> std::optional<QPointF> {
            auto isFree = [&](QPointF c) {
                for (const Badge& b : m_badges)
                    if (QLineF(c, b.c).length() < b.r + br + 1.5) return false;
                return true;
            };
            if (l.ring) {   // a conjunction: on the circle, else stepped inwards (joined by a stem)
                for (int k = 0; k < 3; ++k) {
                    const QPointF c = pt(rAsp - k * br * 2.4, l.midLon);
                    if (isFree(c)) return c;
                }
                return force ? std::optional<QPointF>(l.mid) : std::nullopt;
            }
            const QPointF v = l.p2 - l.p1;
            const double len = std::hypot(v.x(), v.y());
            if (len < br * 5.0 && !force) return std::nullopt;   // too short to carry a symbol
            for (double t : kTry) {
                const QPointF c = l.p1 + v * t;
                bool free = true;
                for (const Badge& b : m_badges)
                    if (QLineF(c, b.c).length() < b.r + br + 1.5) { free = false; break; }
                if (free) return c;
            }
            if (force) return l.p1 + v * 0.5;
            return std::nullopt;
        };
        auto drawBadge = [&](const Draw& d, QPointF c, bool hl) {
            QColor ac = d.color;
            int alpha = hl ? 255 : ac.alpha();
            if (!hl && hovLine) alpha = std::min(alpha, 60);   // another line is being read
            ac.setAlpha(alpha);
            QColor fill = col.bg;
            fill.setAlpha(hl || !hovLine ? 255 : 150);
            const double r = hl ? br * 1.2 : br;
            if (d.rec.ring && QLineF(c, d.rec.mid).length() > 1.0) {   // stem from the circle to the symbol
                p.setPen(QPen(ac, 1.0));
                p.drawLine(d.rec.mid, c);
            }
            p.setPen(QPen(ac, hl ? 1.6 : 1.1));
            p.setBrush(fill);
            p.drawEllipse(c, r, r);
            p.setBrush(Qt::NoBrush);
            QFont f = gFont;
            // Segoe UI Symbol draws the sextile, opposition and conjunction glyphs small: give them more size
            const AspectType ty = d.rec.def->type;
            const double k = (ty == AspectType::Opposition || ty == AspectType::Sextile || ty == AspectType::Conjunction) ? 1.3 : 1.0;
            f.setPixelSize(static_cast<int>(std::lround(br * 1.6 * k * (hl ? 1.2 : 1.0))));
            p.setFont(f);
            p.setPen(ac);
            p.drawText(QRectF(c.x() - r * 1.5, c.y() - r * 1.5, r * 3, r * 3), Qt::AlignCenter,
                       QString::fromUtf16(d.rec.def->glyph) + QChar(0xFE0E));
        };
        std::vector<std::pair<const Draw*, QPointF>> placed;
        for (const Draw* d : order)
            if (auto c = place(d->rec, false)) {
                m_badges.push_back({ d->rec.key, *c, br });
                placed.push_back({ d, *c });
            }
        // the hovered line always shows its symbol, on top
        const Draw* hovD = nullptr;
        QPointF hovC;
        for (const auto& [d, c] : placed) {
            if (hovDraw && d == hovDraw) { hovD = d; hovC = c; continue; }
            drawBadge(*d, c, false);
        }
        if (hovDraw && !hovD) {
            hovD = hovDraw;
            hovC = hovDraw->rec.ring ? hovDraw->rec.mid : hovDraw->rec.p1 + (hovDraw->rec.p2 - hovDraw->rec.p1) * 0.5;
        }
        if (hovD) drawBadge(*hovD, hovC, true);
    }

    // ---- the four angles: AC-DC horizon and MC-IC meridian through the wheel, labels outside
    for (const Angle& an : angles) {
        const bool on = (an.key == kAsc || an.key == kDsc) ? m_selected == kAsc : m_selected == kMc;
        const bool primary = an.key == kAsc || an.key == kMc;
        const QColor ink = on ? col.accent : col.text;
        p.setPen(QPen(ink, primary ? 1.8 : 1.4, Qt::SolidLine, Qt::FlatCap));
        p.drawLine(pt(rAsp, an.lon), pt(rZod, an.lon));
        // through the zodiac band only a hairline, so the sign glyphs stay readable
        QColor hair = ink;
        hair.setAlpha(110);
        p.setPen(QPen(hair, 1, Qt::SolidLine, Qt::FlatCap));
        p.drawLine(pt(rZod, an.lon), pt(R, an.lon));
        p.setPen(QPen(ink, primary ? 1.8 : 1.4, Qt::SolidLine, Qt::FlatCap));
        if (primary) {   // arrowhead just outside the wheel on AC and MC
            const QPointF tip = pt(R + lblGap - 2, an.lon);
            const double half = 4.5 / R * 180.0 / kPi;
            QPolygonF head;
            head << tip << pt(R - 3, an.lon + half) << pt(R - 3, an.lon - half);
            p.setPen(Qt::NoPen);
            p.setBrush(ink);
            p.drawPolygon(head);
            p.setBrush(Qt::NoBrush);
        } else {         // short stub on DC and IC
            p.drawLine(pt(R, an.lon), pt(R + lblGap - 3, an.lon));
        }

        const double d = R + lblGap + an.ext;
        const QPointF q = m_center + QPointF(an.dx * d, an.dy * d);
        const QRectF box(q.x() - an.w / 2, q.y() - an.h / 2, an.w, an.h);
        const LineRec* hl = m_hover < 0 ? hoveredLine() : nullptr;
        const bool hov = m_hover == an.key || (hl && an.key == hl->endB && hl->key.kind == ToAngle);
        p.setPen(QPen(on ? col.accent : col.line, 1));
        p.setBrush(on ? col.accentBg : hov ? col.panel2 : col.bg);
        p.drawRoundedRect(box, 3, 3);
        p.setBrush(Qt::NoBrush);
        p.setFont(lblFont);
        p.setPen(on ? col.accent : col.text);
        p.drawText(box, Qt::AlignCenter, an.text);
        m_hits.push_back({ q, std::max(an.w, an.h) * 0.55, an.key });
    }

    // ---- bodies (after the angles so glyphs sit on top of the axis lines)
    drawBodies(p, c, natalBand, col.text, false);
    if (hasT) drawBodies(p, *m_transit, transitBand, col.transit, true);

    // ---- corner info (top left, in the empty space beside the wheel)
    if (!m_corner.kicker.isEmpty()) {
        const CornerInfo& ci = m_corner;
        const QFont capsF = theme::uiFont(10.5, true);
        const QFont headF = theme::uiFont(24, true);
        const QFont chipF = theme::uiFont(10.5, true);
        const QFont lineF = theme::uiFont(12.5);
        const QFont keyF = theme::uiFont(11.5);
        const QFont valF = theme::uiFont(11.5, true);
        const QFontMetricsF capsM(capsF), headM(headF), chipM(chipF), lineM(lineF), keyM(keyF), valM(valF);
        const double x = 14, rowH = 19;
        const QString chip = QStringLiteral("current");

        // measure
        double w = std::max(capsM.horizontalAdvance(ci.kicker.toUpper()),
                            headM.horizontalAdvance(ci.headline) + (ci.current ? chipM.horizontalAdvance(chip) + 22 : 0));
        for (const QString& l : ci.lines) w = std::max(w, lineM.horizontalAdvance(l));
        double kw = 0, vw = 0;
        for (const auto& r : ci.rows) {
            kw = std::max(kw, keyM.horizontalAdvance(r.first));
            vw = std::max(vw, valM.horizontalAdvance(r.second));
        }
        if (!ci.rows.empty()) w = std::max({ w, kw + 12 + vw, capsM.horizontalAdvance(ci.rowsTitle.toUpper()) });
        double h = 16 + headM.height() + ci.lines.size() * 18;
        if (!ci.rows.empty()) h += 14 + 18 + rowH * ci.rows.size();

        // a backing panel keeps it readable if a narrow window pushes the wheel underneath
        QColor back = col.bg;
        back.setAlpha(225);
        p.setPen(Qt::NoPen);
        p.setBrush(back);
        p.drawRoundedRect(QRectF(x - 8, 6, w + 16, h + 10), 4, 4);
        p.setBrush(Qt::NoBrush);

        double y = 12;
        p.setFont(capsF);
        p.setPen(col.faint);
        p.drawText(QPointF(x, y + capsM.ascent()), ci.kicker.toUpper());
        y += 16;
        p.setFont(headF);
        p.setPen(col.text);
        p.drawText(QPointF(x, y + headM.ascent()), ci.headline);
        if (ci.current) {
            const double cx = x + headM.horizontalAdvance(ci.headline) + 10;
            const QRectF cr(cx, y + headM.ascent() - chipM.height() - 4, chipM.horizontalAdvance(chip) + 12, chipM.height() + 4);
            p.setPen(Qt::NoPen);
            p.setBrush(col.accentBg);
            p.drawRoundedRect(cr, 3, 3);
            p.setBrush(Qt::NoBrush);
            p.setFont(chipF);
            p.setPen(col.accent);
            p.drawText(cr, Qt::AlignCenter, chip);
        }
        y += headM.height();
        p.setFont(lineF);
        for (int i = 0; i < ci.lines.size(); ++i) {
            p.setPen(i == 0 ? col.text : col.dim);
            p.drawText(QPointF(x, y + lineM.ascent()), ci.lines[i]);
            y += 18;
        }
        if (!ci.rows.empty()) {
            y += 14;
            p.setFont(capsF);
            p.setPen(col.faint);
            p.drawText(QPointF(x, y + capsM.ascent()), ci.rowsTitle.toUpper());
            y += 18;
            for (const auto& r : ci.rows) {
                p.setFont(keyF);
                p.setPen(col.dim);
                p.drawText(QPointF(x, y + 13), r.first);
                p.setFont(valF);
                p.setPen(col.text);
                p.drawText(QPointF(x + kw + 12, y + 13), r.second);
                y += rowH;
            }
        }
    }

    // ---- aspect totals (bottom right)
    if (!m_totals.title.isEmpty()) {
        const AspectTotals& t = m_totals;
        const QFont capsF = theme::uiFont(10.5, true);
        const QFont subF = theme::uiFont(11);
        const QFont numF = theme::uiFont(15, true);
        const QFont keyF = theme::uiFont(11.5);
        const QFontMetricsF capsM(capsF), subM(subF), numM(numF), keyM(keyF);
        const int total = t.pos + t.neg + t.neu;
        const int net = t.pos - t.neg;
        struct R { QString num, key; QColor c; };
        const std::vector<R> rows = {
            { QStringLiteral("+%1").arg(t.pos), QStringLiteral("positive"), col.good },
            { QString::fromUtf8("−%1").arg(t.neg), QStringLiteral("negative"), col.bad },
            { QString::number(t.neu), QStringLiteral("neutral"), col.dim },
        };
        const QString netKey = QStringLiteral("net  ·  %1 aspects").arg(total);
        const QString netNum = net > 0 ? QStringLiteral("+%1").arg(net) : net < 0 ? QString::fromUtf8("−%1").arg(-net) : QStringLiteral("0");
        QFont keyBold = keyF;
        keyBold.setBold(true);
        double nw = numM.horizontalAdvance(netNum), kw = QFontMetricsF(keyBold).horizontalAdvance(netKey) + 2;
        for (const R& r : rows) {
            nw = std::max(nw, numM.horizontalAdvance(r.num));
            kw = std::max(kw, keyM.horizontalAdvance(r.key));
        }
        const double rowH = numM.height() + 1;
        const double w = std::max({ nw + 10 + kw, capsM.horizontalAdvance(QStringLiteral("ASPECTS")), subM.horizontalAdvance(t.title) });
        const double h = 16 + 17 + rowH * 4 + 7;
        const double x = width() - 14 - w;
        double y = height() - 12 - h;

        QColor back = col.bg;
        back.setAlpha(225);
        p.setPen(Qt::NoPen);
        p.setBrush(back);
        p.drawRoundedRect(QRectF(x - 8, y - 6, w + 16, h + 12), 4, 4);
        p.setBrush(Qt::NoBrush);

        p.setFont(capsF);
        p.setPen(col.faint);
        p.drawText(QPointF(x, y + capsM.ascent()), QStringLiteral("ASPECTS"));
        y += 16;
        p.setFont(subF);
        p.setPen(col.dim);
        p.drawText(QPointF(x, y + subM.ascent()), t.title);
        y += 17;
        auto row = [&](const QString& num, const QString& key, const QColor& c, bool bold) {
            p.setFont(numF);
            p.setPen(c);
            p.drawText(QRectF(x, y, nw, rowH), Qt::AlignRight | Qt::AlignVCenter, num);
            QFont kf = keyF;
            kf.setBold(bold);
            p.setFont(kf);
            p.setPen(bold ? col.text : col.dim);
            p.drawText(QRectF(x + nw + 10, y, kw + 4, rowH), Qt::AlignLeft | Qt::AlignVCenter, key);
            y += rowH;
        };
        for (const R& r : rows) row(r.num, r.key, r.c, false);
        y += 4;
        p.setPen(QPen(col.line, 1));
        p.drawLine(QPointF(x, y - 2), QPointF(x + w, y - 2));
        row(netNum, netKey, net > 0 ? col.good : net < 0 ? col.bad : col.text, true);
    }

    // ---- line key (bottom left): which lines are which
    if (hasT && m_showAspects && (m_legendSolid || m_legendDashed)) {
        const QFont lf = theme::uiFont(11);
        p.setFont(lf);
        const QFontMetricsF fm(lf);
        double y = height() - 14.0 - (m_legendSolid && m_legendDashed ? 18.0 : 0.0);
        auto keyLine = [&](bool dashed, const QString& text) {
            const double x = 14;
            p.setPen(QPen(col.dim, 1.6, dashed ? Qt::DashLine : Qt::SolidLine, Qt::FlatCap));
            p.drawLine(QPointF(x, y), QPointF(x + 26, y));
            p.setPen(Qt::NoPen);
            p.setBrush(col.transit);
            p.drawEllipse(QPointF(x, y), 2.4, 2.4);
            if (dashed) p.drawEllipse(QPointF(x + 26, y), 2.4, 2.4);
            p.setBrush(Qt::NoBrush);
            p.setPen(col.dim);
            p.drawText(QPointF(x + 34, y + fm.ascent() / 2 - 1), text);
            y += 18;
        };
        if (m_legendSolid) keyLine(false, m_legendWord + QString::fromUtf8(" → ") + m_innerName);
        if (m_legendDashed) keyLine(true, m_legendWord + QString::fromUtf8(" → ") + m_legendWord);
    }

    // ---- hover card last, above everything: a planet / angle, else an aspect line (at the mouse)
    if (m_hover < 0) {
        if (const LineRec* l = hoveredLine()) {
            const CardData card = lineCard(*l);
            paintHoverCard(p, QRectF(m_mouse.x() - 10, m_mouse.y() - 10, 20, 20), QRectF(rect()), card, 440);
        }
    }
    if (m_hover >= 0) {
        CardData card;
        auto it = m_cards.find(m_hover);
        if (it != m_cards.end()) card = it->second;
        else if (m_hover == kDsc || m_hover == kIc) card = angleCard(m_hover);
        if (!card.empty())
            for (const Hit& h : m_hits)
                if (h.key == m_hover) {
                    paintHoverCard(p, QRectF(h.c.x() - h.r, h.c.y() - h.r, 2 * h.r, 2 * h.r), QRectF(rect()), card);
                    break;
                }
    }
}

void WheelWidget::setCornerWidget(QWidget* w)
{
    m_cornerWidget = w;
    w->setParent(this);
    w->adjustSize();
    w->move(width() - w->width() - 8, 6);
    w->raise();
}

void WheelWidget::resizeEvent(QResizeEvent* e)
{
    QWidget::resizeEvent(e);
    if (m_cornerWidget) m_cornerWidget->move(width() - m_cornerWidget->width() - 8, 6);
}
