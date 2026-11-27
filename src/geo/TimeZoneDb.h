#pragma once

#include <QDate>
#include <QString>
#include <QTime>

namespace geo {

// Historical UTC offsets from the IANA tz database (shipped in <exe dir>/tzdata).
// Unlike the Windows time-zone data, it knows e.g. India's +6:30 war time (1942-45)
// or Britain's year-round summer time (1968-71) - essential for old birth dates.

struct TzResult {
    bool ok = false;
    double offsetHours = 0;   // total offset incl. daylight saving
    QString abbrev;           // e.g. "IST", "EDT", "+06"
    bool dst = false;
    bool ambiguous = false;   // local time occurred twice (clocks went back) - earlier one used
    bool nonexistent = false; // local time skipped (clocks went forward) - pre-change offset used
    QString error;
};

// Loads the database. Returns false (with message) if the folder is missing or unreadable.
bool initTzdb(const QString& dir, QString* error = nullptr);
bool tzdbReady();
QString tzdbVersion();

TzResult offsetAt(const QString& ianaId, const QDate& localDate, const QTime& localTime);

// 5.5 -> "+05:30"
QString formatOffset(double hours);

} // namespace geo
