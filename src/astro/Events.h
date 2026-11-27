#pragma once

#include "Ephemeris.h"

#include <vector>

namespace astro {

struct SkyEvent {
    enum Kind { Ingress, StationRetro, StationDirect };
    double jdUt;
    Body body;
    Kind kind;
    double lon;     // longitude at the event (zodiac of the settings)
    int sign;       // sign entered (Ingress) or sign of the station
    bool retro;     // moving backwards when it entered (Ingress)
};

// Sign ingresses and stations of the planets in [startJd, startJd + days), sorted by time.
// The Moon is left out (it changes sign every 2-3 days). Times are exact to about a minute.
std::vector<SkyEvent> findEvents(double startJd, double days, const Settings& s, bool includeOuter);

} // namespace astro
