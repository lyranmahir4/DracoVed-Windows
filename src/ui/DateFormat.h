#pragma once

#include <QDate>
#include <QDateTime>
#include <QString>

// How dates are shown everywhere in the app (View > Date format). Display only:
// saved chart files always keep ISO dates, whatever is chosen here.
//
// Strings are built from plain year/month/day numbers with built-in English month
// names, so they never depend on the Windows locale and work for any year
// (including year 0 and negative years, which QDate cannot hold).
namespace datefmt {

enum class Style {
    Long,      // 25 November 2026
    Short,     // 25 Nov 2026
    Numeric,   // 2026-11-25
};

// Full: as the style says. Compact: for narrow table cells - Long falls back to Short.
enum class Width { Full, Compact };

void setStyle(Style s);
Style style();
Style styleFromInt(int v);           // unknown values -> Long
QString styleExample(Style s);       // "25 November 2026", for menus

QString monthName(int month, bool abbreviated);   // 1..12; anything else -> "?"

QString date(int year, int month, int day, Width w = Width::Full);
QString date(const QDate& d, Width w = Width::Full);
QString monthYear(int year, int month, Width w = Width::Full);   // "November 2026" / "2026-11"
// minutes since midnight -> "15:53"; seconds optional
QString time(int hour, int minute, int second = -1);
QString dateTime(const QDateTime& dt, bool seconds = false, Width w = Width::Full);

// A Julian Day (UT) shown as a local date: offsetHours is added first.
QString jd(double jdUt, double offsetHours, bool withTime, Width w = Width::Full);
QString jdMonthYear(double jdUt, double offsetHours, Width w = Width::Full);

// Display formats for QDateEdit / QDateTimeEdit. Pair them with QLocale::c() on the
// widget so typed month names are English like everywhere else.
QString editFormat(bool withTime, bool seconds = false, Width w = Width::Full);

} // namespace datefmt
