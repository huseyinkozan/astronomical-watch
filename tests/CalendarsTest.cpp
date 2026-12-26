// Host test of main/Calendars.cpp (docs/sources.md). Build and run: sh tests/run_host_tests.sh

#include <cstdio>
#include <cstring>

#include "Astronomy.h"
#include "Calendars.h"
#include "Dates.h"
#include "Language.h"

static int s_checks = 0;
static int s_failures = 0;

static void check( const char *name, int value, int expected )
{
    ++s_checks;
    if ( value != expected ) {
        printf( "FAIL %s: %d, expected %d\n", name, value, expected );
        ++s_failures;
    }
}

static void checkDate( const char *name, const Calendars::Date &date, int year, int month, int day )
{
    ++s_checks;
    if ( date.year != year || date.month != month || date.day != day ) {
        printf( "FAIL %s: %d-%d-%d, expected %d-%d-%d\n", name, date.year, date.month, date.day, year, month, day );
        ++s_failures;
    }
}

static Calendars::Date chinese( int day )
{
    Calendars::Date date = {};
    Calendars::chinese( day, date );
    return date;
}

static void dateTests()
{
    // The scene of the published pictures, and the day this was written.
    const int scene = Dates::dayNumber( 2026, 6, 21 );
    checkDate( "Rumi, scene", Calendars::rumi( scene ), 1442, 6, 8 );
    checkDate( "Persian, scene", Calendars::persian( scene ), 1405, 3, 31 );
    checkDate( "Hebrew, scene", Calendars::hebrew( scene ), 5786, 11, 6 );
    checkDate( "Chinese, scene", chinese( scene ), 2026, 5, 7 );
    checkDate( "Indian, scene", Calendars::indian( scene ), 1948, 3, 31 );
    checkDate( "Ethiopian, scene", Calendars::ethiopian( scene ), 2018, 10, 14 );
    check( "Julian day, scene", Calendars::julianDay( static_cast<int64_t>( scene ) * 86400 + 16 * 3600 + 1140 ), 2461213 );
    check( "Julian day before noon", Calendars::julianDay( static_cast<int64_t>( scene ) * 86400 + 43199 ), 2461212 );
    check( "Julian day 2000-01-01 noon", Calendars::julianDay( 946728000 ), 2451545 );

    // The Rumi year changes on 14 March.
    checkDate( "Rumi, last day", Calendars::rumi( Dates::dayNumber( 2027, 3, 13 ) ), 1442, 2, 28 );
    checkDate( "Rumi, new year", Calendars::rumi( Dates::dayNumber( 2027, 3, 14 ) ), 1443, 3, 1 );
    checkDate( "Rumi, 31 March 1909", Calendars::rumi( Dates::dayNumber( 1909, 4, 13 ) ), 1325, 3, 31 );

    // The equinox of 2024 fell before noon in Tehran, that of 2025 after it (30 Esfand 1403).
    checkDate( "Persian 1403", Calendars::persian( Dates::dayNumber( 2024, 3, 20 ) ), 1403, 1, 1 );
    checkDate( "Persian 30 Esfand", Calendars::persian( Dates::dayNumber( 2025, 3, 20 ) ), 1403, 12, 30 );
    checkDate( "Persian 1404", Calendars::persian( Dates::dayNumber( 2025, 3, 21 ) ), 1404, 1, 1 );
    for ( int year = 2019; year <= 2060; ++year ) {
        int season = 0;
        const int64_t equinox = Astronomy::nextSeason( ( static_cast<int64_t>( Dates::dayNumber( year, 3, 1 ) ) ) * 86400, season );
        const int64_t tehran = equinox + 12600;
        const int day = static_cast<int>( tehran / 86400 ) + ( tehran % 86400 >= 43200 ? 1 : 0 );
        checkDate( "Persian new year by the equinox", Calendars::persian( day ), year - 621, 1, 1 );
    }

    checkDate( "Rosh Hashanah 5787", Calendars::hebrew( Dates::dayNumber( 2026, 9, 12 ) ), 5787, 1, 1 );
    checkDate( "Rosh Hashanah 5785", Calendars::hebrew( Dates::dayNumber( 2024, 10, 3 ) ), 5785, 1, 1 );
    checkDate( "Passover 5786", Calendars::hebrew( Dates::dayNumber( 2026, 4, 2 ) ), 5786, 8, 15 );
    checkDate( "Purim 5784, a leap year", Calendars::hebrew( Dates::dayNumber( 2024, 3, 24 ) ), 5784, 7, 14 );
    checkDate( "Hanukkah 5786", Calendars::hebrew( Dates::dayNumber( 2025, 12, 15 ) ), 5786, 3, 25 );
    checkDate( "14 May 1948", Calendars::hebrew( Dates::dayNumber( 1948, 5, 14 ) ), 5708, 9, 5 );

    checkDate( "Chinese new year 2027", chinese( Dates::dayNumber( 2027, 2, 6 ) ), 2027, 1, 1 );
    checkDate( "Chinese new year's eve 2027", chinese( Dates::dayNumber( 2027, 2, 5 ) ), 2026, 12, 29 );
    checkDate( "Chinese new year 2025", chinese( Dates::dayNumber( 2025, 1, 29 ) ), 2025, 1, 1 );
    checkDate( "Mid-autumn 2025, after leap 6", chinese( Dates::dayNumber( 2025, 10, 6 ) ), 2025, 8, 15 );
    checkDate( "Leap 6 of 2025", chinese( Dates::dayNumber( 2025, 7, 25 ) ), 2025, 6, 1 );
    check( "Leap 6 is marked", chinese( Dates::dayNumber( 2025, 7, 25 ) ).leap, true );
    check( "Month 7 is not", chinese( Dates::dayNumber( 2025, 8, 23 ) ).leap, false );
    checkDate( "Leap 11 of 2033", chinese( Dates::dayNumber( 2033, 12, 22 ) ), 2033, 11, 1 );
    check( "Leap 11 is marked", chinese( Dates::dayNumber( 2033, 12, 22 ) ).leap, true );
    Calendars::Date date = {};
    check( "Chinese, before the table", Calendars::chinese( Dates::dayNumber( 2019, 2, 4 ), date ), false );
    check( "Chinese, 2060", Calendars::chinese( Dates::dayNumber( 2060, 12, 31 ), date ), true );
    check( "Chinese, after the table", Calendars::chinese( Dates::dayNumber( 2061, 3, 1 ), date ), false );

    checkDate( "Indian 1 Chaitra", Calendars::indian( Dates::dayNumber( 2027, 3, 22 ) ), 1949, 1, 1 );
    checkDate( "Indian 1 Chaitra, leap", Calendars::indian( Dates::dayNumber( 2028, 3, 21 ) ), 1950, 1, 1 );
    checkDate( "Indian last day", Calendars::indian( Dates::dayNumber( 2027, 3, 21 ) ), 1948, 12, 30 );
    checkDate( "Ethiopian new year 2019", Calendars::ethiopian( Dates::dayNumber( 2026, 9, 11 ) ), 2019, 1, 1 );
    checkDate( "Ethiopian new year 2016", Calendars::ethiopian( Dates::dayNumber( 2023, 9, 12 ) ), 2016, 1, 1 );
    checkDate( "Ethiopian 6 Pagume", Calendars::ethiopian( Dates::dayNumber( 2023, 9, 11 ) ), 2015, 13, 6 );
}

