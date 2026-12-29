// Host test of main/Tonight.cpp, Seeing.cpp, SevenTimer.cpp and StarSymbol.cpp. Build and run: sh tests/run_host_tests.sh
// seven_timer_answer.json: the answer for 51.5 N 0.0 E of 2026-12-29 (the watch's own question).

#include <cmath>
#include <cstdio>
#include <cstring>

#include "Dates.h"
#include "SevenTimer.h"
#include "StarSymbol.h"
#include "Tonight.h"

static int s_checks = 0;
static int s_failures = 0;

static void check( const char *name, long long value, long long expected, long long tolerance = 0 )
{
    ++s_checks;
    if ( value < expected - tolerance || value > expected + tolerance ) {
        printf( "FAIL %s: %lld, expected %lld\n", name, value, expected );
        ++s_failures;
    }
}

static int64_t at( int year, int month, int day, int hour, int minute )
{
    return Dates::dayNumber( year, month, day ) * 86400LL + hour * 3600 + minute * 60;
}

static bool parse( const char *text, int length, int piece, Seeing &seeing )
{
    SevenTimer parser( seeing );
    for ( int i = 0; i < length; i += piece ) {
        parser.feed( text + i, length - i < piece ? length - i : piece );
    }
    return parser.complete();
}

// 49 hours from `first` with `cloud` percent.
static Weather cloudy( int64_t first, uint8_t cloud )
{
    Weather weather = {};
    weather.clear();
    weather.takenAt = first;
    weather.firstHour = first / 3600 * 3600;
    weather.hourCount = Weather::HourCount;
    for ( int i = 0; i < Weather::HourCount; ++i ) {
        weather.hours[i].cloud = cloud;
    }
    return weather;
}

static void setClouds( Weather &weather, int64_t from, int hours, uint8_t cloud )
{
    for ( int i = 0; i < hours; ++i ) {
        weather.hours[( from - weather.firstHour ) / 3600 + i].cloud = cloud;
    }
}

