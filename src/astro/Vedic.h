#pragma once

#include "Ephemeris.h"

#include <QString>
#include <vector>

namespace astro {

struct NakshatraInfo {
    int index;          // 0..26
    int pada;           // 1..4
    Body lord;          // Vimshottari lord
    double fraction;    // fraction of the nakshatra already traversed, 0..1
};

NakshatraInfo nakshatraOf(double siderealLon);
QString nakshatraName(int index);
// Classical (seven-planet) ruler of a sign, 0 = Aries.
Body signLord(int sign);
QString nakshatraShort(int index);   // 4-letter form: Ashw, Bhar, ... PBha, UBha, Reva

// D9 sign (0 = Aries) of a sidereal longitude.
int navamsaSign(double siderealLon);

// Sign (0 = Aries) of a sidereal longitude in divisional chart D<division>
// (Parashari rules). Supported: 1, 3, 7, 9, 10, 12; anything else returns the D1 sign.
int vargaSign(double siderealLon, int division);

enum class Dignity { None, Exalted, Moolatrikona, Own, Debilitated };
// Classical dignity of a planet at a sidereal longitude (Rahu/Ketu: exalted in Taurus/Scorpio).
Dignity dignityOf(Body b, double siderealLon);
// Sign-level dignity (exalted / own / debilitated; no moolatrikona) - used for divisional charts.
Dignity signDignity(Body b, int sign);
QString dignityShort(Dignity d);   // "Ex", "MT", "Own", "Deb", ""
QString dignityName(Dignity d);    // "Exalted", ...

// Graha drishti: houses aspected, counted from the planet's own house (1 = itself).
// Every planet aspects the 7th; Mars also 4th and 8th, Jupiter 5th and 9th, Saturn 3rd and 10th.
// Rahu and Ketu are given no aspects (traditions differ).
std::vector<int> drishtiOffsets(Body b);

struct DashaPeriod {
    Body lord;
    double startJd;
    double endJd;
    std::vector<DashaPeriod> sub;   // antardashas (one level)
};

// Vimshottari mahadashas (with antardashas) starting from the dasha running at birth.
// Covers one full 120-year cycle.
std::vector<DashaPeriod> vimshottari(double birthJdUt, double moonSiderealLon);

double vimshottariYears(Body lord);

// The nine sub-periods of any Vimshottari period (antardashas of a mahadasha,
// pratyantardashas of an antardasha, ...), starting with the period's own lord.
std::vector<DashaPeriod> vimshottariSub(const DashaPeriod& parent);

// Tara bala: the nakshatra counted from the Janma (natal Moon) nakshatra, in rounds of nine:
// 1 Janma, 2 Sampat, 3 Vipat, 4 Kshema, 5 Pratyak, 6 Sadhana, 7 Naidhana, 8 Mitra, 9 Parama Mitra.
int taraOf(int janmaNakshatra, int nakshatra);   // 1..9
QString taraName(int tara);                      // "Sampat"
int taraQuality(int tara);                       // +1 good (2, 4, 6, 8, 9), -1 bad (3, 5, 7), 0 Janma

// Index of the period containing jd, or -1.
int periodAt(const std::vector<DashaPeriod>& periods, double jd);

} // namespace astro
