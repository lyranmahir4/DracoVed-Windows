#pragma once

#include "Ephemeris.h"

#include <QString>
#include <vector>

namespace astro {

// New and full moons (exact Sun-Moon conjunction / opposition in longitude) and the
// solar / lunar eclipses that fall on them. Times are exact to about a second.

enum class Eclipse { None, SolarTotal, SolarAnnular, SolarHybrid, SolarPartial, LunarTotal, LunarPartial, LunarPenumbral };

struct Lunation {
    double jdUt = 0;      // exact syzygy
    bool full = false;    // false = new moon
    Eclipse eclipse = Eclipse::None;
    double eclipseJd = 0; // time of greatest eclipse (differs from the syzygy by minutes to hours)
};

// All lunations in [fromJd, toJd), sorted by time.
std::vector<Lunation> findLunations(double fromJd, double toJd);
// The first lunation at or after jd / the last one strictly before jd.
Lunation nextLunation(double jd);
Lunation prevLunation(double jd);

QString lunationName(const Lunation& l);   // "New Moon", "Full Moon", "Total solar eclipse", ...
QString eclipseName(Eclipse e);            // "" for None
bool isSolar(Eclipse e);

} // namespace astro