// Every calendar goes on day by day: the next day of the month, else the first of another month.
static void continuityTest()
{
    const char *names[6] = { "Rumi runs", "Persian runs", "Hebrew runs", "Indian runs", "Ethiopian runs", "Chinese runs" };
    Calendars::Date before[6] = {};
    int gaps[6] = {};
    int hebrewYearStart = 0;
    const int start = Dates::dayNumber( 2019, 2, 5 );
    const int end = Dates::dayNumber( 2060, 12, 31 );
    for ( int day = start; day <= end; ++day ) {
        const Calendars::Date dates[6] = { Calendars::rumi( day ), Calendars::persian( day ), Calendars::hebrew( day ),
                                           Calendars::indian( day ), Calendars::ethiopian( day ), chinese( day ) };
        for ( int i = 0; i < 6; ++i ) {
            const bool next = dates[i].day == before[i].day + 1 && dates[i].month == before[i].month;
            const bool first = dates[i].day == 1 && before[i].day >= ( i == 0 ? 28 : ( i == 4 && before[i].month == 13 ? 5 : 29 ) );
            gaps[i] += day == start || next || first ? 0 : 1;
            before[i] = dates[i];
        }
        if ( dates[2].month == 1 && dates[2].day == 1 ) {
            const int length = day - hebrewYearStart;
            if ( hebrewYearStart > 0 ) {
                check( "Hebrew year length", ( length >= 353 && length <= 355 ) || ( length >= 383 && length <= 385 ), true );
            }
            hebrewYearStart = day;
        }
    }
    for ( int i = 0; i < 6; ++i ) {
        check( names[i], gaps[i], 0 );
    }
}

