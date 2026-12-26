#include "Calendars.h"

#include "ChineseMonths.h"
#include "Dates.h"

// The Julian day number of 1970-01-01.
static const int s_unixEpoch = 2440588;

static int floorDiv( int64_t a, int64_t b )
{
    return static_cast<int>( a >= 0 ? a / b : -( ( -a + b - 1 ) / b ) );
}

// The Julian calendar's date (E. G. Richards' algorithm on the Julian day number).
static void julian( int day, int &year, int &month, int &date )
{
    const int c = day + s_unixEpoch + 32082;
    const int d = ( 4 * c + 3 ) / 1461;
    const int e = c - 1461 * d / 4;
    const int m = ( 5 * e + 2 ) / 153;
    date = e - ( 153 * m + 2 ) / 5 + 1;
    month = m + 3 - 12 * ( m / 10 );
    year = d - 4800 + m / 10;
}

Calendars::Date Calendars::rumi( int day )
{
    Date result = {};
    int year = 0;
    julian( day, year, result.month, result.day );
    result.year = result.month >= 3 ? year - 584 : year - 585;
    return result;
}

// The day before 1 Farvardin of `year`: 8 leap years in 33.
static int persianYearStart( int year )
{
    const int epoch = 1948320 - s_unixEpoch;
    return epoch + 365 * ( year - 1 ) + floorDiv( 8 * static_cast<int64_t>( year ) + 21, 33 );
}

Calendars::Date Calendars::persian( int day )
{
    int year = 0;
    int month = 0;
    int date = 0;
    Dates::civil( day, year, month, date );
    Date result = { year - 621, 1, 1, false };
    if ( day < persianYearStart( result.year ) ) {
        --result.year;
    }
    // Six months of 31 days, then 30.
    const int dayOfYear = day - persianYearStart( result.year );
    result.month = dayOfYear < 186 ? dayOfYear / 31 + 1 : ( dayOfYear - 186 ) / 30 + 7;
    result.day = ( dayOfYear < 186 ? dayOfYear % 31 : ( dayOfYear - 186 ) % 30 ) + 1;
    return result;
}

// The days from the epoch to the mean new moon (molad) of a year's Tishri, put off when it falls late
// in the day or on a Sunday, Wednesday or Friday.
static int hebrewElapsed( int year )
{
    const int64_t months = floorDiv( 235 * static_cast<int64_t>( year ) - 234, 19 );
    const int64_t parts = 12084 + 13753 * months;
    const int64_t days = 29 * months + parts / 25920;
    return static_cast<int>( 3 * ( days + 1 ) % 7 < 3 ? days + 1 : days );
}

static int hebrewNewYear( int year )
{
    // 1 Tishri 1 (7 October 3761 BC, Julian).
    const int epoch = -1373427 - 719163;
    const int before = hebrewElapsed( year - 1 );
    const int start = hebrewElapsed( year );
    const int after = hebrewElapsed( year + 1 );
    // Years of 356 and 382 days do not exist.
    const int correction = after - start == 356 ? 2 : ( start - before == 382 ? 1 : 0 );
    return epoch + start + correction;
}

Calendars::Date Calendars::hebrew( int day )
{
    int year = 0;
    int month = 0;
    int date = 0;
    Dates::civil( day, year, month, date );
    Date result = { year + 3761, 1, 0, false };
    if ( day < hebrewNewYear( result.year ) ) {
        --result.year;
    }
    const int start = hebrewNewYear( result.year );
    const int length = hebrewNewYear( result.year + 1 ) - start;
    result.leap = length > 360;
    int left = day - start;
    for ( ; result.month < 13; ++result.month ) {
        int days = 0;
        switch ( result.month ) {
        case 2:  // Heshvan: 30 days in a long year
            days = length % 10 == 5 ? 30 : 29;
            break;
        case 3:  // Kislev: 29 days in a short year
            days = length % 10 == 3 ? 29 : 30;
            break;
        case 6:
            days = result.leap ? 30 : 29;
            break;
        case 7:
            days = result.leap ? 29 : 0;
            break;
        case 4: case 9: case 11:  // Tevet, Iyar, Tammuz
            days = 29;
            break;
        default:  // Tishri, Shevat, Nisan, Sivan, Av
            days = 30;
            break;
        }
        if ( left < days ) {
            break;
        }
        left -= days;
    }
    result.day = left + 1;
    return result;
}

Calendars::Date Calendars::indian( int day )
{
    int year = 0;
    int month = 0;
    int date = 0;
    Dates::civil( day, year, month, date );
    // 1 Chaitra is 22 March, 21 March in a leap year, whose Chaitra has 31 days.
    bool leap = Dates::daysInMonth( year, 2 ) == 29;
    int start = Dates::dayNumber( year, 3, leap ? 21 : 22 );
    if ( day < start ) {
        --year;
        leap = Dates::daysInMonth( year, 2 ) == 29;
        start = Dates::dayNumber( year, 3, leap ? 21 : 22 );
    }
    Date result = { year - 78, 1, 0, false };
    int left = day - start;
    for ( ; result.month < 12; ++result.month ) {
        const int days = result.month == 1 ? ( leap ? 31 : 30 ) : ( result.month <= 6 ? 31 : 30 );
        if ( left < days ) {
            break;
        }
        left -= days;
    }
    result.day = left + 1;
    return result;
}

