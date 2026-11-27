#pragma once

#include "astro/Gochara.h"

#include <QWidget>
#include <functional>
#include <vector>

// Moorthy Nirnaya transit score over a range of years (Vedic mode "Gochara").
// Top: the combined Moorthy score of the selected planets as a step line. The zero line is the
// neutral score (see moorthyNeutral): +1 = every planet in its best Moorthy, green above, red below.
// Below: one lane per planet, coloured by the Moorthy of each stay (gold, silver, copper, iron)
// with the sign and house.
// Hovering shows the breakdown at that date.
class GocharaGraph : public QWidget {
    Q_OBJECT
public:
    struct Lane {
        astro::Body body;
        std::vector<astro::GocharaIngress> ingresses;   // [0] may lie before the range: the stay in force at its start
    };

    explicit GocharaGraph(QWidget* parent = nullptr);

    // offsetAt: UTC offset in hours of the chart's time zone at a moment (for dates and year marks)
    void setData(std::vector<Lane> lanes, int fromYear, int toYear, double nowJd, bool halving,
                 std::function<double(double)> offsetAt);

    QSize sizeHint() const override { return { 900, 520 }; }
    QSize minimumSizeHint() const override { return { 420, 260 }; }

protected:
    void paintEvent(QPaintEvent*) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void leaveEvent(QEvent*) override;

private:
    struct Step { double from, to, total; };   // total on the 1.000 scale
    void rebuild();
    QRectF plotRect() const;
    QRectF laneRect(int i) const;
    double xOf(double jd) const;
    double jdAt(double x) const;
    double yOf(double v) const;   // v in -1..1
    int activeIndex(const Lane& l, double jd) const;
    double laneShare() const { return m_lanes.empty() ? 0.0 : 1.0 / m_lanes.size(); }
    double neutral() const { return astro::moorthyNeutral(m_halving); }
    double plotted(double total) const { return (total - neutral()) / (1.0 - neutral()); }   // 1.000 -> +1

    std::vector<Lane> m_lanes;
    std::vector<Step> m_steps;
    int m_fromYear = 2020, m_toYear = 2030;
    double m_start = 0, m_end = 1, m_now = 0;
    bool m_halving = false;
    std::function<double(double)> m_offsetAt = [](double) { return 0.0; };
    double m_hoverX = -1;
};
