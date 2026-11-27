#pragma once

#include "Ephemeris.h"

namespace astro {

// Planetary returns: the moments a body comes back to a given longitude (its natal position).
// Longitudes are in the zodiac of the settings, so a sidereal (Vedic / Tajika varshaphal)
// return differs from the tropical one by the ayanamsa drift (about 20 minutes per year).
// Times are exact to well under a second.

enum class ReturnKind { Solar, Lunar };

Body returnBody(ReturnKind k);
double returnPeriodDays(ReturnKind k);   // mean period: 365.256 (Sun), 27.322 (Moon)

// First moment at or after startJd when the body reaches targetLon.
double nextReturn(ReturnKind k, double targetLon, double startJd, const Settings& s);
// Last moment strictly before beforeJd when the body reached targetLon.
double prevReturn(ReturnKind k, double targetLon, double beforeJd, const Settings& s);

} // namespace astro
