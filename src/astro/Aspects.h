#pragma once

#include "Ephemeris.h"

#include <QColor>
#include <QString>
#include <vector>

namespace astro {

enum class AspectType { Conjunction, Sextile, Square, Trine, Quincunx, Opposition };

struct AspectDef {
    AspectType type;
    double angle;
    double orb;        // natal orb, degrees
    const char* name;
    const char16_t* glyph;
};
const std::vector<AspectDef>& aspectDefs();

struct Aspect {
    Body a;            // first body (natal body for natal aspects, transiting body for transits)
    Body b;            // second body (natal)
    const AspectDef* def;
    double orb;        // |deviation from exact|, degrees
    bool applying;
};

QColor aspectColor(AspectType t);

// Aspects between bodies within one chart. Rahu/Ketu are always opposite, so that pair is skipped.
// orbScale multiplies every default orb (1 = conjunction/opposition 8°, square/trine 7°, sextile 5°, quincunx 3°).
// fixedOrb > 0: one orb for every aspect instead (transit-to-transit aspects use the transit orb).
std::vector<Aspect> natalAspects(const Chart& c, bool includeOuter, double orbScale = 1.0, double fixedOrb = 0.0);

// Aspects from transiting bodies to natal bodies, all using the same (tight) orb in degrees.
std::vector<Aspect> transitAspects(const Chart& transit, const Chart& natal, bool includeOuter, double orb);

// Aspects from the bodies of a chart to the Ascendant and Midheaven (fixed points).
// An opposition to the AC is a conjunction to the DC, one to the MC a conjunction to the IC.
struct AngleAspect {
    Body body;
    bool mc;           // false = Ascendant, true = Midheaven
    const AspectDef* def;
    double orb;
    bool applying;
};
// fixedOrb > 0: one orb for every aspect (transits); else the default orbs times orbScale.
std::vector<AngleAspect> angleAspects(const Chart& from, double ascLon, double mcLon, bool includeOuter,
                                      double orbScale, double fixedOrb = 0.0);

bool isOuter(Body b);

} // namespace astro
