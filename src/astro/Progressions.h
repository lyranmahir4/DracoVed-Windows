#pragma once

#include "Ephemeris.h"

namespace astro {

// Secondary progressions (a day for a year) and solar arc directions.
//
// Secondary: the chart for birth + (age in days / 365.24219) days, cast for the birth place.
// Its angles move by the solar arc in longitude (progressed Sun - natal Sun added to the natal
// MC; Ascendant and cusps follow from that MC at the birth latitude).
// Solar arc: every natal point moved forward by that same arc.

enum class ProgMethod { Secondary, SolarArc };

constexpr double kTropicalYearDays = 365.24219;

// Moment whose chart gives the secondary progressions for targetJd.
double progressedJd(double natalJd, double targetJd);

struct Progressed {
    Chart chart;     // the progressed / directed chart (bodies, angles, cusps)
    double arc = 0;  // solar arc in degrees (progressed Sun - natal Sun)
    double progJd = 0;
};

// Positions are in the natal chart's zodiac. Speeds are degrees per real day (so aspects
// to the natal chart are applying / separating in real time).
Progressed progressChart(const Chart& natal, double targetJd, double latitude, double longitude, ProgMethod m);

} // namespace astro
