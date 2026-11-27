#include "Ephemeris.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#include <cmath>
#include <mutex>

extern "C" {
#include "swephexp.h"
}

namespace astro {

double normDeg(double d)
{
    d = std::fmod(d, 360.0);
    return d < 0 ? d + 360.0 : d;
}

double julianDayUt(int year, int month, int day, double localHours, double utcOffsetHours)
{
    // swe_julday handles fractional hours outside 0..24 correctly.
    return swe_julday(year, month, day, localHours - utcOffsetHours, SE_GREG_CAL);
}

void revJulian(double jd, int& year, int& month, int& day, double& hours)
{
    swe_revjul(jd, SE_GREG_CAL, &year, &month, &day, &hours);
}

int Chart::houseOf(double lon) const
{
    for (int i = 0; i < 12; ++i) {
        double start = cusps[i];
        double end = cusps[(i + 1) % 12];
        double span = normDeg(end - start);
        if (normDeg(lon - start) < span)
            return i + 1;
    }
    return 1;
}

double Chart::siderealLon(double lon) const
{
    return settings.zodiac == Zodiac::Sidereal ? lon : normDeg(lon - ayanamsa);
}

static std::mutex g_sweMutex; // Swiss Ephemeris keeps global state

Chart computeChart(double jdUt, double latitude, double longitude, const Settings& s)
{
    std::lock_guard<std::mutex> lock(g_sweMutex);

    Chart c;
    c.jdUt = jdUt;
    c.settings = s;

    swe_set_sid_mode(s.ayanamsa, 0, 0);
    c.ayanamsa = swe_get_ayanamsa_ut(jdUt);
    const bool sid = s.zodiac == Zodiac::Sidereal;
    const double shift = sid ? c.ayanamsa : 0.0;

    // Moshier ephemeris: built in, no data files, accurate to well under an arc-second
    // for planets in historic/modern times - more than enough for astrology.
    const int32 flags = SEFLG_MOSEPH | SEFLG_SPEED;

    static const int ids[] = {
        SE_SUN, SE_MOON, SE_MERCURY, SE_VENUS, SE_MARS, SE_JUPITER,
        SE_SATURN, SE_URANUS, SE_NEPTUNE, SE_PLUTO
    };

    c.bodies.resize(kBodyCount);
    char err[AS_MAXCH];
    double xx[6];
    for (int i = 0; i < 10; ++i) {
        swe_calc_ut(jdUt, ids[i], flags, xx, err);
        c.bodies[i] = { static_cast<Body>(i), normDeg(xx[0] - shift), xx[1], xx[3] };
    }
    swe_calc_ut(jdUt, s.trueNode ? SE_TRUE_NODE : SE_MEAN_NODE, flags, xx, err);
    c.bodies[10] = { Body::Rahu, normDeg(xx[0] - shift), 0, xx[3] };
    c.bodies[11] = { Body::Ketu, normDeg(xx[0] + 180.0 - shift), 0, xx[3] };

    // Houses are computed tropically; sidereal cusps are the same points shifted by
    // the ayanamsa. Whole-sign houses are derived from the (zodiac-specific) Ascendant.
    double cusps[13], ascmc[10];
    char hsys = s.houseSystem == 'W' ? 'P' : s.houseSystem;
    if (swe_houses(jdUt, latitude, longitude, hsys, cusps, ascmc) < 0) {
        // Placidus/Koch fail near the poles - fall back to Porphyry.
        swe_houses(jdUt, latitude, longitude, 'O', cusps, ascmc);
    }
    c.asc = normDeg(ascmc[0] - shift);
    c.mc = normDeg(ascmc[1] - shift);
    if (s.houseSystem == 'W') {
        double first = std::floor(c.asc / 30.0) * 30.0;
        for (int i = 0; i < 12; ++i)
            c.cusps[i] = normDeg(first + 30.0 * i);
    } else {
        for (int i = 0; i < 12; ++i)
            c.cusps[i] = normDeg(cusps[i + 1] - shift);
    }
    return c;
}

BodyPos bodyAt(double jdUt, Body b, const Settings& s)
{
    std::lock_guard<std::mutex> lock(g_sweMutex);
    static const int ids[] = {
        SE_SUN, SE_MOON, SE_MERCURY, SE_VENUS, SE_MARS, SE_JUPITER,
        SE_SATURN, SE_URANUS, SE_NEPTUNE, SE_PLUTO
    };
    double shift = 0;
    if (s.zodiac == Zodiac::Sidereal) {
        swe_set_sid_mode(s.ayanamsa, 0, 0);
        shift = swe_get_ayanamsa_ut(jdUt);
    }
    char err[AS_MAXCH];
    double xx[6];
    const int i = static_cast<int>(b);
    const int id = i < 10 ? ids[i] : (s.trueNode ? SE_TRUE_NODE : SE_MEAN_NODE);
    swe_calc_ut(jdUt, id, SEFLG_MOSEPH | SEFLG_SPEED, xx, err);
    double lon = xx[0] + (b == Body::Ketu ? 180.0 : 0.0) - shift;
    return { b, normDeg(lon), i < 10 ? xx[1] : 0.0, xx[3] };
}

void setHousesFromMc(Chart& c, double mcLon, double latitude)
{
    std::lock_guard<std::mutex> lock(g_sweMutex);
    const bool sid = c.settings.zodiac == Zodiac::Sidereal;
    const double shift = sid ? c.ayanamsa : 0.0;
    char err[AS_MAXCH];
    double xx[6];
    swe_calc_ut(c.jdUt, SE_ECL_NUT, SEFLG_MOSEPH, xx, err);
    const double eps = xx[0] * M_PI / 180.0;
    const double mc = normDeg(mcLon + shift) * M_PI / 180.0;
    // right ascension of the MC = ARMC
    const double armc = normDeg(std::atan2(std::sin(mc) * std::cos(eps), std::cos(mc)) * 180.0 / M_PI);
    double cusps[13], ascmc[10];
    const char hsys = c.settings.houseSystem == 'W' ? 'P' : c.settings.houseSystem;
    if (swe_houses_armc(armc, latitude, xx[0], hsys, cusps, ascmc) < 0)
        swe_houses_armc(armc, latitude, xx[0], 'O', cusps, ascmc);
    c.asc = normDeg(ascmc[0] - shift);
    c.mc = normDeg(ascmc[1] - shift);
    if (c.settings.houseSystem == 'W') {
        const double first = std::floor(c.asc / 30.0) * 30.0;
        for (int i = 0; i < 12; ++i) c.cusps[i] = normDeg(first + 30.0 * i);
    } else {
        for (int i = 0; i < 12; ++i) c.cusps[i] = normDeg(cusps[i + 1] - shift);
    }
}

int eclipseWhen(double startJd, bool solar, double& maxJd)
{
    std::lock_guard<std::mutex> lock(g_sweMutex);
    char err[AS_MAXCH];
    double tret[10] = {};
    const int32 f = solar ? swe_sol_eclipse_when_glob(startJd, SEFLG_MOSEPH, 0, tret, 0, err)
                          : swe_lun_eclipse_when(startJd, SEFLG_MOSEPH, 0, tret, 0, err);
    maxJd = tret[0];
    return f < 0 ? 0 : f;
}

double sunRiseSetAfter(double jdUt, double latitude, double longitude, bool rise, bool* circumpolar, QString* error)
{
    std::lock_guard<std::mutex> lock(g_sweMutex);
    double geopos[3] = { longitude, latitude, 0.0 };
    double tret = 0;
    char err[AS_MAXCH] = { 0 };
    const int32 r = swe_rise_trans(jdUt, SE_SUN, nullptr, SEFLG_MOSEPH, rise ? SE_CALC_RISE : SE_CALC_SET,
                                   geopos, 0.0, 0.0, &tret, err);
    if (circumpolar) *circumpolar = r == -2;
    if (r < 0) {
        if (error) *error = QString::fromLatin1(err);
        return 0;
    }
    return tret;
}

double ayanamsaAt(double jdUt, int ayanamsaId)
{
    std::lock_guard<std::mutex> lock(g_sweMutex);
    swe_set_sid_mode(ayanamsaId, 0, 0);
    return swe_get_ayanamsa_ut(jdUt);
}

double tropicalLonAt(double jdUt, Body b, bool trueNode)
{
    std::lock_guard<std::mutex> lock(g_sweMutex);
    static const int ids[] = {
        SE_SUN, SE_MOON, SE_MERCURY, SE_VENUS, SE_MARS, SE_JUPITER,
        SE_SATURN, SE_URANUS, SE_NEPTUNE, SE_PLUTO
    };
    char err[AS_MAXCH];
    double xx[6];
    const int i = static_cast<int>(b);
    const int id = i < 10 ? ids[i] : (trueNode ? SE_TRUE_NODE : SE_MEAN_NODE);
    swe_calc_ut(jdUt, id, SEFLG_MOSEPH, xx, err);
    return normDeg(xx[0] + (b == Body::Ketu ? 180.0 : 0.0));
}

QString bodyName(Body b)
{
    static const char* n[] = { "Sun", "Moon", "Mercury", "Venus", "Mars", "Jupiter",
                               "Saturn", "Uranus", "Neptune", "Pluto", "Rahu (N.Node)", "Ketu (S.Node)" };
    return n[static_cast<int>(b)];
}

QString bodyGlyph(Body b)
{
    static const char16_t* g[] = { u"☉", u"☽", u"☿", u"♀", u"♂", u"♃",
                                   u"♄", u"♅", u"♆", u"♇", u"☊", u"☋" };
    return QString::fromUtf16(g[static_cast<int>(b)]);
}

QString bodyShort(Body b)
{
    static const char* n[] = { "Su", "Mo", "Me", "Ve", "Ma", "Ju", "Sa", "Ur", "Ne", "Pl", "Ra", "Ke" };
    return n[static_cast<int>(b)];
}

const std::vector<AyanamsaOption>& ayanamsaOptions()
{
    static const std::vector<AyanamsaOption> v = {
        { SE_SIDM_LAHIRI, "Lahiri" },
        { SE_SIDM_KRISHNAMURTI, "Krishnamurti (KP)" },
        { SE_SIDM_RAMAN, "B.V. Raman" },
        { SE_SIDM_YUKTESHWAR, "Sri Yukteshwar" },
        { SE_SIDM_TRUE_CITRA, "True Chitra" },
        { SE_SIDM_FAGAN_BRADLEY, "Fagan/Bradley (Western sidereal)" },
    };
    return v;
}

const std::vector<HouseSystemOption>& houseSystemOptions()
{
    static const std::vector<HouseSystemOption> v = {
        { 'P', "Placidus" }, { 'K', "Koch" }, { 'W', "Whole Sign" }, { 'E', "Equal" },
        { 'O', "Porphyry" }, { 'R', "Regiomontanus" }, { 'C', "Campanus" },
    };
    return v;
}

} // namespace astro
