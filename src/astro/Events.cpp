#include "Events.h"

#include "Aspects.h"

#include <algorithm>
#include <cmath>

namespace astro {

namespace {

int signOf(double lon) { return static_cast<int>(normDeg(lon) / 30.0) % 12; }

// Narrow [a, b] down to ~1 minute around the point where pred() changes value.
template <typename Pred>
double bisect(double a, double b, Pred pred)
{
    const bool pa = pred(a);
    for (int i = 0; i < 40 && b - a > 1.0 / 1440.0; ++i) {
        double m = (a + b) / 2;
        if (pred(m) == pa) a = m;
        else b = m;
    }
    return (a + b) / 2;
}

} // namespace

std::vector<SkyEvent> findEvents(double startJd, double days, const Settings& s, bool includeOuter)
{
    std::vector<SkyEvent> out;
    for (int bi = 0; bi < kBodyCount; ++bi) {
        const Body b = static_cast<Body>(bi);
        if (b == Body::Moon || (!includeOuter && isOuter(b))) continue;
        if (b == Body::Ketu) continue;   // always opposite Rahu: its ingresses mirror Rahu's
        const bool node = b == Body::Rahu;
        // Mercury can change sign twice within a few days around a station; 0.5 days is safe for all.
        const double step = 0.5;
        BodyPos prev = bodyAt(startJd, b, s);
        for (double t = startJd + step; t <= startJd + days + 1e-9; t += step) {
            const BodyPos cur = bodyAt(t, b, s);
            if (signOf(cur.lon) != signOf(prev.lon)) {
                const int from = signOf(prev.lon);
                double jd = bisect(t - step, t, [&](double x) { return signOf(bodyAt(x, b, s).lon) == from; });
                BodyPos at = bodyAt(jd + 1.0 / 1440.0, b, s);
                out.push_back({ jd, b, SkyEvent::Ingress, at.lon, signOf(at.lon), at.speed < 0 });
            }
            // stations (the mean node never stations; the true node wobbles, so nodes are skipped)
            if (!node && (cur.speed < 0) != (prev.speed < 0)) {
                const bool toRetro = cur.speed < 0;
                double jd = bisect(t - step, t, [&](double x) { return bodyAt(x, b, s).speed < 0; });
                BodyPos at = bodyAt(jd, b, s);
                out.push_back({ jd, b, toRetro ? SkyEvent::StationRetro : SkyEvent::StationDirect, at.lon, signOf(at.lon), false });
            }
            prev = cur;
        }
    }
    std::sort(out.begin(), out.end(), [](const SkyEvent& a, const SkyEvent& b) { return a.jdUt < b.jdUt; });
    return out;
}

} // namespace astro