static void animalTests()
{
    enum { Rat, Ox, Tiger, Rabbit, Dragon, Snake, Horse, Sheep, Monkey, Rooster, Dog, Pig };
    check( "2026 the Horse", Calendars::yearAnimal( 2026 ), Horse );
    check( "2026 fire", Calendars::yearElement( 2026 ), 1 );
    check( "2027 fire", Calendars::yearElement( 2027 ), 1 );
    check( "2028 earth", Calendars::yearElement( 2028 ), 2 );
    check( "2020 metal", Calendars::yearElement( 2020 ), 3 );
    check( "1923 water", Calendars::yearElement( 1923 ), 4 );
    check( "1923 the Pig", Calendars::yearAnimal( 1923 ), Pig );
    check( "old, 21 December", Calendars::oldTurkicAnimal( Dates::dayNumber( 2026, 12, 21 ) ), Horse );
    check( "old, 22 December", Calendars::oldTurkicAnimal( Dates::dayNumber( 2026, 12, 22 ) ), Sheep );
    check( "new, 22 December", Calendars::newTurkicAnimal( Dates::dayNumber( 2026, 12, 22 ) ), Horse );
    check( "new, 20 March", Calendars::newTurkicAnimal( Dates::dayNumber( 2027, 3, 20 ) ), Horse );
    check( "new, 21 March", Calendars::newTurkicAnimal( Dates::dayNumber( 2027, 3, 21 ) ), Sheep );
    check( "22:59 the Pig", Calendars::doubleHour( 22 * 60 + 59 ), Pig );
    check( "23:00 the Rat", Calendars::doubleHour( 23 * 60 ), Rat );
    check( "00:59 the Rat", Calendars::doubleHour( 59 ), Rat );
    check( "01:00 the Ox", Calendars::doubleHour( 60 ), Ox );
    check( "noon the Horse", Calendars::doubleHour( 720 ), Horse );
    check( "19:19 the Dog", Calendars::doubleHour( 19 * 60 + 19 ), Dog );
}

static void folkTests()
{
    const int winter = Dates::dayNumber( 2026, 12, 26 );
    Calendars::FolkEntry half = Calendars::halfYear( winter );
    check( "26 December: Kasim", half.item, Calendars::KasimDays );
    check( "26 December: day 49", half.passed, 49 );
    checkDate( "26 December: 13 Karakis", Calendars::oldMonth( winter ), 2026, 12, 13 );
    Calendars::FolkEntry entries[Calendars::FolkItemCount];
    int count = Calendars::folk( winter, entries, 6 );
    check( "six entries", count, 6 );
    const int items[6] = { Calendars::Zemheri, Calendars::Hamsin, Calendars::CemreAir, Calendars::CemreWater, Calendars::Storks,
                           Calendars::CemreEarth };
    const int left[6] = { -4, 36, 56, 63, 64, 70 };
    for ( int i = 0; i < 6; ++i ) {
        check( "winter: the item", entries[i].item, items[i] );
        check( "winter: days left", entries[i].firstDay - winter, left[i] );
        check( "winter: running", entries[i].passed, i == 0 ? 5 : 0 );
    }
    check( "zemheri has 40 days", entries[0].length, 40 );
    check( "hamsin has 50 days", entries[1].length, 50 );
    // The almanacs' count of the Kasim days: the cemres on 105, 112 and 119.
    check( "Kasim 105", Calendars::halfYear( Dates::dayNumber( 2027, 2, 20 ) ).passed, 105 );
    check( "Kasim 119", Calendars::halfYear( Dates::dayNumber( 2027, 3, 6 ) ).passed, 119 );
    check( "5 May: Kasim 179", Calendars::halfYear( Dates::dayNumber( 2027, 5, 5 ) ).passed, 179 );
    half = Calendars::halfYear( Dates::dayNumber( 2027, 5, 6 ) );
    check( "6 May: Hizir", half.item, Calendars::HizirDays );
    check( "6 May: day 1", half.passed, 1 );
    check( "Hizir has 186 days", half.length, 186 );
    const int summer = Dates::dayNumber( 2026, 6, 21 );
    check( "21 June: Hizir 47", Calendars::halfYear( summer ).passed, 47 );
    checkDate( "21 June: 8 Kiraz", Calendars::oldMonth( summer ), 2026, 6, 8 );
    Calendars::folk( summer, entries, 6 );
    check( "the solstice today", entries[0].item == Calendars::SummerSolstice && entries[0].passed == 1, true );
    check( "then the dog days", entries[1].item, Calendars::DogDays );
    check( "then the vintage", entries[2].item, Calendars::Vintage );
    check( "then Kasim", entries[3].item, Calendars::KasimDays );
    // Every day of four years: in order, nothing that has ended, today's day inside the period.
    for ( int day = summer; day < summer + 1461; ++day ) {
        count = Calendars::folk( day, entries, Calendars::FolkItemCount );
        bool good = count == Calendars::FolkItemCount - 1 - ( Calendars::halfYear( day ).item == Calendars::KasimDays ? 1 : 0 );
        for ( int i = 0; i < count; ++i ) {
            good = good && ( i == 0 || entries[i].firstDay >= entries[i - 1].firstDay ) &&
                   entries[i].firstDay + entries[i].length > day && entries[i].firstDay <= day + 366 &&
                   entries[i].passed == ( entries[i].firstDay <= day ? day - entries[i].firstDay + 1 : 0 );
        }
        if ( !good ) {
            check( "folk entries of a day", day, 0 );
        }
    }
}

