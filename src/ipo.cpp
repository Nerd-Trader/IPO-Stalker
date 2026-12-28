#include <QTimeZone>

#include "ipo.hpp"

namespace {

struct ExchangeSchedule {
    const char* ianaTimeZone;
    int fallbackOffsetSeconds;
    int openHour;
    int openMinute;
};

bool regionExchangeSchedule(const IpoRegion region, ExchangeSchedule* out)
{
    switch (region) {
        case IPO_REGION_EA_JAPAN:
            *out = { "Asia/Tokyo", 9 * 3600, 9, 0 };
            return true;
        case IPO_REGION_EU_BELGIUM:
            *out = { "Europe/Brussels", 1 * 3600, 9, 0 };
            return true;
        case IPO_REGION_EU_FRANCE:
            *out = { "Europe/Paris", 1 * 3600, 9, 0 };
            return true;
        case IPO_REGION_EU_IRELAND:
            *out = { "Europe/Dublin", 0, 8, 0 };
            return true;
        case IPO_REGION_EU_ITALY:
            *out = { "Europe/Rome", 1 * 3600, 9, 0 };
            return true;
        case IPO_REGION_EU_NETHERLANDS:
            *out = { "Europe/Amsterdam", 1 * 3600, 9, 0 };
            return true;
        case IPO_REGION_EU_NORWAY:
            *out = { "Europe/Oslo", 1 * 3600, 9, 0 };
            return true;
        case IPO_REGION_EU_PORTUGAL:
            *out = { "Europe/Lisbon", 0, 8, 0 };
            return true;
        case IPO_REGION_EU_UK:
            *out = { "Europe/London", 0, 8, 0 };
            return true;
        case IPO_REGION_NA_CANADA:
            *out = { "America/Toronto", -5 * 3600, 9, 30 };
            return true;
        case IPO_REGION_NA_USA:
            *out = { "America/New_York", -5 * 3600, 9, 30 };
            return true;
        case IPO_REGION_OC_AUSTRALIA:
            *out = { "Australia/Sydney", 10 * 3600, 10, 0 };
            return true;
        case IPO_REGION_SA_INDIA:
            *out = { "Asia/Kolkata", 5 * 3600 + 30 * 60, 9, 15 };
            return true;
        case IPO_REGION_GLOBAL:
        case IPO_REGION_UNKNOWN:
        default:
            return false;
    }
}

QTimeZone resolveTimeZone(const char* ianaId, int fallbackOffsetSeconds)
{
    QTimeZone tz((QByteArray(ianaId)));
    if (tz.isValid()) {
        return tz;
    }

#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    return QTimeZone::fromSecondsAheadOfUtc(fallbackOffsetSeconds);
#else
    return QTimeZone(fallbackOffsetSeconds);
#endif
}

}

QDateTime Ipo::expectedNotificationTime() const
{
    if (!expected_date.isValid()) {
        return QDateTime();
    }

    // Preserve explicit listing times/timezones parsed from the data source (e.g. ASX "12.00pm AEDT")
    if (expected_date.time() != QTime(0, 0) || expected_date.timeSpec() != Qt::LocalTime) {
        return expected_date;
    }

    ExchangeSchedule schedule;
    if (regionExchangeSchedule(region, &schedule)) {
        const QTimeZone tz = resolveTimeZone(schedule.ianaTimeZone, schedule.fallbackOffsetSeconds);
        return QDateTime(expected_date.date(), QTime(schedule.openHour, schedule.openMinute), tz);
    }

    // Fallback when region is unknown: 09:00 local time
    return QDateTime(expected_date.date(), QTime(9, 0));
}
