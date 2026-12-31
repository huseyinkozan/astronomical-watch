// Host test of main/Tide.cpp (docs/superpowers/specs/2026-11-23-tide-design.md, "The model").
// Build and run: sh tests/run_host_tests.sh

#include <cstdio>
#include <cmath>
#include <cstdlib>

#include "Dates.h"
#include "OpenMeteo.h"
#include "Sky.h"
#include "Tide.h"
#include "TideLevels.h"

static int failures = 0;
static int checks = 0;

static void check( const char *name, long long value, long long expected )
{
    ++checks;
    if ( value != expected ) {
        printf( "FAIL %s: %lld, expected %lld\n", name, value, expected );
        ++failures;
    }
}

static void near( const char *name, long long value, long long expected, long long tolerance )
{
    ++checks;
    if ( llabs( value - expected ) > tolerance ) {
        printf( "FAIL %s: %lld, expected %lld (+-%lld)\n", name, value, expected, tolerance );
        ++failures;
    }
}

static int readFile( const char *path, char *text, int size )
{
    FILE *file = fopen( path, "rb" );
    if ( file == nullptr ) {
        return 0;
    }
    const int length = static_cast<int>( fread( text, 1, size, file ) );
    fclose( file );
    return length;
}

static bool parse( const char *text, int length, int piece, TideLevels &tide )
{
    OpenMeteoTide parser( tide );
    for ( int i = 0; i < length; i += piece ) {
        parser.feed( text + i, i + piece < length ? piece : length - i );
    }
    return parser.complete();
}

// The internet's tide: a real answer for Brest and one for a place on land (2026-12-31).
static void testLevels( const char *path, const char *landPath )
{
    static char text[8192];
    int length = readFile( path, text, sizeof( text ) );
    static TideLevels tide;
    const int pieces[3] = { 1, 7, 512 };
    for ( int i = 0; i < 3; ++i ) {
        check( "levels: complete", parse( text, length, pieces[i], tide ), 1 );
    }
    check( "levels: a tide", tide.tidal(), 1 );
    near( "levels: four waters a day", tide.count, 34, 1 );
    // The first turns in the answer: 02:00 -2.41 m, 09:00 1.80 m, 15:00 -2.27 m, the mean -0.38 m.
    const int64_t first = 1798588800;
    near( "levels: first low", tide.waters[0].minute, first / 60 + 2 * 60, 30 );
    near( "levels: its height", tide.waters[0].centimetres, -203, 5 );
    check( "levels: a low", tide.waters[0].high, 0 );
    near( "levels: first high", tide.waters[1].minute, first / 60 + 9 * 60, 30 );
    near( "levels: its height", tide.waters[1].centimetres, 218, 5 );
    int ordered = 1;
    for ( int i = 1; i < tide.count; ++i ) {
        const int gap = tide.waters[i].minute - tide.waters[i - 1].minute;
        ordered = ordered && tide.waters[i].high != tide.waters[i - 1].high && gap > 300 && gap < 450;
    }
    check( "levels: high and low by turns, about 6 h 12 min apart", ordered, 1 );
    const int64_t low = tide.waters[2].minute * 60LL;
    const int64_t high = tide.waters[3].minute * 60LL;
    check( "levels: low water", tide.at( low ).level, 0 );
    check( "levels: then rising", tide.at( low + 60 ).rising, 1 );
    near( "levels: before high water", tide.at( high - 60 ).level, 1000, 1 );
    check( "levels: then falling", tide.at( high + 60 ).rising, 0 );
    near( "levels: half way", tide.at( ( low + high ) / 2 ).level, 500, 2 );
    near( "levels: half way's height", tide.centimetresAt( ( low + high ) / 2 ), ( tide.waters[2].centimetres + tide.waters[3].centimetres ) / 2, 1 );
    check( "levels: none before the first water", tide.at( first ).valid, 0 );
    check( "levels: none after the last", tide.at( first + 9 * 86400 ).valid, 0 );
    check( "levels: no height then", tide.centimetresAt( first ), TideLevels::Unknown );
    check( "levels: the water at its minute", tide.waterFrom( high ), 3 );
    check( "levels: the next", tide.waterFrom( high + 1 ), 4 );
    check( "levels: cut answer refused", parse( text, length - 30, 256, tide ), 0 );
    check( "levels: error answer refused", parse( "{\"error\":true}", 14, 256, tide ), 0 );

    length = readFile( landPath, text, sizeof( text ) );
    check( "land: complete", parse( text, length, 256, tide ), 1 );
    check( "land: no waters", tide.count, 0 );
    check( "land: no tide", tide.tidal(), 0 );

    // A sea that only the weather moves, with ripples of 2 cm; then a small tide of 12 cm once a day.
    int16_t hours[TideLevels::HourCount];
    for ( int i = 0; i < TideLevels::HourCount; ++i ) {
        hours[i] = static_cast<int16_t>( i / 8 + ( i % 5 == 0 ? 2 : 0 ) );
    }
    tide.fill( hours, TideLevels::HourCount, first );
    check( "still sea: no tide", tide.tidal(), 0 );
    for ( int i = 0; i < TideLevels::HourCount; ++i ) {
        hours[i] = static_cast<int16_t>( std::lround( 6 * std::sin( 2 * M_PI * i / 24.8 ) ) );
    }
    tide.fill( hours, TideLevels::HourCount, first );
    check( "one tide a day", tide.tidal(), 1 );
    near( "one tide a day: waters", tide.count, 17, 1 );
    // The wildest levels stay in the list.
    for ( int i = 0; i < TideLevels::HourCount; ++i ) {
        hours[i] = static_cast<int16_t>( i % 2 == 0 ? 2000 : -2000 );
    }
    tide.fill( hours, TideLevels::HourCount, first );
    check( "wild levels: the list's end", tide.count, TideLevels::MaxWaters );

    char url[320];
    check( "url fits", OpenMeteoTide::url( -339, -1512, url, sizeof( url ) ) > 0, 1 );
    check( "url does not fit", OpenMeteoTide::url( -339, -1512, url, 60 ), 0 );
}

