#include "PlanetaryHours.h"

#include <cmath>

namespace astro {

namespace {

// Next rise (or set) of the Sun after jdUt; 0 if it does not happen within a day or so
// (polar day or night), with the reason in err.
double nextEvent(double jdUt, double lat, double lon, bool rise, QString& err)
{
    bool polar = false;
    const double t = sunRiseSetAfter(jdUt, lat, lon, rise, &polar, &err);
    if (t <= 0 && polar)   // the Sun stays above or below the horizon
        err = QStringLiteral("The Sun does not %1 here on this date (polar day or night).").arg(rise ? "rise" : "set");
    return t;
}

} // namespace

int PlanetaryDay::indexAt(double jdUt) const
{
    for (size_t i = 0; i < hours.size(); ++i)
        if (jdUt >= hours[i].startJd && jdUt < hours[i].endJd) return static_cast<int>(i);
    return -1;
}

QString weekdayName(int weekday)
{
    static const char* names[] = { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };
    return QString::fromLatin1(names[((weekday % 7) + 7) % 7]);
}

PlanetaryDay planetaryDay(double jdUt, double latitude, double longitude, double utcOffsetHours)
{
    PlanetaryDay d;
    QString err;
    // the last sunrise at or before jdUt: the first rise after (jdUt - 1 day), else one day earlier
    double rise = nextEvent(jdUt - 1.0, latitude, longitude, true, err);
    if (rise > 0 && rise > jdUt) rise = nextEvent(jdUt - 2.0, latitude, longitude, true, err);
    if (rise <= 0) {
        d.error = err.isEmpty() ? QStringLiteral("No sunrise found.") : err;
        return d;
    }
    // a later sunrise may still be at or before jdUt (the first search can land a day early)
    for (int guard = 0; guard < 3; ++guard) {
        const double r2 = nextEvent(rise + 0.01, latitude, longitude, true, err);
        if (r2 <= 0 || r2 > jdUt) break;
        rise = r2;
    }
    const double set = nextEvent(rise + 0.001, latitude, longitude, false, err);
    const double next = nextEvent(rise + 0.01, latitude, longitude, true, err);
    if (set <= 0 || next <= 0 || set >= next) {
        d.error = err.isEmpty() ? QStringLiteral("No sunset found between two sunrises.") : err;
        return d;
    }
    d.sunrise = rise;
    d.sunset = set;
    d.nextSunrise = next;
    // weekday of the sunrise's local date: JD 0.5 local midnight; floor(JD + 1.5) mod 7 = 0 on Sunday
    d.weekday = static_cast<int>(std::fmod(std::floor(rise + utcOffsetHours / 24.0 + 1.5), 7.0));
    static const Body dayRulers[] = { Body::Sun, Body::Moon, Body::Mars, Body::Mercury, Body::Jupiter, Body::Venus, Body::Saturn };
    static const Body chaldean[] = { Body::Saturn, Body::Jupiter, Body::Mars, Body::Sun, Body::Venus, Body::Mercury, Body::Moon };
    d.dayRuler = dayRulers[d.weekday];
    int k = 0;
    while (chaldean[k] != d.dayRuler) ++k;
    const double dayLen = (set - rise) / 12.0, nightLen = (next - set) / 12.0;
    for (int i = 0; i < 24; ++i) {
        PlanetaryHour h;
        h.day = i < 12;
        h.number = i % 12 + 1;
        h.startJd = h.day ? rise + i * dayLen : set + (i - 12) * nightLen;
        h.endJd = h.day ? rise + (i + 1) * dayLen : set + (i - 11) * nightLen;
        if (i == 23) h.endJd = next;   // no rounding gap before the next day
        h.ruler = chaldean[(k + i) % 7];
        d.hours.push_back(h);
    }
    d.ok = true;
    return d;
}

} // namespace astro
