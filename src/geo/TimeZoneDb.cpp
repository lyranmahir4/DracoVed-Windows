#include "TimeZoneDb.h"

#include "date/tz.h"

#include <cmath>

namespace geo {

static bool g_ready = false;

bool initTzdb(const QString& dir, QString* error)
{
    try {
        date::set_install(dir.toStdString());
        (void)date::get_tzdb();     // parse now so problems surface at start-up
        g_ready = true;
    } catch (const std::exception& e) {
        g_ready = false;
        if (error) *error = QString::fromLocal8Bit(e.what());
    }
    return g_ready;
}

bool tzdbReady() { return g_ready; }

QString tzdbVersion()
{
    if (!g_ready) return {};
    return QString::fromStdString(date::get_tzdb().version);
}

TzResult offsetAt(const QString& ianaId, const QDate& d, const QTime& t)
{
    using namespace std::chrono;
    TzResult r;
    if (!g_ready) {
        r.error = "Time-zone database not loaded";
        return r;
    }
    try {
        const date::time_zone* zone = date::locate_zone(ianaId.toStdString());
        auto local = date::local_days{ date::year{ d.year() } / d.month() / d.day() }
                     + hours{ t.hour() } + minutes{ t.minute() } + seconds{ t.second() };
        date::local_info li = zone->get_info(local);
        // For a gap (spring forward) .first is the offset before the change;
        // for an overlap (fall back) .first is the earlier (daylight) occurrence.
        const date::sys_info& si = li.first;
        r.ok = true;
        r.offsetHours = duration_cast<seconds>(si.offset).count() / 3600.0;
        r.abbrev = QString::fromStdString(si.abbrev);
        r.dst = si.save != minutes{ 0 };
        r.ambiguous = li.result == date::local_info::ambiguous;
        r.nonexistent = li.result == date::local_info::nonexistent;
    } catch (const std::exception& e) {
        r.error = QString::fromLocal8Bit(e.what());
    }
    return r;
}

QString formatOffset(double hours)
{
    int totalMin = static_cast<int>(std::lround(std::fabs(hours) * 60.0));
    return QStringLiteral("%1%2:%3")
        .arg(hours < 0 ? '-' : '+')
        .arg(totalMin / 60, 2, 10, QChar('0'))
        .arg(totalMin % 60, 2, 10, QChar('0'));
}

} // namespace geo
