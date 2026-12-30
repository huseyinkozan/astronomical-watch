// Host test of main/Asteroids.cpp, JplCad.cpp, Launches.cpp and LaunchLibrary.cpp. Build and run: sh tests/run_host_tests.sh
// jpl_cad_answer.json and launch_library_answer.json: the services' answers of 2026-12-30, 11:55 UTC.

#include <cstdio>
#include <cstring>

#include "Asteroids.h"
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
    if ( argc < 3 ) {
        printf( "usage: asteroids_test <asteroids> <launches>\n" );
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
        check( "first row", a.first( now ), 1 );
        check( "first row before all", a.first( now - 86400 ), 0 );
        check( "first row after all", a.first( now + 60 * 86400 ), 3 );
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
        check( "none's first row", a.first( now ), 0 );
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

    printf( "Asteroids and launches: %d checks, %d failures\n", s_checks, s_failures );
    return s_failures == 0 ? 0 : 1;
}
