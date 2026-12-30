#include "ComputeTimes.h"

#include <cstdio>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_timer.h"

#include "Alarms.h"
#include "Almanac.h"
#include "Astronomy.h"
#include "Dates.h"
#include "FaceTable.h"
#include "Hijri.h"
#include "Observing.h"
#include "Planets.h"
#include "Sky.h"
#include "Tonight.h"
#include "Zones.h"

// Istanbul, 29 December 2026, 21:00.
static const Astronomy::Observer s_observer = { 41.01, 28.95 };
static const int s_offset = 180;
static const int64_t s_dayS = 86400;
static int s_day;
static int64_t s_midnight;
static int64_t s_now;
static Sky::Day s_sky;
static FaceTable s_table;
static Tonight::Night s_night;
// Where the results go, so that the compiler does not leave a computation out.
static volatile double s_sink;

struct Computation
{
    const char *name;
    void ( *run )();
};

static void alarmNext( uint8_t event )
{
    Alarms::Definition alarm = {};
    alarm.kind = Alarms::SkyEvent;
    alarm.event = event;
    alarm.on = true;
    const Alarms::Place place = { s_observer, { s_offset, { 0, 0 }, { 0, 0 } }, 17 };
    s_sink = static_cast<double>( Alarms::next( alarm, s_now, place ) );
}

static const Computation s_computations[] = {
    { "Sun's position", [] { s_sink = Astronomy::sunPosition( s_now, s_observer ).altitude; } },
    { "Moon's position", [] { s_sink = Astronomy::moonPosition( s_now, s_observer ).altitude; } },
    { "Sun's day", [] { s_sink = Astronomy::sunDay( s_midnight, s_observer ).noonAltitude; } },
    { "Moon's day", [] { s_sink = Astronomy::moonDay( s_midnight, s_observer ).rising.time; } },
    { "Moon's phase", [] { s_sink = Astronomy::moonPhase( s_now ).illumination; } },
    { "Next season", [] { int season = 0; s_sink = Astronomy::nextSeason( s_now, season ); } },
    { "Moon's transit", [] { int64_t transit = 0; s_sink = Almanac::meridianPassage( Almanac::Moon, s_midnight, s_observer.longitude, transit ); } },
    { "Prayer times", [] { s_sink = Sky::prayerTimes( s_day, s_observer ).times[0]; } },
    { "Hijri date, Diyanet", [] { s_sink = Hijri::date( s_day, s_offset, s_observer, Hijri::Diyanet ).day; } },
    { "Hijri date, crescent", [] { s_sink = Hijri::date( s_day, s_offset, s_observer, Hijri::LocalCrescent ).day; } },
    { "Hijri month, Diyanet", [] { s_sink = Hijri::month( s_day, s_offset, s_observer, Hijri::Diyanet ).length; } },
    { "Crescent", [] { s_sink = Hijri::crescent( s_day, s_offset, s_observer ).v; } },
    { "Sky day, bodies", [] { s_sink = Sky::computeBodies( s_day, s_offset, s_observer, 17 ).sunsetBefore.time; } },
    { "Sky day, whole", [] { s_sink = Sky::computeDay( s_day, s_offset, s_observer, Hijri::Diyanet, 17 ).darkEnd; } },
    { "Sky now", [] { s_sink = Sky::computeNow( s_now, s_sky, s_observer ).sun.altitude; } },
    { "Face table, build", [] { s_table.build( s_sky, s_offset, s_observer, 17 ); s_sink = s_table.count; } },
    { "Face table, new day", [] { s_table.eventsDay = 0; s_table.follow( s_day, s_offset, s_observer, 17 ); s_sink = s_table.count; } },
    { "Tonight's night", [] { s_night = {}; Tonight::follow( s_night, s_now, s_observer ); s_sink = s_night.start; } },
    { "Observing night", [] { s_sink = Observing::night( s_midnight + s_dayS / 2, s_observer ).dusk; } },
    { "Milky Way, night", [] { s_sink = Observing::milkyWay( s_midnight + s_dayS / 2, s_observer ).upStart; } },
    { "Milky Way, next", [] { int64_t noon = 0; s_sink = Observing::nextMilkyWayNight( s_midnight + s_dayS / 2, 120, s_observer, noon ); } },
    { "Planets' day", [] { s_sink = Planets::day( s_midnight, s_observer ).riseSet[0].rising.time; } },
    { "A planet's position", [] { s_sink = Planets::position( Planets::Jupiter, s_now, s_observer ).altitude; } },
    { "Alarm, sunrise", [] { alarmNext( Alarms::Sunrise ); } },
    { "Alarm, moonrise", [] { alarmNext( Alarms::Moonrise ); } },
    { "Alarm, imsak", [] { alarmNext( Alarms::Imsak ); } },
};

static void measure( void * )
{
    s_day = Dates::dayNumber( 2026, 12, 29 );
    s_midnight = static_cast<int64_t>( s_day ) * s_dayS - s_offset * 60;
    s_now = s_midnight + 21 * 3600;
    s_sky = Sky::computeDay( s_day, s_offset, s_observer, Hijri::Diyanet, 17 );
    const int count = sizeof( s_computations ) / sizeof( s_computations[0] );
    for ( int i = 0; i < count; ++i ) {
        // The shortest of some runs: the others were interrupted by the display's task.
        int64_t best = INT64_MAX;
        for ( int run = 0; run < 5; ++run ) {
            const int64_t start = esp_timer_get_time();
            s_computations[i].run();
            const int64_t us = esp_timer_get_time() - start;
            best = us < best ? us : best;
            vTaskDelay( 2 );
        }
        printf( "TIME %-22s %8lld us\n", s_computations[i].name, static_cast<long long>( best ) );
    }
    printf( "TIME END, %u bytes of the stack never used\n", static_cast<unsigned>( uxTaskGetStackHighWaterMark( nullptr ) ) );
    vTaskDelete( nullptr );
}

void ComputeTimes::print()
{
    xTaskCreate( measure, "times", 12288, nullptr, 2, nullptr );
}
