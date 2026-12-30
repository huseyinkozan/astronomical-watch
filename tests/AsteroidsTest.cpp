// Host test of main/Asteroids.cpp, JplCad.cpp, Launches.cpp, LaunchLibrary.cpp, Comet.cpp and Cobs.cpp. Build and run: sh tests/run_host_tests.sh
// jpl_cad_answer.json and launch_library_answer.json: the services' answers of 2026-12-30, 11:55 UTC.
// cobs_answer.json: COBS' answer for Istanbul in the night of 2024-10-16, cobs_none_answer.json of 2026-12-30 (Credit: COBS
// Comet Observation Database, CC BY-NC-SA 4.0).

#include <cstdio>
#include <cstring>

#include "Asteroids.h"
#include "Cobs.h"
#include "Comet.h"
#include "JplCad.h"
#include "LaunchLibrary.h"
#include "Launches.h"

static int s_checks = 0;
static int s_failures = 0;

static void check( const char *name, long long value, long long expected )
{
    ++s_checks;
    if ( value != expected ) {
        printf( "FAIL %s: %lld, expected %lld\n", name, value, expected );
        ++s_failures;
    }
}

static void check( const char *name, const char *value, const char *expected )
{
    ++s_checks;
    if ( strcmp( value, expected ) != 0 ) {
        printf( "FAIL %s: \"%s\", expected \"%s\"\n", name, value, expected );
        ++s_failures;
    }
}

static int readFile( const char *path, char *text, int size )
{
    FILE *file = fopen( path, "r" );
    const int length = file != nullptr ? static_cast<int>( fread( text, 1, size, file ) ) : 0;
    if ( file != nullptr ) {
        fclose( file );
    }
    return length;
}

static void feed( JsonReader &reader, const char *text, int length, int piece )
{
    for ( int at = 0; at < length; at += piece ) {
        reader.feed( text + at, length - at < piece ? length - at : piece );
    }
}

