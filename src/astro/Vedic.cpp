#include "Vedic.h"

#include <algorithm>
#include <cmath>

namespace astro {

static constexpr double kNakSpan = 360.0 / 27.0;     // 13°20'
static constexpr double kYearDays = 365.25;

static const Body kDashaOrder[9] = {
    Body::Ketu, Body::Venus, Body::Sun, Body::Moon, Body::Mars,
    Body::Rahu, Body::Jupiter, Body::Saturn, Body::Mercury
};

double vimshottariYears(Body lord)
{
    switch (lord) {
    case Body::Ketu: return 7;
    case Body::Venus: return 20;
    case Body::Sun: return 6;
    case Body::Moon: return 10;
    case Body::Mars: return 7;
    case Body::Rahu: return 18;
    case Body::Jupiter: return 16;
    case Body::Saturn: return 19;
    case Body::Mercury: return 17;
    default: return 0;
    }
}

static int orderIndex(Body b)
{
    for (int i = 0; i < 9; ++i)
        if (kDashaOrder[i] == b) return i;
    return 0;
}

NakshatraInfo nakshatraOf(double sidLon)
{
    sidLon = normDeg(sidLon);
    int idx = static_cast<int>(sidLon / kNakSpan);
    if (idx > 26) idx = 26;
    double within = sidLon - idx * kNakSpan;
    NakshatraInfo n;
    n.index = idx;
    n.pada = std::min(4, static_cast<int>(within / (kNakSpan / 4.0)) + 1);
    n.lord = kDashaOrder[idx % 9];
    n.fraction = within / kNakSpan;
    return n;
}

QString nakshatraName(int i)
{
    static const char* n[] = {
        "Ashwini", "Bharani", "Krittika", "Rohini", "Mrigashira", "Ardra", "Punarvasu",
        "Pushya", "Ashlesha", "Magha", "Purva Phalguni", "Uttara Phalguni", "Hasta",
        "Chitra", "Swati", "Vishakha", "Anuradha", "Jyeshtha", "Mula", "Purva Ashadha",
        "Uttara Ashadha", "Shravana", "Dhanishta", "Shatabhisha", "Purva Bhadrapada",
        "Uttara Bhadrapada", "Revati"
    };
    return n[((i % 27) + 27) % 27];
}

Body signLord(int sign)
{
    static const Body lords[12] = { Body::Mars, Body::Venus, Body::Mercury, Body::Moon, Body::Sun, Body::Mercury,
                                    Body::Venus, Body::Mars, Body::Jupiter, Body::Saturn, Body::Saturn, Body::Jupiter };
    return lords[((sign % 12) + 12) % 12];
}

QString nakshatraShort(int i)
{
    static const char* n[] = {
        "Ashw", "Bhar", "Krit", "Rohi", "Mrig", "Ardr", "Puna", "Push", "Ashl",
        "Magh", "PPha", "UPha", "Hast", "Chit", "Swat", "Vish", "Anur", "Jyes",
        "Mula", "PAsh", "UAsh", "Shra", "Dhan", "Shat", "PBha", "UBha", "Reva"
    };
    return n[((i % 27) + 27) % 27];
}

std::vector<DashaPeriod> vimshottariSub(const DashaPeriod& parent)
{
    std::vector<DashaPeriod> out;
    const double span = parent.endJd - parent.startJd;
    const int li = orderIndex(parent.lord);
    double jd = parent.startJd;
    for (int s = 0; s < 9; ++s) {
        Body sub = kDashaOrder[(li + s) % 9];
        double len = span * vimshottariYears(sub) / 120.0;
        out.push_back({ sub, jd, jd + len, {} });
        jd += len;
    }
    return out;
}

int periodAt(const std::vector<DashaPeriod>& periods, double jd)
{
    for (size_t i = 0; i < periods.size(); ++i)
        if (jd >= periods[i].startJd && jd < periods[i].endJd)
            return static_cast<int>(i);
    return -1;
}

int navamsaSign(double sidLon)
{
    // Each 3°20' segment of the zodiac maps to the next sign, starting from Aries.
    // This reproduces the classical movable/fixed/dual starting-sign rule.
    int n = static_cast<int>(std::floor(normDeg(sidLon) * 9.0 / 30.0));
    return n % 12;
}

int vargaSign(double sidLon, int division)
{
    sidLon = normDeg(sidLon);
    const int sign = static_cast<int>(sidLon / 30.0);
    const double deg = sidLon - sign * 30.0;
    const bool odd = sign % 2 == 0;   // Aries (index 0) is an odd sign
    auto part = [&](double span) { return std::min(division - 1, static_cast<int>(deg / span)); };
    switch (division) {
    case 3:  return (sign + 4 * part(10.0)) % 12;                       // 1st, 5th, 9th from the sign
    case 7:  return ((odd ? sign : sign + 6) + part(30.0 / 7)) % 12;     // odd: from itself, even: from the 7th
    case 9:  return navamsaSign(sidLon);
    case 10: return ((odd ? sign : sign + 8) + part(3.0)) % 12;         // odd: from itself, even: from the 9th
    case 12: return (sign + part(2.5)) % 12;                            // from the sign itself
    default: return sign;
    }
}

Dignity dignityOf(Body b, double sidLon)
{
    sidLon = normDeg(sidLon);
    const int sign = static_cast<int>(sidLon / 30.0);
    const double deg = sidLon - sign * 30.0;
    struct D { int exalt; int mt; double mtFrom, mtTo; };
    // exaltation sign, moolatrikona sign and degree range (debilitation = opposite of exaltation)
    static const D table[] = {
        { 0, 4, 0, 20 },    // Sun: Aries, Leo 0-20
        { 1, 1, 3, 30 },    // Moon: Taurus, Taurus 3-30
        { 5, 5, 15, 20 },   // Mercury: Virgo, Virgo 15-20
        { 11, 6, 0, 15 },   // Venus: Pisces, Libra 0-15
        { 9, 0, 0, 12 },    // Mars: Capricorn, Aries 0-12
        { 3, 8, 0, 10 },    // Jupiter: Cancer, Sagittarius 0-10
        { 6, 10, 0, 20 },   // Saturn: Libra, Aquarius 0-20
    };
    const int i = static_cast<int>(b);
    if (b == Body::Rahu) return sign == 1 ? Dignity::Exalted : sign == 7 ? Dignity::Debilitated : Dignity::None;
    if (b == Body::Ketu) return sign == 7 ? Dignity::Exalted : sign == 1 ? Dignity::Debilitated : Dignity::None;
    if (i > 6) return Dignity::None;
    const D& d = table[i];
    // Moon (Taurus) and Mercury (Virgo) share exaltation and moolatrikona sign: exalted only before the MT range
    if (sign == d.exalt && !(sign == d.mt && deg >= d.mtFrom)) return Dignity::Exalted;
    if (sign == (d.exalt + 6) % 12) return Dignity::Debilitated;
    if (sign == d.mt && deg >= d.mtFrom && deg < d.mtTo) return Dignity::Moolatrikona;
    if (signLord(sign) == b) return Dignity::Own;
    return Dignity::None;
}

Dignity signDignity(Body b, int sign)
{
    static const int exalt[] = { 0, 1, 5, 11, 9, 3, 6 };
    const int i = static_cast<int>(b);
    if (b == Body::Rahu) return sign == 1 ? Dignity::Exalted : sign == 7 ? Dignity::Debilitated : Dignity::None;
    if (b == Body::Ketu) return sign == 7 ? Dignity::Exalted : sign == 1 ? Dignity::Debilitated : Dignity::None;
    if (i > 6) return Dignity::None;
    if (sign == exalt[i]) return Dignity::Exalted;
    if (sign == (exalt[i] + 6) % 12) return Dignity::Debilitated;
    if (signLord(sign) == b) return Dignity::Own;
    return Dignity::None;
}

QString dignityShort(Dignity d)
{
    switch (d) {
    case Dignity::Exalted: return "Ex";
    case Dignity::Moolatrikona: return "MT";
    case Dignity::Own: return "Own";
    case Dignity::Debilitated: return "Deb";
    default: return {};
    }
}

QString dignityName(Dignity d)
{
    switch (d) {
    case Dignity::Exalted: return "Exalted";
    case Dignity::Moolatrikona: return "Moolatrikona";
    case Dignity::Own: return "Own sign";
    case Dignity::Debilitated: return "Debilitated";
    default: return {};
    }
}

std::vector<int> drishtiOffsets(Body b)
{
    switch (b) {
    case Body::Mars: return { 4, 7, 8 };
    case Body::Jupiter: return { 5, 7, 9 };
    case Body::Saturn: return { 3, 7, 10 };
    case Body::Rahu:
    case Body::Ketu: return {};
    default: return { 7 };
    }
}

std::vector<DashaPeriod> vimshottari(double birthJd, double moonSidLon)
{
    NakshatraInfo nak = nakshatraOf(moonSidLon);
    int start = orderIndex(nak.lord);

    // The first dasha began before birth by the elapsed fraction of the nakshatra.
    double firstYears = vimshottariYears(nak.lord);
    double jd = birthJd - nak.fraction * firstYears * kYearDays;

    std::vector<DashaPeriod> res;
    for (int k = 0; k < 9; ++k) {
        Body lord = kDashaOrder[(start + k) % 9];
        double years = vimshottariYears(lord);
        DashaPeriod md { lord, jd, jd + years * kYearDays, {} };

        md.sub = vimshottariSub(md);
        res.push_back(md);
        jd = md.endJd;
    }
    return res;
}

int taraOf(int janmaNakshatra, int nakshatra)
{
    return ((nakshatra - janmaNakshatra) % 27 + 27) % 27 % 9 + 1;
}

QString taraName(int tara)
{
    static const char* n[] = { "Janma", "Sampat", "Vipat", "Kshema", "Pratyak", "Sadhana", "Naidhana", "Mitra", "Parama Mitra" };
    return QString::fromLatin1(n[((tara - 1) % 9 + 9) % 9]);
}

int taraQuality(int tara)
{
    switch (tara) {
    case 2: case 4: case 6: case 8: case 9: return 1;
    case 3: case 5: case 7: return -1;
    default: return 0;
    }
}

} // namespace astro
