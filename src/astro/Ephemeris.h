#pragma once

#include <QString>
#include <vector>

namespace astro {

enum class Zodiac { Tropical, Sidereal };

enum class Body {
    Sun, Moon, Mercury, Venus, Mars, Jupiter, Saturn,
    Uranus, Neptune, Pluto, Rahu, Ketu
};
constexpr int kBodyCount = 12;

struct Settings {
    Zodiac zodiac = Zodiac::Tropical;
    int ayanamsa = 1;          // Swiss Ephemeris SE_SIDM_* id (1 = Lahiri)
    char houseSystem = 'P';    // 'P' Placidus, 'K' Koch, 'E' Equal, 'W' Whole sign, 'O' Porphyry, 'R' Regiomontanus, 'C' Campanus
    bool trueNode = false;
};

struct BodyPos {
    Body body;
    double lon = 0;       // ecliptic longitude in the chosen zodiac, 0..360
    double lat = 0;
    double speed = 0;     // deg/day
    bool retro() const { return speed < 0; }
};

struct Chart {
    double jdUt = 0;
    double ayanamsa = 0;          // value used (also computed in tropical mode, for Vedic extras)
    Settings settings;
    std::vector<BodyPos> bodies;  // indexed by Body
    double cusps[12] = {};        // house cusps 1..12 (index 0..11)
    double asc = 0;
    double mc = 0;

    const BodyPos& get(Body b) const { return bodies[static_cast<int>(b)]; }
    int houseOf(double lon) const;            // 1..12
    double siderealLon(double lon) const;     // longitude converted to sidereal (Vedic extras)
};

// Julian day (UT) from a local civil date/time and UTC offset in hours.
double julianDayUt(int year, int month, int day, double localHours, double utcOffsetHours);

// Inverse: Julian day (UT) -> calendar date/time (UT).
void revJulian(double jd, int& year, int& month, int& day, double& hours);

Chart computeChart(double jdUt, double latitude, double longitude, const Settings& s);

// One body only (no houses) - cheap enough for searching events over long time spans.
BodyPos bodyAt(double jdUt, Body b, const Settings& s);

// Ayanamsa value (degrees) of a Swiss Ephemeris SE_SIDM_* id at a moment. Star-based ones
// (True Chitra etc.) are slow; long searches should sample it sparsely and interpolate.
double ayanamsaAt(double jdUt, int ayanamsaId);
// Tropical longitude only (no speed, about three times cheaper than bodyAt), for long searches.
double tropicalLonAt(double jdUt, Body b, bool trueNode);

// Replace the Ascendant, MC and cusps of c with those of the given Midheaven (in c's zodiac)
// at the latitude (progressed / directed angles). Uses c.jdUt for the obliquity.
void setHousesFromMc(Chart& c, double mcLon, double latitude);
// Greatest eclipse of the next solar / lunar eclipse at or after startJd (anywhere on Earth).
// Returns the Swiss Ephemeris SE_ECL_* type flags, or 0 on error.
int eclipseWhen(double startJd, bool solar, double& maxJd);
// Next sunrise (rise = true) or sunset after jdUt at the place: upper limb, standard refraction.
// Returns the moment (UT), or 0 with *circumpolar set when the Sun does not rise / set within
// about a day (polar day or night), or 0 with an error message.
double sunRiseSetAfter(double jdUt, double latitude, double longitude, bool rise, bool* circumpolar, QString* error);

QString bodyName(Body b);
QString bodyGlyph(Body b);
QString bodyShort(Body b);     // Su, Mo, ... (Vedic abbreviations)

struct AyanamsaOption { int id; const char* name; };
const std::vector<AyanamsaOption>& ayanamsaOptions();

struct HouseSystemOption { char code; const char* name; };
const std::vector<HouseSystemOption>& houseSystemOptions();

double normDeg(double d);

} // namespace astro
