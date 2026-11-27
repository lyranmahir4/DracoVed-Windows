#pragma once

#include "Ephemeris.h"

#include <QString>
#include <vector>

namespace astro {

// Planetary hours (Vedic: hora), unequal: daylight from sunrise to sunset is split into
// 12 equal hours, the night from sunset to the next sunrise into 12 more. The planetary day
// starts at sunrise and is ruled by its weekday's planet (Sunday Sun, Monday Moon, Tuesday
// Mars, Wednesday Mercury, Thursday Jupiter, Friday Venus, Saturday Saturn). Its first hour
// belongs to the day ruler; the hours then follow the Chaldean order Saturn, Jupiter, Mars,
// Sun, Venus, Mercury, Moon. Sunrise and sunset: upper limb of the Sun on the horizon, with
// standard atmospheric refraction.

struct PlanetaryHour {
    Body ruler = Body::Sun;
    double startJd = 0, endJd = 0;   // UT
    bool day = true;                 // between sunrise and sunset
    int number = 1;                  // 1..12 within the day or the night
};

struct PlanetaryDay {
    bool ok = false;
    QString error;                   // e.g. the Sun does not rise or set there on that date
    double sunrise = 0, sunset = 0, nextSunrise = 0;   // UT
    int weekday = 0;                 // of the sunrise in local time: 0 Sunday .. 6 Saturday
    Body dayRuler = Body::Sun;
    std::vector<PlanetaryHour> hours;   // 24: 12 day, 12 night
    int indexAt(double jdUt) const;     // the hour containing jdUt, -1 if none
};

// The planetary day containing jdUt (it starts at the last sunrise at or before jdUt).
// utcOffsetHours: the place's offset from UT at that time, for the weekday of the sunrise.
PlanetaryDay planetaryDay(double jdUt, double latitude, double longitude, double utcOffsetHours);

QString weekdayName(int weekday);   // "Sunday"

} // namespace astro
