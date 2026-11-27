#pragma once

#include "astro/Aspects.h"
#include "astro/Ephemeris.h"
#include "HoverCard.h"

#include <QStringList>
#include <QWidget>
#include <map>
#include <optional>

// Western-style circular chart: zodiac ring, houses, natal planets,
// an optional outer ring of transiting planets, and aspect lines.
class WheelWidget : public QWidget {
    Q_OBJECT
public:
    // Keys for the angles (body keys are 0..11, transit bodies 100 + body).
    static constexpr int kAsc = 12, kMc = 13, kDsc = 14, kIc = 15;

    explicit WheelWidget(QWidget* parent = nullptr);

    // aspects: if transit is set, Aspect::a refers to the transit chart and ::b to natal.
    void setData(const astro::Chart& natal, const std::optional<astro::Chart>& transit,
                 const std::vector<astro::Aspect>& aspects, bool includeOuter);

    // Hover cards, keyed by body index (natal), 100 + body index (transit ring), kAsc or kMc.
    // DC and IC cards are built by the widget.
    void setCards(const std::map<int, CardData>& cards) { m_cards = cards; update(); }
    // body index, 100 + body index (outer ring), kAsc or kMc (-1 = none)
    void setSelected(int body) { if (body != m_selected) { m_selected = body; update(); } }
    void setShowAspects(bool on) { m_showAspects = on; update(); }
    // The aspect's symbol on a small disc in the middle of each line.
    void setShowAspectGlyphs(bool on) { m_showGlyphs = on; update(); }
    // Leave out minor aspects (quincunx), like the Aspects tab's "Only major aspects".
    void setMajorOnly(bool on) { m_majorOnly = on; update(); }
    // Aspects to the inner chart's AC / MC (from the inner chart, or the outer ring when there is one).
    // Always drawn; a hovered or selected angle or planet brings its own forward. Call after setData.
    void setAngleAspects(const std::vector<astro::AngleAspect>& a) { m_angleAspects = a; update(); }
    // Aspects within the outer ring (transit to transit): dashed lines. Call after setData.
    void setOuterAspects(const std::vector<astro::Aspect>& a) { m_outerAspects = a; update(); }
    // Small key in the bottom-left corner: solid = outer ring to chart, dashed = within the outer ring.
    // word names the outer ring: "transit", "progressed", "lunation"
    void setLineLegend(bool solid, bool dashed, const QString& word = QStringLiteral("transit"))
    {
        m_legendSolid = solid; m_legendDashed = dashed; m_legendWord = word; update();
    }
    // A widget kept in the top-right corner (the aspect-lines settings button).
    void setCornerWidget(QWidget* w);
    // Info block in the top-left corner, in the empty space beside the wheel (returns:
    // the return moment, then the profection year). An empty kicker hides it.
    struct CornerInfo {
        QString kicker;          // small caps line, e.g. "Solar return"
        QString headline;        // large, e.g. "2026"
        bool current = false;    // "current" badge next to the headline
        QStringList lines;       // first in text colour, the rest dimmed
        QString rowsTitle;       // small caps title of the rows below, e.g. "Profection year"
        std::vector<std::pair<QString, QString>> rows;
    };
    void setCornerInfo(const CornerInfo& info) { m_corner = info; update(); }
    // Aspect totals in the bottom-right corner (the Aspects tab's rows): positive (trine, sextile),
    // negative (square, opposition), neutral (conjunction, quincunx). An empty title hides it.
    struct AspectTotals {
        QString title;      // e.g. "transit → natal"
        int pos = 0, neg = 0, neu = 0;
    };
    void setAspectTotals(const AspectTotals& t) { m_totals = t; update(); }
    // Names of the two charts for the aspect-line hover card: the inner chart ("natal", "return")
    // and the outer ring ("transit", "progressed", "directed", "lunation", "natal"; empty = none).
    void setChartNames(const QString& inner, const QString& outer) { m_innerName = inner; m_outerName = outer; update(); }

