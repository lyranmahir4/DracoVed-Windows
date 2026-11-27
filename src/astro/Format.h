#pragma once

#include <QString>

namespace astro {

QString signName(int sign);         // 0 = Aries
QString signGlyph(int sign);
QString signShort(int sign);        // Ari, Tau, ...
QString vedicSignName(int sign);    // Mesha, Vrishabha, ...

// 123.456 -> "3°27' Leo"
QString formatLon(double lon, bool withSign = true);
// 3.456 -> "3°27'"
QString formatDeg(double deg);
// 63.58 -> "Gem 3°35'"
QString formatLonShort(double lon);
QString formatJd(double jdUt, double utcOffsetHours, bool withTime = true);

} // namespace astro
