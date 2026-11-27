#include "Gochara.h"

#include <QStringList>
#include <cmath>
#include <unordered_map>

namespace astro {

namespace {

int signOf(double lon) { return static_cast<int>(normDeg(lon) / 30.0) % 12; }
int countFrom(int sign, int ref) { return ((sign - ref) % 12 + 12) % 12 + 1; }

} // namespace

Moorthy moorthyOfHouse(int house)
{
    switch (house) {
    case 1: case 6: case 11: return Moorthy::Swarna;
    case 2: case 5: case 9: return Moorthy::Rajatha;
    case 3: case 7: case 10: return Moorthy::Tamra;
    default: return Moorthy::Loha;   // 4, 8, 12
    }
}

QString moorthyName(Moorthy m)
{
    switch (m) {
    case Moorthy::Swarna: return QStringLiteral("Swarna");
    case Moorthy::Rajatha: return QStringLiteral("Rajatha");
    case Moorthy::Tamra: return QStringLiteral("Tamra");
    case Moorthy::Loha: return QStringLiteral("Loha");
    }
    return {};
}

QString moorthyMetal(Moorthy m)
{
    switch (m) {
    case Moorthy::Swarna: return QStringLiteral("gold");
    case Moorthy::Rajatha: return QStringLiteral("silver");
    case Moorthy::Tamra: return QStringLiteral("copper");
    case Moorthy::Loha: return QStringLiteral("iron");
    }
    return {};
}

bool gocharaBenefic(Body b) { return b == Body::Jupiter || b == Body::Venus || b == Body::Mercury; }

namespace {
std::vector<int> goodHouses(Body b)
{
    switch (b) {
    case Body::Sun: return { 3, 6, 10, 11 };
    case Body::Moon: return { 1, 3, 6, 7, 10, 11 };
    case Body::Mars: return { 3, 6, 11 };
    case Body::Mercury: return { 2, 4, 6, 8, 10, 11 };
    case Body::Jupiter: return { 2, 5, 7, 9, 11 };
    case Body::Venus: return { 1, 2, 3, 4, 5, 8, 9, 11, 12 };
    case Body::Saturn: return { 3, 6, 11 };
    case Body::Rahu: case Body::Ketu: return { 3, 6, 11 };
    default: return {};
    }
}
} // namespace

bool gocharaGoodHouse(Body b, int house)
{
    for (int h : goodHouses(b))
        if (h == house) return true;
    return false;
}

QString gocharaGoodHouses(Body b)
{
    QStringList l;
    for (int h : goodHouses(b)) l << QString::number(h);
    return l.join(", ");
}

double moorthyFraction(Body b, Moorthy m, bool halving)
{
    // rank 0 = best
    int rank;
    if (gocharaBenefic(b)) rank = static_cast<int>(m);   // Swarna, Rajatha, Tamra, Loha
    else {
        switch (m) {   // Rajatha, Tamra, Loha, Swarna
        case Moorthy::Rajatha: rank = 0; break;
        case Moorthy::Tamra: rank = 1; break;
        case Moorthy::Loha: rank = 2; break;
        default: rank = 3; break;
        }
    }
    static const double linear[4] = { 1.0, 0.75, 0.5, 0.25 };
    static const double halved[4] = { 1.0, 0.5, 0.25, 0.125 };
    return halving ? halved[rank] : linear[rank];
}

double moorthyNeutral(bool halving) { return halving ? 0.375 : 0.625; }

std::vector<GocharaIngress> gocharaIngresses(Body b, double startJd, double endJd, int refSign, const Settings& s)
{
    std::vector<GocharaIngress> out;
    if (b == Body::Moon || b == Body::Uranus || b == Body::Neptune || b == Body::Pluto) return out;
    const bool ketu = b == Body::Ketu;
    const Body calc = ketu ? Body::Rahu : b;   // Ketu is always opposite Rahu
    const bool node = calc == Body::Rahu;

    double lookback, step;
    switch (calc) {
    case Body::Saturn: lookback = 365.25 * 3.6; step = 2.0; break;
    case Body::Jupiter: lookback = 365.25 * 2.0; step = 2.0; break;
    case Body::Rahu: lookback = 365.25 * 2.0; step = 1.0; break;
    case Body::Mars: lookback = 365.25 * 1.0; step = 1.0; break;
    case Body::Mercury: lookback = 200; step = 0.5; break;
    default: lookback = 200; step = 1.0; break;   // Sun, Venus
    }

    // Positions are computed tropical and shifted by the ayanamsa, which is sampled every 10 days
    // and interpolated: star-based ayanamsas (True Chitra) are slow, and the value changes so
    // smoothly that the interpolation error stays below 0.1 arc-second.
    const bool sid = s.zodiac == Zodiac::Sidereal;
    std::unordered_map<long long, double> ayanGrid;
    auto ayan = [&](double jd) {
        if (!sid) return 0.0;
        const double g = 10.0;
        const long long k = static_cast<long long>(std::floor(jd / g));
        auto at = [&](long long i) {
            auto it = ayanGrid.find(i);
            if (it == ayanGrid.end()) it = ayanGrid.emplace(i, ayanamsaAt(i * g, s.ayanamsa)).first;
            return it->second;
        };
        const double a0 = at(k), a1 = at(k + 1);
        return a0 + (a1 - a0) * (jd / g - k);
    };
    auto lonOf = [&](double jd, Body body, const Settings& set) {
        return normDeg(tropicalLonAt(jd, body, set.trueNode) - ayan(jd));
    };

    struct Cross { double jd; int from, to; };
    std::vector<Cross> cross;
    // sign changes of the body in [from, to], sampled every step and narrowed to about a second
    auto scan = [&](double from, double to, double stepDays, const Settings& set) {
        int prevSign = signOf(lonOf(from, calc, set));
        for (double t = from + stepDays; t <= to + stepDays; t += stepDays) {
            const int cur = signOf(lonOf(t, calc, set));
            if (cur == prevSign) continue;
            double a = t - stepDays, bb = t;
            while (bb - a > 1.0 / 86400.0) {
                const double m = (a + bb) / 2;
                if (signOf(lonOf(m, calc, set)) == prevSign) a = m;
                else bb = m;
            }
            const double jd = (a + bb) / 2;
            const int next = signOf(lonOf(bb, calc, set));
            // the true node wobbles about a degree over a couple of weeks: a quick return over the
            // same boundary cancels the crossing before it, so the first entry is the one that counts
            if (node && !cross.empty() && cross.back().from == next && cross.back().to == prevSign && jd - cross.back().jd < 30.0)
                cross.pop_back();
            else
                cross.push_back({ jd, prevSign, next });
            prevSign = cur;
        }
    };
    const double t0 = startJd - lookback;
    if (node && s.trueNode) {
        // the true node is slow to compute; it stays within about 2 degrees (some 35 days of motion)
        // of the mean node, so find the mean node's ingresses and search the true node around them
        Settings mean = s;
        mean.trueNode = false;
        scan(t0, endJd + 60, 2.0, mean);
        std::vector<double> centres;
        for (const Cross& c : cross) centres.push_back(c.jd);
        cross.clear();
        for (double c : centres) scan(c - 45.0, c + 45.0, 1.0, s);
    } else {
        scan(t0, endJd, step, s);
    }

    // keep the last crossing before the start and everything up to the end
    size_t first = 0;
    for (size_t i = 0; i < cross.size(); ++i)
        if (cross[i].jd <= startJd) first = i;
    for (size_t i = first; i < cross.size(); ++i) {
        const Cross& c = cross[i];
        if (c.jd > endJd) break;
        if (c.jd < startJd && i + 1 < cross.size() && cross[i + 1].jd <= startJd) continue;
        GocharaIngress g;
        g.jdUt = c.jd;
        g.body = b;
        g.fromSign = ketu ? (c.from + 6) % 12 : c.from;
        g.sign = ketu ? (c.to + 6) % 12 : c.to;
        const double dir = normDeg(c.to * 30.0 - c.from * 30.0 + 180.0) - 180.0;   // -30 backwards, +30 forwards
        g.retro = dir < 0;
        g.moonSign = signOf(lonOf(c.jd, Body::Moon, s));
        g.house = countFrom(g.sign, refSign);
        g.moonHouse = countFrom(g.moonSign, refSign);
        g.moorthy = moorthyOfHouse(g.moonHouse);
        g.good = gocharaGoodHouse(b, g.house);
        out.push_back(g);
    }
    return out;
}

int gocharaVedhaHouse(Body b, int house)
{
    // good house -> vedha house
    static const std::vector<std::pair<int, int>> sun { { 3, 9 }, { 6, 12 }, { 10, 4 }, { 11, 5 } };
    static const std::vector<std::pair<int, int>> moon { { 1, 5 }, { 3, 9 }, { 6, 12 }, { 7, 2 }, { 10, 4 }, { 11, 8 } };
    static const std::vector<std::pair<int, int>> mars { { 3, 12 }, { 6, 9 }, { 11, 5 } };   // also Saturn, Rahu, Ketu
    static const std::vector<std::pair<int, int>> mercury { { 2, 5 }, { 4, 3 }, { 6, 9 }, { 8, 1 }, { 10, 8 }, { 11, 12 } };
    static const std::vector<std::pair<int, int>> jupiter { { 2, 12 }, { 5, 4 }, { 7, 3 }, { 9, 10 }, { 11, 8 } };
    static const std::vector<std::pair<int, int>> venus { { 1, 8 }, { 2, 7 }, { 3, 1 }, { 4, 10 }, { 5, 9 },
                                                          { 8, 5 }, { 9, 11 }, { 11, 6 }, { 12, 3 } };
    const std::vector<std::pair<int, int>>* t = nullptr;
    switch (b) {
    case Body::Sun: t = &sun; break;
    case Body::Moon: t = &moon; break;
    case Body::Mercury: t = &mercury; break;
    case Body::Jupiter: t = &jupiter; break;
    case Body::Venus: t = &venus; break;
    case Body::Mars: case Body::Saturn: case Body::Rahu: case Body::Ketu: t = &mars; break;
    default: return 0;
    }
    for (const auto& [good, vedha] : *t)
        if (good == house) return vedha;
    return 0;
}

bool gocharaVedhaExempt(Body a, Body by)
{
    auto pair = [&](Body x, Body y) { return (a == x && by == y) || (a == y && by == x); };
    return pair(Body::Sun, Body::Saturn) || pair(Body::Moon, Body::Mercury) || pair(Body::Rahu, Body::Ketu);
}

std::vector<GocharaVedha> gocharaVedha(const Chart& transit, int refSign)
{
    static const Body grahas[] = { Body::Sun, Body::Moon, Body::Mars, Body::Mercury, Body::Jupiter,
                                   Body::Venus, Body::Saturn, Body::Rahu, Body::Ketu };
    int house[9];
    for (int i = 0; i < 9; ++i) house[i] = countFrom(signOf(transit.siderealLon(transit.get(grahas[i]).lon)), refSign);
    std::vector<GocharaVedha> out;
    for (int i = 0; i < 9; ++i) {
        GocharaVedha v;
        v.body = grahas[i];
        v.sign = signOf(transit.siderealLon(transit.get(grahas[i]).lon));
        v.house = house[i];
        v.vedhaHouse = gocharaVedhaHouse(grahas[i], house[i]);
        v.good = v.vedhaHouse > 0;
        if (v.good)
            for (int j = 0; j < 9; ++j) {
                if (j == i || house[j] != v.vedhaHouse) continue;
                (gocharaVedhaExempt(grahas[i], grahas[j]) ? v.exempt : v.by).push_back(grahas[j]);
            }
        out.push_back(v);
    }
    return out;
}

std::vector<GocharaIngress> ketuFromRahu(const std::vector<GocharaIngress>& rahu, int refSign)
{
    std::vector<GocharaIngress> out = rahu;
    for (GocharaIngress& g : out) {
        g.body = Body::Ketu;
        g.fromSign = (g.fromSign + 6) % 12;
        g.sign = (g.sign + 6) % 12;
        g.house = countFrom(g.sign, refSign);
        g.good = gocharaGoodHouse(Body::Ketu, g.house);   // the Moorthy (same moment, same Moon) is unchanged
    }
    return out;
}

} // namespace astro
