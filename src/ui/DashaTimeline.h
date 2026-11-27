#pragma once

#include "astro/Vedic.h"

#include <QWidget>
#include <array>
#include <functional>
#include <vector>

// Four stacked Vimshottari bars (Maha, Antar, Pratyantar, Sookshma). Each bar spans its parent
// period; segment widths are proportional to length. A red line marks "now". Clicking a
// segment drills down: the bars below then show that period's sub-periods.
class DashaTimeline : public QWidget {
    Q_OBJECT
public:
    static constexpr int kLevels = 4;

    explicit DashaTimeline(QWidget* parent = nullptr);

    // mahadashas: full cycle from birth. nowJd: reference moment.
    // offsetAt: UTC offset in hours at a moment (the chart's time zone), for date labels.
    void setData(const std::vector<astro::DashaPeriod>& mahadashas, double nowJd, std::function<double(double)> offsetAt);

    // Periods shown on a level, and the selected index in it.
    const std::vector<astro::DashaPeriod>& level(int l) const { return m_levels[l]; }
    int selected(int l) const { return m_sel[l]; }
    double nowJd() const { return m_now; }
    // Select period i on level l (deeper levels follow: running period if inside, else the first).
    void select(int l, int i);

    QSize sizeHint() const override { return { 800, kLevels * 44 + 26 }; }
    QSize minimumSizeHint() const override { return { 360, kLevels * 44 + 26 }; }

signals:
    void selectionChanged();

protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void leaveEvent(QEvent*) override;

private:
    void rebuildFrom(int level);
    QRectF barRect(int l) const;
    int segmentAt(int l, double x) const;

    std::array<std::vector<astro::DashaPeriod>, kLevels> m_levels;
    std::array<int, kLevels> m_sel { 0, 0, 0, 0 };
    double m_now = 0;
    std::function<double(double)> m_offsetAt = [](double) { return 0.0; };
    int m_hoverLevel = -1, m_hoverSeg = -1;
};