int main( int argc, char **argv )
{
    if ( argc < 5 ) {
        printf( "usage: asteroids_test <asteroids> <launches> <comet> <no comet>\n" );
        return 1;
    }
    static char text[16384];
    static const int s_pieces[3] = { 256, 7, 100000 };
    const int64_t now = 1798631700;  // 2026-12-30 11:55 UTC
    int length = readFile( argv[1], text, sizeof( text ) );
    for ( int i = 0; i < 3; ++i ) {
        Asteroids a = {};
        JplCad reader( a );
        feed( reader, text, length, s_pieces[i] );
        a.takenAt = now;
        check( "asteroids complete", reader.complete(), true );
        // Of 11, those whose time is known to the day.
        check( "asteroids count", a.count, 8 );
        check( "first name", a.list[0].name, "2026 XO9" );
        check( "first time", a.list[0].time, 1798609041 );  // 05:38:30 TDB, 05:37:21 UTC
        check( "first distance", a.list[0].distance, 750 );
        check( "first metres", a.list[0].metres, 41 );
        check( "second distance", a.list[1].distance, 176 );
        check( "sixth is the next certain one", a.list[5].name, "2024 RR14" );
        check( "last metres", a.list[7].metres, 229 );
        // Three were over.
        check( "first row", a.first( now, Asteroids::Rows ), 1 );
        check( "first row before all", a.first( now - 86400, Asteroids::Rows ), 0 );
        check( "first row after all", a.first( now + 60 * 86400, Asteroids::Rows ), 3 );
        check( "first of four rows", a.first( now + 60 * 86400, 4 ), 4 );
        check( "fresh", a.isFresh( now + 6 * 86400 ), true );
        check( "too old", a.isFresh( now + 7 * 86400 ), false );
    }
    {
        static const char s_none[] = "{\"count\":0,\"signature\":{\"version\":\"1.5\"}}";
        Asteroids a = {};
        JplCad reader( a );
        feed( reader, s_none, sizeof( s_none ) - 1, 5 );
        check( "none is an answer", reader.complete(), true );
        check( "none", a.count, 0 );
        check( "none's first row", a.first( now, Asteroids::Rows ), 0 );
    }
    {
        static const char s_error[] = "{\"message\":\"bad\",\"code\":\"400\"}";
        Asteroids a = {};
        JplCad reader( a );
        feed( reader, s_error, sizeof( s_error ) - 1, 5 );
        check( "an error is not", reader.complete(), false );
        Launches l = {};
        LaunchLibrary launchReader( l );
        feed( launchReader, s_error, sizeof( s_error ) - 1, 5 );
        check( "an error is no launch", launchReader.complete(), false );
    }
    check( "a kilometre", Asteroids::metresOf( 17.75 ), 1001 );
    check( "a huge one", Asteroids::metresOf( 3 ), 65535 );

    length = readFile( argv[2], text, sizeof( text ) );
    for ( int i = 0; i < 3; ++i ) {
        Launches l = {};
        LaunchLibrary reader( l );
        feed( reader, text, length, s_pieces[i] );
        l.takenAt = now;
        check( "launches complete", reader.complete(), true );
        check( "launches count", l.count, 7 );
        check( "first rocket", l.list[0].rocket, "Falcon 9 Block 5" );
        check( "first mission", l.list[0].mission, "USSF-494" );
        check( "first site", l.list[0].site, "Vandenberg" );
        check( "first launch", l.list[0].time, 1799021460 );  // 2027-01-04 00:11
        check( "first sure", l.list[0].sure, true );
        check( "long mission", l.list[1].mission, "IGS Optical Time Div" );
        check( "to be confirmed", l.list[3].sure, false );
        check( "site of two words", l.list[4].site, "Cape Canaveral" );
        check( "site with its kind first", l.list[5].site, "Spaceport Kii" );
        check( "site cut", l.list[6].site, "Rocket Lab" );
        check( "only a day", l.list[6].time, 1801224000 );  // 2027-01-29 12:00
        check( "only a day is not sure", l.list[6].sure, false );
        check( "launch rows", l.first( now ), 0 );
        check( "launched an hour ago", l.first( 1799021460 + 3500 ), 0 );
        check( "launched long ago", l.first( 1799021460 + 3700 ), 1 );
        check( "enough rows stay", l.first( now + 90 * 86400 ), 2 );
        check( "launches fresh", l.isFresh( now + 86400 ), true );
        check( "launches too old", l.isFresh( now + 36 * 3600 ), false );
    }
    {
        static const char s_letters[] = "{\"results\":[{\"name\":\"Proton-M\",\"net\":\"2027-01-04T00:11:00Z\",\"mission\":\"\\u00c9lektro \\\"L\\\" 5\",\"location\":null}]}";
        Launches l = {};
        LaunchLibrary reader( l );
        feed( reader, s_letters, sizeof( s_letters ) - 1, 3 );
        check( "no bar", l.list[0].rocket, "Proton-M" );
        check( "other letters", l.list[0].mission, "lektro \"L\" 5" );
        check( "no site", l.list[0].site, "" );
        check( "no status", l.list[0].sure, false );
    }
    char name[20];
    Launches::shortName( "Falcon 9 Block 5", 10, name, sizeof( name ) );
    check( "short Falcon", name, "Falcon 9" );
    Launches::shortName( "Long March 12", 13, name, sizeof( name ) );
    check( "whole Long March", name, "Long March 12" );
    Launches::shortName( "Long March 12", 10, name, sizeof( name ) );
    check( "short Long March", name, "Long March" );
    Launches::shortName( "Hyperbola-3B", 9, name, sizeof( name ) );
    check( "one long word", name, "Hyperbola" );

    const Astronomy::Observer istanbul = { 41, 29 };
    length = readFile( argv[3], text, sizeof( text ) );
    for ( int i = 0; i < 3; ++i ) {
        Comet c = {};
        Cobs reader( c );
        feed( reader, text, length, s_pieces[i] );
        c.takenAt = 1729080000;  // 2024-10-16 12:00 UTC
        check( "comet complete", reader.complete(), true );
        check( "comet exists", c.exists, true );
        check( "comet name", c.name, "Tsuchinshan-ATLAS" );
        check( "comet magnitude", c.magnitude, 34 );
        check( "comet right ascension", static_cast<int>( c.rightAscension * 3600 + 0.5f ), 55876 );  // 15:31:15.5
        check( "comet declination", static_cast<int>( c.declination * 3600 + 0.5f ), 3612 );         // 1:00:11.8
        check( "comet shown", c.isShown( c.takenAt + 2 * 86400 ), true );
        check( "comet too old", c.isShown( c.takenAt + 3 * 86400 ), false );
        // The service says 19:22 local time (16:22 UTC), 17.5 degrees high.
        Comet::Best best = {};
        check( "comet can be seen", c.best( c.takenAt, istanbul, best ), true );
        check( "comet best time", best.time, 1729096200 );  // 16:30
        check( "comet height", best.altitude >= 15 && best.altitude <= 18, true );
        check( "comet in the west", best.wind, 6 );
        check( "comet not after its setting", c.best( 1729080000 + 7 * 3600, istanbul, best ), false );
        check( "comet not in the white night", c.best( 1719000000, { 65, 25 }, best ), false );
    }
    {
        length = readFile( argv[4], text, sizeof( text ) );
        Comet c = {};
        Cobs reader( c );
        feed( reader, text, length, 256 );
        check( "no comet is an answer", reader.complete(), true );
        check( "no comet", c.exists, false );
        static const char s_two[] = "{\"limits\":{\"mag\":8.0},\"comet_list\":[{\"comet_fullname\":\"13P/Olbers\",\"magnitude\":7.1,\"best_ra\":\"1:30:00\","
                                    "\"best_dec\":\"-0:30:00.0\"},{\"comet_fullname\":\"C/2030 A1 (Faint)\",\"magnitude\":7.9,\"best_ra\":\"2:00:00\",\"best_dec\":\"5:0:0\"}]}";
        Comet two = {};
        Cobs twoReader( two );
        feed( twoReader, s_two, sizeof( s_two ) - 1, 9 );
        check( "the brightest", two.name, "Olbers" );
        check( "below the equator", static_cast<int>( two.declination * 10 ), -5 );
        char url[160];
        check( "comet url fits", Cobs::url( -899, -1799, url, sizeof( url ) ) > 0, true );
        check( "comet url too long", Cobs::url( 0, 0, url, 40 ), 0 );
    }

    printf( "Asteroids, launches and comet: %d checks, %d failures\n", s_checks, s_failures );
    return s_failures == 0 ? 0 : 1;
}
