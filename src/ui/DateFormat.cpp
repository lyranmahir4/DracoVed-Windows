#include "DateFormat.h"

#include "astro/Ephemeris.h"

#include <algorithm>
#include <cmath>

namespace datefmt {

namespace {

Style g_style = Style::Long;

QString pad2(int v) { return QStringLiteral("%1").arg(v, 2, 10, QChar('0')); }

QString isoYear(int y)
{
    // 4 digits, sign kept for years before 1 (astronomical numbering)
    return (y < 0 ? QStringLiteral("-") : QString()) + QStringLiteral("%1").arg(std::abs(y), 4, 10, QChar('0'));
}

bool longNames(Width w) { return g_style == Style::Long && w == Width::Full; }

} // namespace

void setStyle(Style s) { g_style = s; }
Style style() { return g_style; }

Style styleFromInt(int v)
{
    switch (v) {
    case int(Style::Short): return Style::Short;
    case int(Style::Numeric): return Style::Numeric;
    default: return Style::Long;
    }
}

QString styleExample(Style s)
{
    const Style keep = g_style;
    g_style = s;
    QString out = date(2026, 11, 25);
    g_style = keep;
    return out;
}

QString monthName(int m, bool abbreviated)
{
    static const char* full[] = { "January", "February", "March", "April", "May", "June", "July",
                                  "August", "September", "October", "November", "December" };
    static const char* abbr[] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    if (m < 1 || m > 12) return QStringLiteral("?");
    return QString::fromLatin1(abbreviated ? abbr[m - 1] : full[m - 1]);
}

QString date(int y, int m, int d, Width w)
{
    if (g_style == Style::Numeric) return isoYear(y) + '-' + pad2(m) + '-' + pad2(d);
    return QString::number(d) + ' ' + monthName(m, !longNames(w)) + ' ' + QString::number(y);
}

QString date(const QDate& d, Width w)
{
    if (!d.isValid()) return QStringLiteral("—");
    return date(d.year(), d.month(), d.day(), w);
}

QString monthYear(int y, int m, Width w)
{
    if (g_style == Style::Numeric) return isoYear(y) + '-' + pad2(m);
    return monthName(m, !longNames(w)) + ' ' + QString::number(y);
}

QString time(int h, int mi, int s)
{
    return pad2(h) + ':' + pad2(mi) + (s >= 0 ? ':' + pad2(s) : QString());
}

QString dateTime(const QDateTime& dt, bool seconds, Width w)
{
    if (!dt.isValid()) return QStringLiteral("—");
    const QTime t = dt.time();
    const QString sep = g_style == Style::Numeric ? QStringLiteral(" ") : QStringLiteral(", ");
    return date(dt.date(), w) + sep + time(t.hour(), t.minute(), seconds ? t.second() : -1);
}

QString jd(double jdUt, double offsetHours, bool withTime, Width w)
{
    if (!std::isfinite(jdUt)) return QStringLiteral("—");
    int y, m, d;
    double h;
    astro::revJulian(jdUt + offsetHours / 24.0, y, m, d, h);
    QString out = date(y, m, d, w);
    if (!withTime) return out;
    int mins = static_cast<int>(std::floor(h * 60.0 + 0.5));
    mins = std::clamp(mins, 0, 24 * 60 - 1);
    return out + (g_style == Style::Numeric ? QStringLiteral(" ") : QStringLiteral(", ")) + time(mins / 60, mins % 60);
}

QString jdMonthYear(double jdUt, double offsetHours, Width w)
{
    if (!std::isfinite(jdUt)) return QStringLiteral("—");
    int y, m, d;
    double h;
    astro::revJulian(jdUt + offsetHours / 24.0, y, m, d, h);
    return monthYear(y, m, w);
}

QString editFormat(bool withTime, bool seconds, Width w)
{
    QString f;
    switch (g_style) {
    case Style::Numeric: f = QStringLiteral("yyyy-MM-dd"); break;
    case Style::Short: f = QStringLiteral("d MMM yyyy"); break;
    case Style::Long: f = w == Width::Full ? QStringLiteral("d MMMM yyyy") : QStringLiteral("d MMM yyyy"); break;
    }
    if (withTime) f += seconds ? QStringLiteral(" HH:mm:ss") : QStringLiteral(" HH:mm");
    return f;
}

} // namespace datefmt
