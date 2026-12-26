#pragma once

#include <cstdint>

// The dates of the Calendar page (docs/sources.md): one day in several calendars, the animals of the
// years and hours, and the folk calendar of Anatolia. Plain C++ like Dates, for the host tests; days
// are local day numbers (days since 1970-01-01).
class Calendars
{
public:
    struct Date
    {
        int year;
        int month;  // from 1
        int day;
        bool leap;  // the Chinese leap month; the Hebrew year has 13 months
    };

    // The Julian calendar, its year 584 less and changing on 1 March, as wall calendars give it.
    static Date rumi( int day );
    // The solar Hijri calendar of Iran, by the 33-year cycle that the true equinoxes in Tehran follow
    // from 1800 to 2100.
    static Date persian( int day );
    // Months from Tishri: 1 Tishri ... 6 Adar (Adar I in a leap year), 7 Adar II (leap years only), 8
    // Nisan ... 13 Elul. The day that begins at the sunset before `day`.
    static Date hebrew( int day );
    static Date indian( int day );     // the Saka calendar, months from Chaitra
    static Date ethiopian( int day );  // months from Meskerem, the 13th of 5 or 6 days
    // `year`: the Gregorian year in which it began. False outside the table (2019 to 2060).
    static bool chinese( int day, Date &date );
    // The Julian day number: days begin at noon UTC.
    static int julianDay( int64_t unixTime );

    // The twelve animals, 0 the Rat. The Turkic year began on 22 December (older) and on 21 March.
    static int oldTurkicAnimal( int day );
    static int newTurkicAnimal( int day );
    static int yearAnimal( int year );
    // The Chinese element of a year: 0 wood, 1 fire, 2 earth, 3 metal, 4 water.
    static int yearElement( int year );
    // The double hour's animal: the Rat's from 23 to 1.
    static int doubleHour( int minuteOfDay );

    // The folk calendar.
    enum FolkItem
    {
        HizirDays,
        KasimDays,
        SummerSolstice,
        DogDays,  // eyyam-i bahur
        Vintage,
        PastirmaSummer,
        Zemheri,
        Hamsin,
        CemreAir,
        CemreWater,
        Storks,
        CemreEarth,
        VinePruning,
        KocakariCold,
        Nowruz,
        SittiSevir,
        Hidirellez,
        FolkItemCount
    };
    struct FolkEntry
    {
        int item;
        int firstDay;  // its local day
        int length;    // days, 1: a single day
        int passed;    // today's day of it from 1, 0: still to come
    };
    // The half of the year (HizirDays or KasimDays) and today's day of it.
    static FolkEntry halfYear( int day );
    // The other items: those that hold `day` first, then the next ones, a year ahead at most (the next
    // half of the year among them). Returns how many were written.
    static int folk( int day, FolkEntry entries[], int maxCount );
    // The old names' month, which begins on the 14th (1 on 14 January: Zemheri), and its day.
    static Date oldMonth( int day );
};