int main( int argc, char **argv )
{
    // The Moon's upper transits a lunar day (24 h 50 min) apart; an interval of 5 h 20 min puts
    // high water 19200 s after each transit and half a lunar day (44700 s) later.
    const int64_t T0 = 1782000000;
    const int64_t T1 = T0 + 89400;
    const int64_t T2 = T1 + 89400;
    const int64_t T3 = T2 + 89400;
    const int64_t transits[Tide::TransitCount] = { T0, T1, T2, T3 };
    const int I = 19200;

    Tide::State s = Tide::at( transits, 320, T1 + I );
    check( "atHighWater: valid", s.valid, 1 );
    check( "atHighWater: level", s.level, 1000 );
    s = Tide::at( transits, 320, T1 + I + 22350 );
    near( "atLowWater: level", s.level, 0, 2 );
    check( "risingBeforeHigh", Tide::at( transits, 320, T1 + I - 3600 ).rising, 1 );
    check( "fallingAfterHigh", Tide::at( transits, 320, T1 + I + 3600 ).rising, 0 );


    check( "off", Tide::at( transits, Tide::Off, T1 ).valid, 0 );

    // A day without an upper transit (about once a month): the neighbours bridge it.
    const int64_t gap[Tide::TransitCount] = { T0, 0, T2, T3 };
    s = Tide::at( gap, 320, T0 + I + 89400 );
    check( "noTransitDay: valid", s.valid, 1 );
    near( "noTransitDay: level", s.level, 1000, 5 );

    // The longest interval just after today's transit: high water from yesterday's.
    s = Tide::at( transits, 745, T1 + 60 );
    check( "longIntervalEarly: valid", s.valid, 1 );
    check( "longIntervalEarly: just after high", s.level >= 990, 1 );


    // A day from T1: high, low, high, low.
    Tide::Water waters[8];
    const int n = Tide::waters( transits, 320, T1, T1 + 86400, waters, 8 );
    check( "waters: four", n, 4 );
    check( "waters: first high", waters[0].high, 1 );
    check( "waters: first time", waters[0].time, T1 + I );
    check( "waters: second low", waters[1].high, 0 );
    check( "waters: second time", waters[1].time, T1 + I + 22350 );
    check( "waters: third high", waters[2].time, T1 + I + 44700 );

    // The wave icon (B3, the owner's pick): a calm line at 20 % of the height at low water, the
    // crest at the top at high water, the crest at 68 % of the width.
    near( "wave: calm at low water, left", std::lround( Tide::waveHeight( 0, 0.1f ) * 1000 ), 200, 0 );
    near( "wave: calm at low water, crest", std::lround( Tide::waveHeight( 0, 0.68f ) * 1000 ), 200, 0 );
    near( "wave: high water's crest at the top", std::lround( Tide::waveHeight( 1000, 0.68f ) * 1000 ), 1000, 1 );
    near( "wave: half way", std::lround( Tide::waveHeight( 500, 0.68f ) * 1000 ), 600, 1 );
    near( "wave: the left edge stays calm", std::lround( Tide::waveHeight( 1000, 0.0f ) * 1000 ), 200, 1 );
    check( "wave: the front falls steeply", Tide::waveHeight( 1000, 0.80f ) < Tide::waveHeight( 1000, 0.56f ), 1 );

    // A year of real transits (Istanbul, 2026): every 10 minutes of every local day has a tide
    // for any interval, also before the first known transit's high water (the final review:
    // mornings were blank on about half the days) and across days without a transit.
    const Astronomy::Observer istanbul = { 41.0082, 28.9784 };
    const int intervals[4] = { 0, 300, 600, 745 };
    int blank = 0;
    int fewWaters = 0;
    for ( int day = Dates::dayNumber( 2026, 1, 1 ); day < Dates::dayNumber( 2027, 1, 1 ); ++day ) {
        const Sky::Day sky = Sky::computeDay( day, 180, istanbul, Hijri::Diyanet, 17 );
        for ( int k = 0; k < 4; ++k ) {
            for ( int minute = 0; minute < 1440; minute += 10 ) {
                if ( !Tide::at( sky.moonTransits, intervals[k], sky.localMidnight + minute * 60 ).valid ) {
                    ++blank;
                }
            }
            Tide::Water list[8];
            if ( Tide::waters( sky.moonTransits, intervals[k], sky.localMidnight, sky.localMidnight + 86400, list, 8 ) < 3 ) {
                ++fewWaters;
            }
        }
    }
    check( "a year: no blank moment", blank, 0 );
    check( "a year: three or four waters every day", fewWaters, 0 );

    check( "two answers given", argc, 3 );
    if ( argc == 3 ) {
        testLevels( argv[1], argv[2] );
    }

    printf( "Tide: %d checks, %d failures\n", checks, failures );
    return failures == 0 ? 0 : 1;
}