int main( int argc, char **argv )
{
    static char text[8192] = {};
    FILE *file = argc > 1 ? fopen( argv[1], "r" ) : nullptr;
    const int length = file != nullptr ? static_cast<int>( fread( text, 1, sizeof( text ) - 1, file ) ) : 0;
    if ( file != nullptr ) {
        fclose( file );
    }
    Seeing seeing = {};
    const int pieces[3] = { 8192, 256, 1 };
    for ( int i = 0; i < 3; ++i ) {
        check( "answer complete", parse( text, length, pieces[i], seeing ), 1 );
        check( "steps", seeing.count, 24 );
        check( "3 hours", seeing.stepHours, 3 );
        check( "first step", seeing.firstStep, at( 2026, 12, 29, 15, 0 ) );
        check( "seeing 6 is fair", seeing.steps[0].seeing, Seeing::Fair );
        check( "transparency 7 is poor", seeing.steps[0].transparency, Seeing::Poor );
    }
    check( "cut answer refused", parse( text, length - 10, 256, seeing ), 0 );
    const char *other = "{ \"dataseries\": [ { \"seeing\": 1, \"wind10m\": { \"speed\": 3 }, \"timepoint\": 6 },"
                        " { \"timepoint\": 12, \"transparency\": -9999, \"seeing\": 8, \"new\": \"a \\\" b\" } ], \"init\": \"2026122918\" }";
    check( "another order and step", parse( other, static_cast<int>( strlen( other ) ), 5, seeing ), 1 );
    check( "its step", seeing.stepHours, 6 );
    check( "its first step", seeing.firstStep, at( 2026, 12, 30, 0, 0 ) );
    check( "seeing 1 is excellent", seeing.steps[0].seeing, Seeing::Excellent );
    check( "missing", seeing.steps[0].transparency, Seeing::Unknown );
    check( "-9999 is unknown", seeing.steps[1].transparency, Seeing::Unknown );
    const int64_t taken = at( 2026, 12, 29, 20, 0 );
    seeing.takenAt = taken;
    check( "nearest step", seeing.at( at( 2026, 12, 30, 8, 59 ), taken ).seeing, Seeing::Poor );
    check( "before the first", seeing.at( at( 2026, 12, 29, 20, 0 ), taken ).seeing, Seeing::Unknown );
    check( "past the last", seeing.at( at( 2026, 12, 30, 15, 0 ), taken ).seeing, Seeing::Unknown );
    check( "too old", seeing.at( at( 2026, 12, 30, 0, 0 ), taken + 49 * 3600 ).seeing, Seeing::Unknown );
    char url[200];
    check( "question", SevenTimer::url( -334, -706, url, sizeof( url ) ) > 0 && strstr( url, "lon=-70.6&lat=-33.4&" ) != nullptr, 1 );
    check( "question too long", SevenTimer::url( 0, 0, url, 40 ), 0 );

    // Istanbul, UTC+3: dark from 19:23 to 06:50, moonrise 21:23 UTC (the mock-up's values).
    const Astronomy::Observer istanbul = { 41.0082, 28.9784 };
    Tonight::Data data = {};
    int64_t now = at( 2026, 12, 29, 16, 15 );
    check( "computed", Tonight::follow( data.night, now, istanbul ), 1 );
    check( "kept", Tonight::follow( data.night, now + 60, istanbul ), 0 );
    check( "dark", data.night.dark, 1 );
    check( "dusk", data.night.start, at( 2026, 12, 29, 16, 23 ), 120 );
    check( "dawn", data.night.end, at( 2026, 12, 30, 3, 50 ), 120 );
    check( "Moon rises", data.night.moon, Tonight::MoonRises );
    check( "moonrise", data.night.moonTime, at( 2026, 12, 29, 21, 23 ), 120 );
    check( "Moon's light", data.night.moonPercent, 59, 2 );
    check( "past midnight the same night", Tonight::follow( data.night, at( 2026, 12, 30, 3, 0 ), istanbul ), 0 );
    check( "past dawn the next", Tonight::follow( data.night, at( 2026, 12, 30, 4, 0 ), istanbul ), 1 );
    check( "its dusk", data.night.start, at( 2026, 12, 30, 16, 24 ), 120 );
    check( "kept until it", Tonight::follow( data.night, at( 2026, 12, 30, 12, 0 ), istanbul ), 0 );
    check( "another place", Tonight::follow( data.night, now, { 40.0, 28.9784 } ), 1 );
    Tonight::follow( data.night, now, istanbul );

    // The verdicts.
    data.seeing.clear();
    Weather weather = cloudy( now, 80 );
    Tonight::Forecast forecast = Tonight::judge( data, &weather, now );
    check( "clouded over", forecast.verdict, Tonight::Unsuitable );
    check( "no clear time", forecast.clearStart, 0 );
    check( "from 18", forecast.firstCell, at( 2026, 12, 29, 15, 0 ) );
    check( "to 07", forecast.cellCount, 14 );
    check( "the hour before the forecast", forecast.clouds[0], Weather::Unknown );
    check( "its first hour", forecast.clouds[1], 80 );
    setClouds( weather, at( 2026, 12, 30, 1, 0 ), 2, 10 );
    forecast = Tonight::judge( data, &weather, now );
    check( "two clear hours", forecast.verdict, Tonight::Partly );
    check( "from 04", forecast.clearStart, at( 2026, 12, 30, 1, 0 ) );
    check( "to 06", forecast.clearEnd, at( 2026, 12, 30, 3, 0 ) );
    setClouds( weather, at( 2026, 12, 29, 22, 0 ), 4, 25 );
    forecast = Tonight::judge( data, &weather, now );
    check( "five clear hours", forecast.verdict, Tonight::Suitable );
    data.seeing.takenAt = now;
    data.seeing.firstStep = at( 2026, 12, 29, 15, 0 );
    data.seeing.stepHours = 3;
    data.seeing.count = Seeing::StepCount;
    for ( int i = 0; i < Seeing::StepCount; ++i ) {
        data.seeing.steps[i] = { Seeing::Poor, Seeing::Good };
    }
    forecast = Tonight::judge( data, &weather, now );
    check( "poor seeing", forecast.verdict, Tonight::Partly );
    check( "transparency", forecast.air.transparency, Seeing::Good );
    data.seeing.latitude = 5;
    check( "another place's seeing", Tonight::judge( data, &weather, now ).verdict, Tonight::Suitable );
    // Clear hours that are over do not count, nor those by daylight.
    check( "over", Tonight::judge( data, &weather, at( 2026, 12, 30, 3, 10 ) ).verdict, Tonight::Unsuitable );
    Weather day = cloudy( now, 90 );
    setClouds( day, at( 2026, 12, 30, 5, 0 ), 8, 0 );
    check( "clear by day", Tonight::judge( data, &day, now ).verdict, Tonight::Unsuitable );
    check( "without a forecast", Tonight::judge( data, nullptr, now ).verdict, Tonight::NoVerdict );
    check( "an old one", Tonight::judge( data, &weather, now + 40 * 3600 ).verdict, Tonight::NoVerdict );

    // High latitudes: no darkness, no night at all, a polar night.
    now = at( 2026, 6, 21, 18, 0 );
    Weather clear = cloudy( now, 0 );
    Tonight::follow( data.night, now, { 55.0, 0.0 } );
    check( "summer: no darkness", data.night.dark, 0 );
    check( "but dusk", data.night.usable, 1 );
    check( "at most partly", Tonight::judge( data, &clear, now ).verdict, Tonight::Partly );
    Tonight::follow( data.night, now, { 69.6, 18.9 } );
    check( "midnight Sun", Tonight::judge( data, &clear, now ).verdict, Tonight::Unsuitable );
    check( "its Moon and cells", Tonight::judge( data, &clear, now ).cellCount <= Tonight::MaxCells, 1 );
    now = at( 2026, 12, 21, 18, 0 );
    clear = cloudy( now, 0 );
    Tonight::follow( data.night, now, { 88.0, 0.0 } );
    forecast = Tonight::judge( data, &clear, now );
    check( "polar night", data.night.end - data.night.start, 86400 );
    check( "its cells", forecast.cellCount <= Tonight::MaxCells, 1 );
    check( "suitable", forecast.verdict, Tonight::Suitable );
    // Around the world and the year: always a night that ends after now, within two days.
    bool good = true;
    for ( int latitude = -90; latitude <= 90; latitude += 15 ) {
        for ( int longitude = -180; longitude <= 180; longitude += 45 ) {
            for ( int hour = 0; hour < 365 * 24; hour += 1021 ) {
                const int64_t when = at( 2026, 1, 1, 0, 0 ) + hour * 3600LL;
                Tonight::Night night = {};
                Tonight::follow( night, when, { static_cast<double>( latitude ), static_cast<double>( longitude ) } );
                good = good && night.end > when && night.end - when < 2 * 86400 && !Tonight::follow( night, when, { static_cast<double>( latitude ), static_cast<double>( longitude ) } );
            }
        }
    }
    check( "everywhere", good, 1 );

    // The star: symmetric, its half ends in the middle.
    float from[2];
    float to[2];
    check( "one stretch in the middle", StarSymbol::row( 20, 0, false, from, to ), 1 );
    check( "symmetric", std::fabs( from[0] + to[0] ) < 0.01f, 1 );
    check( "two legs", StarSymbol::row( 20, 14, false, from, to ), 2 );
    check( "one in the left half", StarSymbol::row( 20, 14, true, from, to ), 1 );
    check( "nothing above", StarSymbol::row( 20, -21, false, from, to ), 0 );

    printf( "Tonight: %d checks, %d failures\n", s_checks, s_failures );
    return s_failures == 0 ? 0 : 1;
}
