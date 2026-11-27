#include "Progressions.h"

namespace astro {

double progressedJd(double natalJd, double targetJd)
{
    return natalJd + (targetJd - natalJd) / kTropicalYearDays;
}

Progressed progressChart(const Chart& natal, double targetJd, double latitude, double longitude, ProgMethod m)
{
    Progressed res;
    res.progJd = progressedJd(natal.jdUt, targetJd);
    Chart sec = computeChart(res.progJd, latitude, longitude, natal.settings);
    // signed: negative before birth
    res.arc = normDeg(sec.get(Body::Sun).lon - natal.get(Body::Sun).lon + 180.0) - 180.0;
    const double arcRate = sec.get(Body::Sun).speed / kTropicalYearDays;   // degrees per real day

    if (m == ProgMethod::Secondary) {
        for (BodyPos& b : sec.bodies) b.speed /= kTropicalYearDays;
        setHousesFromMc(sec, normDeg(natal.mc + res.arc), latitude);
        res.chart = sec;
    } else {
        Chart d = natal;
        for (BodyPos& b : d.bodies) {
            b.lon = normDeg(b.lon + res.arc);
            b.speed = arcRate;   // every point moves with the arc (never retrograde)
        }
        d.asc = normDeg(d.asc + res.arc);
        d.mc = normDeg(d.mc + res.arc);
        for (double& c : d.cusps) c = normDeg(c + res.arc);
        d.ayanamsa = sec.ayanamsa;
        res.chart = d;
    }
    res.chart.jdUt = res.progJd;
    return res;
}

} // namespace astro
