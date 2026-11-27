#pragma once

#include "Ephemeris.h"

#include <vector>

namespace astro {

// Firdaria (firdar periods) after Abu Ma'shar: a fixed 75-year cycle of time lords counted
// from birth, repeating after 75 years.
//   Day birth:   Sun 10, Venus 8, Mercury 13, Moon 9, Saturn 11, Jupiter 12, Mars 7,
//                North Node 3, South Node 2.
//   Night birth: Moon 9, Saturn 11, Jupiter 12, Mars 7, North Node 3, South Node 2,
//                Sun 10, Venus 8, Mercury 13 (the nodes follow Mars, as Abu Ma'shar has it).
// Each planetary firdar is split into 7 equal sub-periods: the first is ruled by the firdar's
// lord, the rest follow in Chaldean order (Sun, Venus, Mercury, Moon, Saturn, Jupiter, Mars,
// cyclically). The nodal firdars have no sub-periods. Years are tropical years.

constexpr double kFirdarYearDays = 365.24219;

struct FirdarSub {
    Body lord = Body::Sun;
    double startJd = 0, endJd = 0;
};

struct Firdar {
    Body lord = Body::Sun;          // Rahu = North Node, Ketu = South Node
    double years = 0;
    double startJd = 0, endJd = 0;
    int cycle = 0;                  // 0 = first 75 years, 1 = the repeat from age 75
    std::vector<FirdarSub> subs;    // 7, or none for the nodes
};

// Periods from birth until at least untilAgeYears (whole firdars).
std::vector<Firdar> firdaria(double birthJdUt, bool dayChart, double untilAgeYears = 100.0);

// Index of the firdar containing jd, or -1; sub index likewise (-1 for the nodes).
int firdarAt(const std::vector<Firdar>& f, double jd);
int firdarSubAt(const Firdar& f, double jd);

} // namespace astro
