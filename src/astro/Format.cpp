#include "Format.h"
#include "Ephemeris.h"

#include <cmath>

namespace astro {

QString signName(int s)
{
    static const char* n[] = { "Aries", "Taurus", "Gemini", "Cancer", "Leo", "Virgo",
                               "Libra", "Scorpio", "Sagittarius", "Capricorn", "Aquarius", "Pisces" };
    return n[((s % 12) + 12) % 12];
}

QString signShort(int s)
{
    return signName(s).left(3);
}

QString vedicSignName(int s)
{
    static const char* n[] = { "Mesha", "Vrishabha", "Mithuna", "Karka", "Simha", "Kanya",
                               "Tula", "Vrishchika", "Dhanu", "Makara", "Kumbha", "Meena" };
    return n[((s % 12) + 12) % 12];
}

QString signGlyph(int s)
{
    // U+2648..U+2653; U+FE0E requests text (not emoji) presentation.
    return QString(QChar(0x2648 + ((s % 12) + 12) % 12)) + QChar(0xFE0E);
}

QString formatDeg(double deg)
{
    int totalMin = static_cast<int>(std::floor(deg * 60.0 + 1e-9));
    return QStringLiteral("%1°%2'").arg(totalMin / 60).arg(totalMin % 60, 2, 10, QChar('0'));
}

QString formatLon(double lon, bool withSign)
{
    lon = normDeg(lon);
    int sign = static_cast<int>(lon / 30.0);
    QString s = formatDeg(lon - sign * 30.0);
    return withSign ? s + ' ' + signShort(sign) : s;
}

QString formatLonShort(double lon)
{
    lon = normDeg(lon);
    int sign = static_cast<int>(lon / 30.0);
    return signShort(sign) + ' ' + formatDeg(lon - sign * 30.0);
}

QString formatJd(double jdUt, double utcOffsetHours, bool withTime)
{
    int y, m, d;
    double h;
    revJulian(jdUt + utcOffsetHours / 24.0, y, m, d, h);
    QString date = QStringLiteral("%1-%2-%3").arg(y, 4, 10, QChar('0'))
                       .arg(m, 2, 10, QChar('0')).arg(d, 2, 10, QChar('0'));
    if (!withTime)
        return date;
    int mins = static_cast<int>(std::floor(h * 60.0 + 0.5));
    if (mins >= 24 * 60) mins = 24 * 60 - 1;
    return date + QStringLiteral(" %1:%2").arg(mins / 60, 2, 10, QChar('0')).arg(mins % 60, 2, 10, QChar('0'));
}

} // namespace astro