static int letters( const char *text )
{
    int count = 0;
    for ( ; *text != '\0'; ++text ) {
        count += ( *text & 0xC0 ) != 0x80 ? 1 : 0;
    }
    return count;
}

// The page's rows: the calendar's name and its date keep a gap, every day of fifteen years, in both languages.
static void widthTests()
{
    char text[64];
    int longest = 0;
    for ( int language = 0; language < 2; ++language ) {
        Language::set( language );
        for ( int day = Dates::dayNumber( 2026, 12, 26 ); day < Dates::dayNumber( 2041, 12, 26 ); ++day ) {
            const Calendars::Date dates[4] = { Calendars::persian( day ), Calendars::hebrew( day ), Calendars::indian( day ),
                                               Calendars::ethiopian( day ) };
            const Language::Text rows[4] = { Language::CalendarIran, Language::CalendarHebrew, Language::CalendarIndian,
                                             Language::CalendarEthiopian };
            const Language::MonthNames names[4] = { Language::PersianMonths, Language::HebrewMonths, Language::IndianMonths,
                                                    Language::EthiopianMonths };
            for ( int i = 0; i < 4; ++i ) {
                Language::calendarDate( text, sizeof( text ), Language::text( rows[i] ), names[i], dates[i].day, dates[i].month, dates[i].year );
                const int length = letters( Language::text( rows[i] ) ) + letters( text );
                longest = length > longest ? length : longest;
            }
            Calendars::Date chinese = {};
            Calendars::chinese( day, chinese );
            snprintf( text, sizeof( text ), Language::text( chinese.leap ? Language::ChineseLeapFmt : Language::ChineseDateFmt ),
                      chinese.month, chinese.day );
            const int length = letters( Language::text( Language::CalendarChinese ) ) + letters( text );
            longest = length > longest ? length : longest;
        }
        for ( int month = 1; month <= 12; ++month ) {
            Language::calendarDate( text, sizeof( text ), Language::text( Language::CalendarHijri ), Language::HijriMonths, 29, month, 1450 );
            const int length = letters( Language::text( Language::CalendarHijri ) ) + letters( text );
            longest = length > longest ? length : longest;
        }
        for ( int planet = 1; planet <= 7; ++planet ) {
            snprintf( text, sizeof( text ), Language::text( Language::DayHourFmt ), 12 );
            const int length = letters( text ) + letters( Language::planet( planet ) ) + 6;
            longest = length > longest ? length : longest;
        }
        // The middle of the animals' ring: 206 px of 11 px a letter.
        int ring = 0;
        for ( int animal = 0; animal < 12; ++animal ) {
            const int turkic = letters( Language::text( Language::TurkicOldRow ) ) + letters( Language::yearAnimal( animal ) );
            ring = turkic > ring ? turkic : ring;
            for ( int element = 0; element < 5; ++element ) {
                Language::elementAnimal( text, sizeof( text ), element, animal );
                const int length = letters( Language::text( Language::CalendarChinese ) ) + letters( text );
                ring = length > ring ? length : ring;
            }
        }
        check( "the ring's rows fit", ring <= 18, true );
    }
    check( "the rows fit", longest <= Language::CalendarRowLetters, true );
    Language::set( 0 );
    Language::calendarDate( text, sizeof( text ), "Ethiopia", Language::EthiopianMonths, 10, 1, 2020 );
    check( "a month is cut", strcmp( text, "10 Meske. 2020" ), 0 );
    Language::set( 1 );
    Language::calendarDate( text, sizeof( text ), "Etiyopya--", Language::PersianMonths, 10, 6, 1405 );
    check( "a month is cut at a letter", strcmp( text, "10 Şeh. 1405" ), 0 );
}

int main()
{
    dateTests();
    continuityTest();
    animalTests();
    folkTests();
    widthTests();
    printf( "Calendars: %d checks, %d failures\n", s_checks, s_failures );
    return s_failures == 0 ? 0 : 1;
}
