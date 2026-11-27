#include "DashaTimeline.h"

#include "DateFormat.h"
#include "Theme.h"
#include "astro/Format.h"

#include <QFontMetricsF>
#include <QMouseEvent>
#include <QPainter>
#include <QToolTip>
#include <algorithm>
#include <cmath>

using namespace astro;

namespace {

constexpr double kLabelW = 96;
constexpr double kBarH = 34;
constexpr double kRowGap = 10;
constexpr double kTop = 6;

QString duration(double days)
{
    const double years = days / 365.25;
    int months = static_cast<int>(std::floor(years * 12.0 + 1e-6));
    int d = static_cast<int>(std::round((years * 12.0 - months) * 30.4375));
    if (d >= 30) { ++months; d = 0; }
    if (months >= 12) return QStringLiteral("%1y %2m").arg(months / 12).arg(months % 12);
    if (months > 0) return QStringLiteral("%1m %2d").arg(months).arg(d);
    return QStringLiteral("%1d").arg(std::max(d, 0));
}

int yearOf(double jd, double off)
{
    int y, m, d;
    double h;
    revJulian(jd + off / 24.0, y, m, d, h);
    return y;
}

const char* kNames[] = { "Maha", "Antar", "Pratyantar", "Sookshma" };

} // namespace

DashaTimeline::DashaTimeline(QWidget* parent) : QWidget(parent)
{
    setMouseTracking(true);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setFixedHeight(static_cast<int>(kTop + kLevels * (kBarH + kRowGap) + 18));
}

void DashaTimeline::setData(const std::vector<DashaPeriod>& mds, double nowJd, std::function<double(double)> offsetAt)
{
    m_now = nowJd;
    if (offsetAt) m_offsetAt = std::move(offsetAt);
    m_levels[0] = mds;
    for (auto& l : m_levels[0]) l.sub.clear();   // sub-levels are built on demand
    m_sel[0] = std::max(0, periodAt(m_levels[0], nowJd));
    rebuildFrom(1);
    update();
}

void DashaTimeline::rebuildFrom(int level)
{
    for (int l = level; l < kLevels; ++l) {
        const auto& parentList = m_levels[l - 1];
        if (parentList.empty()) { m_levels[l].clear(); continue; }
        m_levels[l] = vimshottariSub(parentList[m_sel[l - 1]]);
        const int run = periodAt(m_levels[l], m_now);
        m_sel[l] = run >= 0 ? run : 0;
    }
}

void DashaTimeline::select(int l, int i)
{
    if (l < 0 || l >= kLevels || i < 0 || i >= static_cast<int>(m_levels[l].size())) return;
    m_sel[l] = i;
    if (l + 1 < kLevels) rebuildFrom(l + 1);
    update();
    emit selectionChanged();
}

QRectF DashaTimeline::barRect(int l) const
{
    return QRectF(12 + kLabelW, kTop + l * (kBarH + kRowGap), width() - 24 - kLabelW, kBarH);
}

int DashaTimeline::segmentAt(int l, double x) const
{
    const auto& list = m_levels[l];
    if (list.empty()) return -1;
    const QRectF r = barRect(l);
    const double a = list.front().startJd, b = list.back().endJd;
    const double jd = a + (x - r.left()) / r.width() * (b - a);
    for (int i = 0; i < static_cast<int>(list.size()); ++i)
        if (jd >= list[i].startJd && jd < list[i].endJd) return i;
    return -1;
}

void DashaTimeline::mousePressEvent(QMouseEvent* e)
{
    for (int l = 0; l < kLevels; ++l)
        if (barRect(l).contains(e->position())) {
            int i = segmentAt(l, e->position().x());
            if (i >= 0) select(l, i);
            return;
        }
}