Calendars::Date Calendars::ethiopian( int day )
{
    // 1 Meskerem 1 is 29 August 8 (Julian); the years 3, 7, 11 ... have 366 days.
    const int since = day + s_unixEpoch - 1724221;
    const int year = floorDiv( 4 * static_cast<int64_t>( since ) + 1463, 1461 );
    const int left = since - ( 365 * ( year - 1 ) + year / 4 );
    return { year, left / 30 + 1, left % 30 + 1, false };
}

bool Calendars::chinese( int day, Date &date )
{
    int at = CHINESE_YEARS - 1;
    while ( at >= 0 && day < chineseYears[at].firstDay ) {
        --at;
    }
    if ( at < 0 ) {
        return false;
    }
    const ChineseYear &year = chineseYears[at];
    const int months = year.leapMonth > 0 ? 13 : 12;
    int left = day - year.firstDay;
    for ( int i = 0; i < months; ++i ) {
        const int days = ( year.longMonths >> i & 1 ) != 0 ? 30 : 29;
        if ( left < days ) {
            const bool afterLeap = year.leapMonth > 0 && i >= year.leapMonth;
            date = { CHINESE_FIRST_YEAR + at, afterLeap ? i : i + 1, left + 1, year.leapMonth > 0 && i == year.leapMonth };
            return true;
        }
        left -= days;
    }
    return false;
}

int Calendars::julianDay( int64_t unixTime )
{
    return floorDiv( unixTime - 43200, 86400 ) + s_unixEpoch;
}

int Calendars::yearAnimal( int year )
{
    // 2020 was a Rat's year.
    return ( ( year - 2020 ) % 12 + 12 ) % 12;
}

int Calendars::yearElement( int year )
{
    // Two years each; 2024 and 2025 were wood.
    return ( ( year - 2024 ) % 10 + 10 ) % 10 / 2;
}

int Calendars::oldTurkicAnimal( int day )
{
    int year = 0;
    int month = 0;
    int date = 0;
    Dates::civil( day, year, month, date );
    return yearAnimal( month == 12 && date >= 22 ? year + 1 : year );
}

int Calendars::newTurkicAnimal( int day )
{
    int year = 0;
    int month = 0;
    int date = 0;
    Dates::civil( day, year, month, date );
    return yearAnimal( month < 3 || ( month == 3 && date < 21 ) ? year - 1 : year );
}

int Calendars::doubleHour( int minuteOfDay )
{
    return ( minuteOfDay + 60 ) / 120 % 12;
}

// Its first and last day; in the order of Calendars::FolkItem.
struct FolkPeriod
{
    int month;
    int day;
    int lastMonth;
    int lastDay;
};
static const FolkPeriod s_folk[Calendars::FolkItemCount] = {
    { 5, 6, 11, 7 },    { 11, 8, 5, 5 },    { 6, 21, 6, 21 },  { 8, 1, 8, 8 },    { 10, 19, 10, 19 }, { 11, 11, 11, 26 },
    { 12, 22, 1, 30 },  { 1, 31, 3, 21 },   { 2, 20, 2, 20 },  { 2, 27, 2, 27 },  { 2, 28, 2, 28 },   { 3, 6, 3, 6 },
    { 3, 9, 3, 9 },     { 3, 11, 3, 17 },   { 3, 21, 3, 21 },  { 4, 21, 4, 26 },  { 5, 6, 5, 6 },
};

// The item's period that begins in `year`.
static void folkDays( int item, int year, int &first, int &last )
{
    const FolkPeriod &period = s_folk[item];
    first = Dates::dayNumber( year, period.month, period.day );
    last = Dates::dayNumber( period.lastMonth < period.month ? year + 1 : year, period.lastMonth, period.lastDay );
}

// The item's period that holds `day`, else the next one.
static Calendars::FolkEntry folkEntry( int item, int day )
{
    int year = 0;
    int month = 0;
    int date = 0;
    Dates::civil( day, year, month, date );
    int first = 0;
    int last = 0;
    folkDays( item, year - 1, first, last );
    for ( int i = 0; i < 2 && last < day; ++i ) {
        folkDays( item, year + i, first, last );
    }
    return { item, first, last - first + 1, first <= day ? day - first + 1 : 0 };
}

Calendars::FolkEntry Calendars::halfYear( int day )
{
    const FolkEntry summer = folkEntry( HizirDays, day );
    return summer.passed > 0 ? summer : folkEntry( KasimDays, day );
}

int Calendars::folk( int day, FolkEntry entries[], int maxCount )
{
    FolkEntry all[FolkItemCount];
    int count = 0;
    for ( int item = 0; item < FolkItemCount; ++item ) {
        const FolkEntry entry = folkEntry( item, day );
        // The running half of the year has its own line, and Hidirellez is the Hizir days' first.
        if ( ( item <= KasimDays && entry.passed > 0 ) || item == HizirDays ) {
            continue;
        }
        // In the order of their first days, so that what lasts now comes first.
        int at = count;
        while ( at > 0 && all[at - 1].firstDay > entry.firstDay ) {
            all[at] = all[at - 1];
            --at;
        }
        all[at] = entry;
        ++count;
    }
    count = count < maxCount ? count : maxCount;
    for ( int i = 0; i < count; ++i ) {
        entries[i] = all[i];
    }
    return count;
}

Calendars::Date Calendars::oldMonth( int day )
{
    int year = 0;
    Date result = {};
    julian( day, year, result.month, result.day );
    result.year = year;
    return result;
}
