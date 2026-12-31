#include "FaceTable.h"

#include "Almanac.h"

#include <cstdio>

static const int64_t s_dayS = 86400;

static void add( FaceTable &table, int64_t time, uint8_t kind )
{
    if ( table.count >= FaceTable::MaxEvents ) {
        return;
    }
    // In time order: few events, insertion is enough.
    int at = table.count;
    while ( at > 0 && table.events[at - 1].time > time ) {
        table.events[at] = table.events[at - 1];
        --at;
    }
    table.events[at] = { time, kind };
    ++table.count;
}

static void addDay( FaceTable &table, const Astronomy::Crossings &riseSet, const Sky::PrayerTimes &prayers )
{
    if ( riseSet.rising.occurs ) {
        add( table, riseSet.rising.time, FaceTable::SunriseEvent );
    }
    if ( riseSet.setting.occurs ) {
        add( table, riseSet.setting.time, FaceTable::SunsetEvent );
    }
    for ( int i = 0; i < Sky::PrayerCount; ++i ) {
        if ( prayers.valid[i] ) {
            add( table, prayers.times[i], static_cast<uint8_t>( FaceTable::PrayerEvent + i ) );
        }
    }
}

void FaceTable::build( const Sky::Day &today, int utcOffsetMinutes, const Astronomy::Observer &observer, int ishaAngle )
{
    ( void ) utcOffsetMinutes;
    count = 0;
    eventsDay = today.day;
    localDay = today.day;
    validUntil = today.localMidnight + 2 * s_dayS;
    hijriDay = today.hijri.day;
    hijriMonth = today.hijri.month;
    hijriYear = today.hijri.year;
    hijriNext = today.hijriNext;
    addDay( *this, today.sun.riseSet, today.prayers );
    addDay( *this, Astronomy::sunCrossings( today.localMidnight + s_dayS, observer, Astronomy::SunRiseSet ),
            Sky::prayerTimes( today.day + 1, observer, ishaAngle ) );
}

bool FaceTable::follow( int day, int utcOffsetMinutes, const Astronomy::Observer &observer, int ishaAngle )
{
    if ( day == eventsDay ) {
        return false;
    }
    count = 0;
    eventsDay = day;
    const int64_t localMidnight = static_cast<int64_t>( day ) * s_dayS - static_cast<int64_t>( utcOffsetMinutes ) * 60;
    validUntil = localMidnight + 2 * s_dayS;
    for ( int i = 0; i < 2; ++i ) {
        addDay( *this, Astronomy::sunCrossings( localMidnight + i * s_dayS, observer, Astronomy::SunRiseSet ),
                Sky::prayerTimes( day + i, observer, ishaAngle ) );
    }
    // The tide's transits for the new day (Sky::computeDay's rule), so that
    // an always-on face kept for days still shows it.
    for ( int i = 0; i < Tide::TransitCount; ++i ) {
        int64_t transit = 0;
        moonTransits[i] = Almanac::meridianPassage( Almanac::Moon, localMidnight + ( i - 1 ) * s_dayS,
                                                    observer.longitude, transit )
                              ? transit
                              : 0;
    }
    // The Hijri date moves on as far as it is certain (Hijri::dayAfter).
    if ( day < localDay ) {
        hijriDay = 0;
        hijriNext.day = 0;
    }
    while ( localDay < day && hijriDay > 0 ) {
        hijriDay = hijriNext.day;
        hijriMonth = hijriNext.month;
        hijriYear = hijriNext.year;
        hijriNext = Hijri::dayAfter( hijriNext );
        ++localDay;
    }
    localDay = day;
    return true;
}

// Today's sunset, in seconds of the local day; -1: none, or after midnight.
static int sunsetSecond( const FaceTable &table, int today )
{
    const int64_t midnight = table.validUntil + static_cast<int64_t>( today - table.eventsDay - 2 ) * s_dayS;
    for ( int i = 0; i < table.count; ++i ) {
        const int64_t second = table.events[i].time - midnight;
        if ( table.events[i].kind == FaceTable::SunsetEvent && second >= s_dayS / 2 && second < s_dayS ) {
            return static_cast<int>( second );
        }
    }
    return -1;
}

bool FaceTable::hijriEvening( int today, int64_t now ) const
{
    const int sunset = hijriFromSunset ? sunsetSecond( *this, today ) : -1;
    const int64_t midnight = validUntil + static_cast<int64_t>( today - eventsDay - 2 ) * s_dayS;
    return sunset >= 0 && now - midnight >= sunset;
}

bool FaceTable::hijri( int today, int64_t now, Hijri::Date &date, int &second ) const
{
    if ( hijriMonth <= 0 || today < localDay ) {
        return false;
    }
    const bool evening = hijriEvening( today, now );
    date = { hijriYear, hijriMonth, hijriDay };
    const int days = today - localDay + ( evening ? 1 : 0 );
    for ( int i = 0; i < days && date.day > 0; ++i ) {
        date = i == 0 ? hijriNext : Hijri::dayAfter( date );
    }
    // Today's sunset stands for yesterday's: a couple of minutes off.
    const int sunset = hijriFromSunset ? sunsetSecond( *this, today ) : -1;
    const int64_t midnight = validUntil + static_cast<int64_t>( today - eventsDay - 2 ) * s_dayS;
    second = static_cast<int>( now - midnight );
    if ( sunset >= 0 ) {
        second += evening ? -sunset : static_cast<int>( s_dayS ) - sunset;
    }
    return true;
}

void FaceTable::setCounter( int index, const char *name, int day, int savedDay )
{
    if ( index < 0 || index >= CounterCount ) {
        return;
    }
    snprintf( counterNames[index], NameLength, "%s", name );
    counterDays[index] = day;
    counterSavedDays[index] = savedDay;
}

void FaceTable::setCity( int index, const char *name, const Zone &zone )
{
    if ( index < 0 || index >= CityCount ) {
        return;
    }
    snprintf( cityNames[index], NameLength, "%s", name );
    cityZones[index] = zone;
}

bool FaceTable::next( int64_t now, bool prayer, Event &event ) const
{
    if ( now >= validUntil ) {
        return false;
    }
    for ( int i = 0; i < count; ++i ) {
        const bool isPrayer = events[i].kind >= PrayerEvent;
        if ( events[i].time > now && isPrayer == prayer ) {
            event = events[i];
            return true;
        }
    }
    return false;
}

Tide::State FaceTable::tide( int64_t now, const TideLevels *levels ) const
{
    const Tide::State state = levels != nullptr ? levels->at( now ) : Tide::State {};
    return state.valid ? state : Tide::at( moonTransits, tideInterval, now );
}

void FaceTable::setTide( const Sky::Day &day, int intervalMinutes, bool located )
{
    for ( int i = 0; i < Tide::TransitCount; ++i ) {
        moonTransits[i] = day.moonTransits[i];
    }
    tideInterval = static_cast<int16_t>( located ? intervalMinutes : Tide::Off );
}
