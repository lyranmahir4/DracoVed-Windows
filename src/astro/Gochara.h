#pragma once

#include "Ephemeris.h"

#include <QString>
#include <vector>

namespace astro {

// Gochara (transit) scoring with Moorthy Nirnaya, after Dr. Pulippani's Gochar Phaladeepika
// (ch. 10, 25 and 35).
//
// At the moment a planet enters a sign, the sign of the transiting Moon, counted from the
// reference sign (the natal Moon sign by default), gives the Moorthy:
//   1, 6, 11 Swarna (gold) · 2, 5, 9 Rajatha (silver) · 3, 7, 10 Tamra (copper) · 4, 8, 12 Loha (iron).
// It holds until the planet's next ingress (retrograde re-entries count as ingresses too).
//
// Score of one planet (Moorthy only; the conventional house is not counted): the Moorthy fraction.
// Benefics rank Swarna 1, Rajatha 3/4, Tamra 1/2, Loha 1/4; malefics rank Rajatha 1, Tamra 3/4,
// Loha 1/2, Swarna 1/4. With several planets each gets an equal share of 1.000.

enum class Moorthy { Swarna, Rajatha, Tamra, Loha };

Moorthy moorthyOfHouse(int house);   // house 1..12 of the Moon from the reference sign
QString moorthyName(Moorthy m);      // "Swarna"
QString moorthyMetal(Moorthy m);     // "gold"

bool gocharaBenefic(Body b);              // Jupiter, Venus, Mercury
bool gocharaGoodHouse(Body b, int house); // conventional good houses from the reference sign
QString gocharaGoodHouses(Body b);        // "2, 5, 7, 9, 11"
// Moorthy share of a planet's score as a fraction of its maximum.
// halving = the 1, 1/2, 1/4, 1/8 sequence from the prose of ch. 25 instead of 1, 3/4, 1/2, 1/4.
double moorthyFraction(Body b, Moorthy m, bool halving);
// Neutral score: halfway between the second and third best fractions, so a planet's two
// favourable Moorthys score above it and the two unfavourable ones below (0.625; halving 0.375).
double moorthyNeutral(bool halving);

struct GocharaIngress {
    double jdUt = 0;
    Body body = Body::Jupiter;
    int fromSign = 0;      // sign left (0 = Aries)
    int sign = 0;          // sign entered
    bool retro = false;    // entered moving backwards
    int moonSign = 0;      // the transiting Moon's sign at that moment
    int house = 1;         // sign entered, counted from the reference sign (1..12)
    int moonHouse = 1;     // Moon's sign counted from the reference sign
    Moorthy moorthy = Moorthy::Swarna;
    bool good = false;     // conventional good house (shown for reference, not scored)
    // score out of 1.000 for this planet alone: its Moorthy fraction
    double score(bool halving) const { return moorthyFraction(body, moorthy, halving); }
};

// Sign ingresses of a body in [startJd, endJd], preceded by the last ingress before startJd
// (the one in force at the start) when it lies within a few years. Ketu mirrors Rahu.
// The true node's few-day wobbles back over a sign boundary are ignored (its first entry counts).
// The Moon (and the outer planets, which the system does not use) give an empty list.
std::vector<GocharaIngress> gocharaIngresses(Body b, double startJd, double endJd, int refSign, const Settings& s);
// Ketu's ingresses from Rahu's (same moments, opposite signs), saving a second node search.
std::vector<GocharaIngress> ketuFromRahu(const std::vector<GocharaIngress>& rahu, int refSign);

// ---- Vedha (Phaladeepika ch. 26): a transit in a good house from the natal Moon sign gives
// its good result unless another planet occupies the matching vedha (obstruction) house.
//   Sun     3, 6, 10, 11              <- vedha 9, 12, 4, 5
//   Moon    1, 3, 6, 7, 10, 11        <- 5, 9, 12, 2, 4, 8
//   Mars    3, 6, 11                  <- 12, 9, 5
//   Mercury 2, 4, 6, 8, 10, 11        <- 5, 3, 9, 1, 8, 12
//   Jupiter 2, 5, 7, 9, 11            <- 12, 4, 3, 10, 8
//   Venus   1, 2, 3, 4, 5, 8, 9, 11, 12 <- 8, 7, 1, 10, 9, 5, 11, 6, 3
//   Saturn, Rahu, Ketu 3, 6, 11       <- 12, 9, 5
// No vedha between the Sun and Saturn, nor between the Moon and Mercury (father and son).
// Rahu and Ketu never obstruct each other: they are always 7 signs apart, which would put
// one in the other's vedha house in every good position. Any of the nine grahas can obstruct;
// Uranus, Neptune and Pluto are not used.

// Vedha house for a planet in good house `house` (1..12 from the Moon sign); 0 if that house is not good.
int gocharaVedhaHouse(Body b, int house);
// true when a planet in a's vedha house does not obstruct a (Sun/Saturn, Moon/Mercury, Rahu/Ketu)
bool gocharaVedhaExempt(Body a, Body by);

struct GocharaVedha {
    Body body = Body::Sun;
    int sign = 0;                 // transit sign (sidereal, 0 = Aries)
    int house = 1;                // counted from the reference (natal Moon) sign
    bool good = false;            // in one of its good houses
    int vedhaHouse = 0;           // the obstructing house for that good house (0 = not good)
    std::vector<Body> by;         // planets in the vedha house that obstruct
    std::vector<Body> exempt;     // planets in the vedha house that do not (see above)
    bool blocked() const { return good && !by.empty(); }
};
// The nine grahas (Sun .. Ketu) of a transit chart, houses from refSign. The chart's
// longitudes are converted with its own ayanamsa (Chart::siderealLon).
std::vector<GocharaVedha> gocharaVedha(const Chart& transit, int refSign);

} // namespace astro
