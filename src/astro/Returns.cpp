#include "Returns.h"

#include <cmath>

namespace astro {

namespace {

// signed distance (-180, 180] of the body ahead of the target longitude
double ahead(double lon, double target) { return normDeg(lon - target + 180.0) - 180.0; }

} // namespace

Body returnBody(ReturnKind k) { return k == ReturnKind::Solar ? Body::Sun : Body::Moon; }

double returnPeriodDays(ReturnKind k) { return k == ReturnKind::Solar ? 365.2564 : 27.3216; }

double nextReturn(ReturnKind k, double target, double startJd, const Settings& s)
{
    const Body b = returnBody(k);
    // Sun and Moon never go retrograde, so the body passes the target once per period.
    // Coarse steps of ~2-7 degrees find the bracket, then Newton/bisection refines it.
    const double step = k == ReturnKind::Solar ? 2.0 : 0.4;
    const double limit = startJd + returnPeriodDays(k) * 1.2;
    double t0 = startJd;
    double d0 = ahead(bodyAt(t0, b, s).lon, target);
    if (std::fabs(d0) < 1e-9) return t0;
    for (double t1 = t0 + step; t1 <= limit + step; t1 += step) {
        const double d1 = ahead(bodyAt(t1, b, s).lon, target);
        // crossing from behind (d<0) to ahead (d>=0); the +-180 wrap is a jump, not a crossing
        if (d0 < 0 && d1 >= 0 && d1 - d0 < 90) {
            double lo = t0, hi = t1;
            double t = lo + (hi - lo) * (-d0) / (d1 - d0);   // linear first guess
            for (int i = 0; i < 40; ++i) {
                const BodyPos p = bodyAt(t, b, s);
                const double d = ahead(p.lon, target);
                if (std::fabs(d) < 1e-7) break;
                if (d < 0) lo = t; else hi = t;
                double nt = (p.speed > 1e-6) ? t - d / p.speed : (lo + hi) / 2;
                if (nt <= lo || nt >= hi) nt = (lo + hi) / 2;   // keep Newton inside the bracket
                if (std::fabs(nt - t) < 1e-8) { t = nt; break; }
                t = nt;
            }
            return t;
        }
        t0 = t1;
        d0 = d1;
    }
    return startJd + returnPeriodDays(k);   // not reached for Sun/Moon; keeps callers safe
}

double prevReturn(ReturnKind k, double target, double beforeJd, const Settings& s)
{
    const double period = returnPeriodDays(k);
    double r = nextReturn(k, target, beforeJd - period * 1.15, s);
    if (r >= beforeJd) r = nextReturn(k, target, beforeJd - period * 2.2, s);
    for (int guard = 0; guard < 4; ++guard) {
        const double n = nextReturn(k, target, r + period * 0.5, s);
        if (n >= beforeJd) break;
        r = n;
    }
    return r;
}

} // namespace astro
