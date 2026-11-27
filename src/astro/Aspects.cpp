#include "Aspects.h"

#include <algorithm>
#include <cmath>

namespace astro {

const std::vector<AspectDef>& aspectDefs()
{
    static const std::vector<AspectDef> v = {
        { AspectType::Conjunction, 0,   8, "Conjunction", u"☌" },
        { AspectType::Sextile,     60,  5, "Sextile",     u"⚹" },
        { AspectType::Square,      90,  7, "Square",      u"□" },
        { AspectType::Trine,       120, 7, "Trine",       u"△" },
        { AspectType::Quincunx,    150, 3, "Quincunx",    u"⚻" },
        { AspectType::Opposition,  180, 8, "Opposition",  u"☍" },
    };
    return v;
}

QColor aspectColor(AspectType t)
{
    switch (t) {
    case AspectType::Conjunction: return QColor(200, 150, 20);
    case AspectType::Sextile:     return QColor(40, 140, 220);
    case AspectType::Trine:       return QColor(30, 160, 80);
    case AspectType::Square:      return QColor(210, 50, 50);
    case AspectType::Opposition:  return QColor(170, 30, 90);
    case AspectType::Quincunx:    return QColor(130, 130, 130);
    }
    return Qt::gray;
}

bool isOuter(Body b)
{
    return b == Body::Uranus || b == Body::Neptune || b == Body::Pluto;
}

// Smallest angular separation 0..180.
static double separation(double a, double b)
{
    double d = std::fabs(normDeg(a - b));
    return d > 180 ? 360 - d : d;
}

static bool findAspect(const BodyPos& p, const BodyPos& q, double fixedOrb, Aspect& out, double orbScale = 1.0)
{
    const double sep = separation(p.lon, q.lon);
    for (const AspectDef& def : aspectDefs()) {
        const double dev = std::fabs(sep - def.angle);
        if (dev <= (fixedOrb > 0 ? fixedOrb : def.orb * orbScale)) {
            // Applying if the deviation shrinks a moment later.
            const double dt = 0.01;
            const double sep2 = separation(p.lon + p.speed * dt, q.lon + q.speed * dt);
            out = { p.body, q.body, &def, dev, std::fabs(sep2 - def.angle) < dev };
            return true;
        }
    }
    return false;
}

static bool isNodePair(Body a, Body b)
{
    return (a == Body::Rahu && b == Body::Ketu) || (a == Body::Ketu && b == Body::Rahu);
}

std::vector<Aspect> natalAspects(const Chart& c, bool includeOuter, double orbScale, double fixedOrb)
{
    std::vector<Aspect> res;
    for (int i = 0; i < kBodyCount; ++i) {
        for (int j = i + 1; j < kBodyCount; ++j) {
            const BodyPos& p = c.bodies[i];
            const BodyPos& q = c.bodies[j];
            if (isNodePair(p.body, q.body)) continue;
            if (!includeOuter && (isOuter(p.body) || isOuter(q.body))) continue;
            Aspect a;
            if (findAspect(p, q, fixedOrb, a, orbScale))
                res.push_back(a);
        }
    }
    std::sort(res.begin(), res.end(), [](const Aspect& x, const Aspect& y) { return x.orb < y.orb; });
    return res;
}

std::vector<AngleAspect> angleAspects(const Chart& from, double ascLon, double mcLon, bool includeOuter,
                                      double orbScale, double fixedOrb)
{
    std::vector<AngleAspect> res;
    for (const BodyPos& p : from.bodies) {
        if (!includeOuter && isOuter(p.body)) continue;
        for (int k = 0; k < 2; ++k) {
            BodyPos angle = p;
            angle.lon = k == 0 ? ascLon : mcLon;
            angle.speed = 0;   // the angle is a fixed point of the chart
            Aspect a;
            if (findAspect(p, angle, fixedOrb, a, orbScale))
                res.push_back({ p.body, k == 1, a.def, a.orb, a.applying });
        }
    }
    std::sort(res.begin(), res.end(), [](const AngleAspect& x, const AngleAspect& y) { return x.orb < y.orb; });
    return res;
}

std::vector<Aspect> transitAspects(const Chart& transit, const Chart& natal, bool includeOuter, double orb)
{
    std::vector<Aspect> res;
    for (const BodyPos& t : transit.bodies) {
        if (!includeOuter && isOuter(t.body)) continue;
        for (BodyPos n : natal.bodies) {
            if (!includeOuter && isOuter(n.body)) continue;
            n.speed = 0; // the natal point is fixed
            Aspect a;
            if (findAspect(t, n, orb, a))
                res.push_back(a);
        }
    }
    std::sort(res.begin(), res.end(), [](const Aspect& x, const Aspect& y) { return x.orb < y.orb; });
    return res;
}

} // namespace astro