    QSize sizeHint() const override { return { 600, 600 }; }

    // Test hook for off-screen snapshots: put the mouse on the drawn line between points a and b
    // (hit keys as in the hover card: body, 100 + body, kAsc, kMc) and hover whatever the normal
    // hit test finds there. Returns what was hit, or why nothing was.
    QString probeLine(int a, int b);

signals:
    void bodyClicked(int body);   // body index, 100 + body for the outer ring, kAsc / kMc
    void emptyClicked();   // a click on the wheel away from any planet or angle

protected:
    void paintEvent(QPaintEvent*) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mousePressEvent(QMouseEvent* e) override;
    void leaveEvent(QEvent* e) override;
    void resizeEvent(QResizeEvent* e) override;

private:
    struct Ring { double inner, outer; };
    void drawBodies(QPainter& p, const astro::Chart& c, Ring ring, const QColor& color, bool transit);
    int hitAt(const QPointF& pos) const;
    CardData angleCard(int key) const;

    QPointF pt(double r, double lon) const;

    std::optional<astro::Chart> m_natal;
    std::optional<astro::Chart> m_transit;
    QString m_legendWord = QStringLiteral("transit");
    AspectTotals m_totals;
    std::vector<astro::Aspect> m_aspects;
    std::vector<astro::AngleAspect> m_angleAspects;
    std::vector<astro::Aspect> m_outerAspects;
    bool m_legendSolid = false, m_legendDashed = false;
    QWidget* m_cornerWidget = nullptr;
    CornerInfo m_corner;
    bool m_includeOuter = true;
    bool m_showAspects = true;
    bool m_showGlyphs = true;
    bool m_majorOnly = false;
    std::map<int, CardData> m_cards;
    int m_selected = -1;   // body index
    int m_hover = -1;      // card key (body, or 100 + body for transit)
    struct Hit { QPointF c; double r; int key; };
    std::vector<Hit> m_hits;

    // Aspect lines as drawn in the last paint, for hovering them. A line is identified by
    // (kind, a, b, type) so the hover survives repaints that add or drop other lines.
    enum LineKind { InnerInner, OuterInner, OuterOuter, ToAngle };
    struct LineKey {
        int kind = -1, a = -1, b = -1, type = -1;   // a, b: body indices; ToAngle: b = kAsc / kMc
        bool valid() const { return kind >= 0; }
        bool operator==(const LineKey& o) const { return kind == o.kind && a == o.a && b == o.b && type == o.type; }
    };
    struct LineRec {
        LineKey key;
        QPointF p1, p2;          // ends on the aspect circle (p1 = first point)
        bool ring = false;       // conjunction: a short arc on the aspect circle from p1 to p2, ring at mid
        QPointF mid;             // conjunction: the point halfway between the two on the aspect circle
        double midLon = 0, lonA = 0, lonB = 0;
        bool prominent = true;   // drawn at full strength (not faded by a focus)
        const astro::AspectDef* def = nullptr;
        double orb = 0;
        bool applying = false;
        int endA = -1, endB = -1;   // hit keys of the two points (body, 100 + body, kAsc, kMc)
    };
    std::vector<LineRec> m_lines;
    // aspect symbols drawn on the lines in the last paint (a symbol hovers its line)
    struct Badge { LineKey key; QPointF c; double r; };
    std::vector<Badge> m_badges;
    LineKey m_hoverLine;
    QPointF m_mouse;
    QString m_innerName = QStringLiteral("natal"), m_outerName;
    LineKey lineAt(const QPointF& pos) const;
    const LineRec* hoveredLine() const;
    CardData lineCard(const LineRec& l) const;
    QString pointName(int key, bool withChart) const;   // "transit Mars", "natal Ascendant"
    double pointLon(int key) const;

    // per-paint geometry
    QPointF m_center;
    double m_asc = 0;
    double m_radius = 1;
};