void DashaTimeline::mouseMoveEvent(QMouseEvent* e)
{
    int hl = -1, hs = -1;
    for (int l = 0; l < kLevels; ++l)
        if (barRect(l).contains(e->position())) {
            hl = l;
            hs = segmentAt(l, e->position().x());
        }
    if (hl != m_hoverLevel || hs != m_hoverSeg) {
        m_hoverLevel = hl;
        m_hoverSeg = hs;
        setCursor(hs >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
        update();
    }
    if (hl >= 0 && hs >= 0) {
        const DashaPeriod& p = m_levels[hl][hs];
        const bool cur = m_now >= p.startJd && m_now < p.endJd;
        QToolTip::showText(e->globalPosition().toPoint(),
                           QStringLiteral("%1 %2 · %3 → %4 · %5%6")
                               .arg(QString::fromLatin1(kNames[hl]), bodyName(p.lord), datefmt::jd(p.startJd, m_offsetAt(p.startJd), false),
                                    datefmt::jd(p.endJd, m_offsetAt(p.endJd), false), duration(p.endJd - p.startJd),
                                    cur ? QStringLiteral(" · running") : QString()),
                           this);
    }
}

void DashaTimeline::leaveEvent(QEvent*)
{
    m_hoverLevel = m_hoverSeg = -1;
    update();
}

void DashaTimeline::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, false);
    const auto& c = theme::colors();
    p.fillRect(rect(), c.bg);

    const QFont fName = theme::uiFont(10.5, true);
    const QFont fSpan = theme::monoFont(10.5);
    const QFont fLord = theme::uiFont(12, true);
    const QFont fDur = theme::monoFont(10);
    const QFontMetricsF mLord(fLord), mDur(fDur);

    for (int l = 0; l < kLevels; ++l) {
        const auto& list = m_levels[l];
        const QRectF bar = barRect(l);
        if (list.empty()) continue;
        const double a = list.front().startJd, b = list.back().endJd;

        // label: level name + span
        p.setFont(fName);
        p.setPen(c.faint);
        p.drawText(QRectF(12, bar.top() + 1, kLabelW - 6, 16), Qt::AlignLeft | Qt::AlignVCenter,
                   QString::fromLatin1(kNames[l]).toUpper());
        p.setFont(fSpan);
        p.drawText(QRectF(12, bar.top() + 17, kLabelW - 6, 16), Qt::AlignLeft | Qt::AlignVCenter,
                   QString::number(yearOf(a, m_offsetAt(a))) + QString::fromUtf8("–") + QString::number(yearOf(b, m_offsetAt(b))));

        p.fillRect(bar, c.panel);
        for (int i = 0; i < static_cast<int>(list.size()); ++i) {
            const DashaPeriod& s = list[i];
            const double x0 = bar.left() + (s.startJd - a) / (b - a) * bar.width();
            const double x1 = bar.left() + (s.endJd - a) / (b - a) * bar.width();
            QRectF seg(x0, bar.top(), x1 - x0, bar.height());
            const bool on = i == m_sel[l];
            const bool cur = m_now >= s.startJd && m_now < s.endJd;
            QColor fill = on ? c.accentBg : cur ? QColor(0xff, 0xf6, 0xe5) : c.bg;
            if (l == m_hoverLevel && i == m_hoverSeg && !on) fill = c.panel2;
            p.fillRect(seg, fill);
            if (on) p.fillRect(QRectF(seg.left(), seg.bottom() - 3, seg.width(), 3), c.accent);
            p.setPen(QPen(c.line, 1));
            p.drawLine(QPointF(x1, bar.top()), QPointF(x1, bar.bottom()));

            // lord and duration when there is room
            const QString lord = bodyShort(s.lord);
            const QString dur = duration(s.endJd - s.startJd);
            p.save();
            p.setClipRect(seg.adjusted(1, 0, -1, 0));
            if (seg.width() >= mLord.horizontalAdvance(lord) + 6) {
                p.setFont(fLord);
                p.setPen(on ? c.accent : c.text);
                p.drawText(QRectF(seg.left() + 5, seg.top() + 2, seg.width() - 6, 16), Qt::AlignLeft | Qt::AlignVCenter, lord);
            }
            if (seg.width() >= mDur.horizontalAdvance(dur) + 8) {
                p.setFont(fDur);
                p.setPen(c.faint);
                p.drawText(QRectF(seg.left() + 5, seg.top() + 17, seg.width() - 6, 14), Qt::AlignLeft | Qt::AlignVCenter, dur);
            }
            p.restore();
        }
        p.setPen(QPen(c.line, 1));
        p.setBrush(Qt::NoBrush);
        p.drawRect(bar);

        if (m_now >= a && m_now < b) {
            const double x = bar.left() + (m_now - a) / (b - a) * bar.width();
            p.fillRect(QRectF(x - 1, bar.top() - 3, 2, bar.height() + 6), c.bad);
        }
    }

    // legend
    const double y = kTop + kLevels * (kBarH + kRowGap) - 4;
    p.fillRect(QRectF(12 + kLabelW, y + 3, 2, 10), c.bad);
    p.setFont(theme::uiFont(11));
    p.setPen(c.faint);
    p.drawText(QRectF(12 + kLabelW + 8, y, 600, 16), Qt::AlignLeft | Qt::AlignVCenter,
               "now · " + datefmt::jd(m_now, m_offsetAt(m_now), true) + "   ·   click a period to drill down");
}
