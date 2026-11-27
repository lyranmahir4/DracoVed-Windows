#include "Firdaria.h"

namespace astro {

namespace {

struct Def { Body lord; double years; };

const Def kDay[] = { { Body::Sun, 10 }, { Body::Venus, 8 }, { Body::Mercury, 13 }, { Body::Moon, 9 },
                     { Body::Saturn, 11 }, { Body::Jupiter, 12 }, { Body::Mars, 7 },
                     { Body::Rahu, 3 }, { Body::Ketu, 2 } };
const Def kNight[] = { { Body::Moon, 9 }, { Body::Saturn, 11 }, { Body::Jupiter, 12 }, { Body::Mars, 7 },
                       { Body::Rahu, 3 }, { Body::Ketu, 2 },
                       { Body::Sun, 10 }, { Body::Venus, 8 }, { Body::Mercury, 13 } };
// Chaldean order, starting from the Sun as in the diurnal sequence
const Body kChaldean[] = { Body::Sun, Body::Venus, Body::Mercury, Body::Moon, Body::Saturn, Body::Jupiter, Body::Mars };

} // namespace

std::vector<Firdar> firdaria(double birthJdUt, bool dayChart, double untilAgeYears)
{
    const Def* seq = dayChart ? kDay : kNight;
    std::vector<Firdar> out;
    double age = 0;
    for (int cycle = 0; age < untilAgeYears && cycle < 4; ++cycle) {
        for (int i = 0; i < 9 && age < untilAgeYears; ++i) {
            Firdar f;
            f.lord = seq[i].lord;
            f.years = seq[i].years;
            f.cycle = cycle;
            f.startJd = birthJdUt + age * kFirdarYearDays;
            age += f.years;
            f.endJd = birthJdUt + age * kFirdarYearDays;
            if (f.lord != Body::Rahu && f.lord != Body::Ketu) {
                int k = 0;
                while (kChaldean[k] != f.lord) ++k;
                const double len = (f.endJd - f.startJd) / 7.0;
                for (int j = 0; j < 7; ++j) {
                    FirdarSub s;
                    s.lord = kChaldean[(k + j) % 7];
                    s.startJd = f.startJd + j * len;
                    s.endJd = j == 6 ? f.endJd : f.startJd + (j + 1) * len;
                    f.subs.push_back(s);
                }
            }
            out.push_back(f);
        }
    }
    return out;
}

int firdarAt(const std::vector<Firdar>& f, double jd)
{
    for (size_t i = 0; i < f.size(); ++i)
        if (jd >= f[i].startJd && jd < f[i].endJd) return static_cast<int>(i);
    return -1;
}

int firdarSubAt(const Firdar& f, double jd)
{
    for (size_t i = 0; i < f.subs.size(); ++i)
        if (jd >= f.subs[i].startJd && jd < f.subs[i].endJd) return static_cast<int>(i);
    return -1;
}

} // namespace astro
