#include "Lunations.h"

#include <algorithm>
#include <cmath>

extern "C" {
#include "swephexp.h"
}

namespace astro {

namespace {

constexpr double kSynodic = 29.530589;

// Moon - Sun elongation, 0..360 (zodiac independent)
double elong(double jd)
{
    return normDeg(tropicalLonAt(jd, Body::Moon, false) - tropicalLonAt(jd, Body::Sun, false));
}

// signed distance (-180, 180] of the elongation past the target (0 = new, 180 = full)
double past(double e, double target) { return normDeg(e - target + 180.0) - 180.0; }

// exact moment in [lo, hi] where the elongation reaches target (past() goes from < 0 to >= 0)
double refine(double lo, double hi, double target)
{
    double dlo = past(elong(lo), target), dhi = past(elong(hi), target);
    for (int i = 0; i < 60 && hi - lo > 1e-6; ++i) {
        // secant inside the bracket, bisection as a fallback
        double t = lo + (hi - lo) * (-dlo) / (dhi - dlo);
        if (!(t > lo && t < hi)) t = (lo + hi) / 2;
        const double d = past(elong(t), target);
        if (d < 0) { lo = t; dlo = d; } else { hi = t; dhi = d; }
        if (std::fabs(d) < 1e-7) return t;
    }
    return (lo + hi) / 2;
}

Eclipse solarType(int f)
{
    if (f & SE_ECL_ANNULAR_TOTAL) return Eclipse::SolarHybrid;
    if (f & SE_ECL_TOTAL) return Eclipse::SolarTotal;
    if (f & SE_ECL_ANNULAR) return Eclipse::SolarAnnular;
    return Eclipse::SolarPartial;
}

Eclipse lunarType(int f)
{
    if (f & SE_ECL_TOTAL) return Eclipse::LunarTotal;
    if (f & SE_ECL_PARTIAL) return Eclipse::LunarPartial;
    return Eclipse::LunarPenumbral;
}

} // namespace

std::vector<Lunation> findLunations(double fromJd, double toJd)
{
    std::vector<Lunation> res;
    if (toJd <= fromJd) return res;
    // The elongation grows 11-15 degrees a day, so a 1-day step brackets each syzygy once.
    const double step = 1.0;
    double t0 = fromJd;
    double e0 = elong(t0);
    while (t0 < toJd) {
        const double t1 = t0 + step;
        const double e1 = elong(t1);
        for (const double target : { 0.0, 180.0 }) {
            const double d0 = past(e0, target), d1 = past(e1, target);
            if (d0 < 0 && d1 >= 0 && d1 - d0 < 90) {
                const double t = refine(t0, t1, target);
                if (t >= fromJd && t < toJd) res.push_back({ t, target > 0, Eclipse::None, 0 });
            }
        }
        t0 = t1;
        e0 = e1;
    }
    std::sort(res.begin(), res.end(), [](const Lunation& a, const Lunation& b) { return a.jdUt < b.jdUt; });

    // eclipses in the range, matched to their lunation (greatest eclipse is within hours of it)
    for (const bool solar : { true, false }) {
        double t = fromJd - 1.0;
        for (int guard = 0; guard < 2000; ++t, ++guard) {
            double maxJd = 0;
            const int f = eclipseWhen(t, solar, maxJd);
            if (f <= 0 || maxJd >= toJd + 1.0) break;
            for (Lunation& l : res)
                if (l.full != solar && std::fabs(l.jdUt - maxJd) < 1.0) {
                    l.eclipse = solar ? solarType(f) : lunarType(f);
                    l.eclipseJd = maxJd;
                }
            t = maxJd + 20.0;   // the next one is at least a lunation away
        }
    }
    return res;
}

Lunation nextLunation(double jd)
{
    for (double span = kSynodic * 0.6;; span *= 2) {
        const auto v = findLunations(jd, jd + span);
        if (!v.empty()) return v.front();
    }
}

Lunation prevLunation(double jd)
{
    for (double span = kSynodic * 0.6;; span *= 2) {
        const auto v = findLunations(jd - span, jd - 1e-6);
        if (!v.empty()) return v.back();
    }
}

bool isSolar(Eclipse e) { return e >= Eclipse::SolarTotal && e <= Eclipse::SolarPartial; }

QString eclipseName(Eclipse e)
{
    switch (e) {
    case Eclipse::SolarTotal: return QStringLiteral("Total solar eclipse");
    case Eclipse::SolarAnnular: return QStringLiteral("Annular solar eclipse");
    case Eclipse::SolarHybrid: return QStringLiteral("Hybrid solar eclipse");
    case Eclipse::SolarPartial: return QStringLiteral("Partial solar eclipse");
    case Eclipse::LunarTotal: return QStringLiteral("Total lunar eclipse");
    case Eclipse::LunarPartial: return QStringLiteral("Partial lunar eclipse");
    case Eclipse::LunarPenumbral: return QStringLiteral("Penumbral lunar eclipse");
    default: return {};
    }
}

QString lunationName(const Lunation& l)
{
    if (l.eclipse != Eclipse::None) return eclipseName(l.eclipse);
    return l.full ? QStringLiteral("Full Moon") : QStringLiteral("New Moon");
}

} // namespace astro
