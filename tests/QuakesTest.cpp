// Host test of main/Quakes.cpp and Emsc.cpp. Build and run: sh tests/run_host_tests.sh
// emsc_answer.json: EMSC's answer for 35.3, 25.1 of 2026-12-30, 11:11 UTC; of its 60 events the newest 10, the strongest
// and a later one, the fifth made an explosion.

#include <cstdio>
#include <cstring>

#include "Emsc.h"
#include "Quakes.h"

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

int main( int argc, char **argv )
{
    if ( argc < 2 ) {
        printf( "usage: quakes_test <answer>\n" );
        return 1;
    }
    static char text[32768];
    FILE *file = fopen( argv[1], "r" );
    const int length = file != nullptr ? static_cast<int>( fread( text, 1, sizeof( text ), file ) ) : 0;
    if ( file != nullptr ) {
        fclose( file );
    }
    const int64_t now = 1798629060;  // 2026-12-30 11:11 UTC
    static const int s_pieces[3] = { 256, 7, 100000 };
    for ( int i = 0; i < 3; ++i ) {
        Quakes q = {};
        Emsc reader( q, now );
        for ( int at = 0; at < length; at += s_pieces[i] ) {
            reader.feed( text + at, length - at < s_pieces[i] ? length - at : s_pieces[i] );
        }
        q.takenAt = now;
        check( "ended", reader.ended(), true );
        check( "count", q.count, 7 );
        check( "first time", q.list[0].time, 1798619880 );  // 08:38
        check( "first latitude", q.list[0].latitude, 3544 );
        check( "first longitude", q.list[0].longitude, 2662 );
        check( "first magnitude", q.list[0].magnitude, 32 );
        check( "third magnitude", q.list[2].magnitude, 42 );
        check( "the explosion is left out", q.list[4].magnitude, 35 );
        check( "last is the strongest of the older ones", q.list[6].magnitude, 50 );
        check( "new", q.hasNew( now ), true );
        q.seenUntil = q.list[0].time;
        check( "looked at", q.hasNew( now ), false );
        q.seenUntil = q.list[1].time;
        check( "one more since", q.hasNew( now ), true );
        // A far one, read after the near ones, finds its place by its time.
        q.add( { q.list[1].time + 60, 3900, 2500, 55 } );
        check( "far one's place", q.list[1].magnitude, 55 );
        check( "the strongest old one stays", q.list[6].magnitude, 50 );
        check( "still full", q.count, 7 );
        q.takenAt = now + 86400;
        check( "no longer new after a day", q.hasNew( now + 86400 ), false );
        check( "too old", q.isFresh( now + 86400 + 36 * 3600 ), false );
    }

    // One degree along a meridian: 111.2 km.
    const Astronomy::Observer place = { 40, 30 };
    int wind = -1;
    const Quakes::Quake north = { 0, 4100, 3000, 30 };
    check( "north km", north.distanceKm( place, wind ), 111 );
    check( "north wind", wind, 0 );
    const Quakes::Quake west = { 0, 4000, 2800, 30 };
    check( "west km", west.distanceKm( place, wind ), 170 );
    check( "west wind", wind, 6 );
    const Quakes::Quake southEast = { 0, 3900, 3130, 30 };
    check( "south-east km", southEast.distanceKm( place, wind ), 157 );
    check( "south-east wind", wind, 3 );
    // Over the date line.
    const Quakes::Quake over = { 0, 0, -17950, 30 };
    check( "date line km", over.distanceKm( { 0, 179.5 }, wind ), 111 );
    check( "date line wind", wind, 2 );

    const Quakes::Limits limits = { 300, 600, 3, 5 };
    check( "two rings", limits.hasFar(), true );
    check( "one ring", Quakes::Limits{ 300, 0, 3, 5 }.hasFar(), false );
    check( "same limits", limits == Quakes::Limits{ 300, 600, 3, 5 }, true );
    check( "other limits", limits == Quakes::Limits{ 300, 600, 4, 5 }, false );

    char url[256];
    check( "url fits", Emsc::url( -899, -1799, 300, 600, 5, now, url, sizeof( url ) ) > 0, true );
    check( "url", strcmp( url, "https://www.seismicportal.eu/fdsnws/event/1/query?format=json&orderby=time&lat=-89.9&lon=-179.9&minradius=2.70&maxradius=5.40"
                               "&minmag=5&start=2026-12-16&limit=60" ), 0 );
    check( "url too long", Emsc::url( 0, 0, 0, 300, 3, now, url, 40 ), 0 );

    printf( "Quakes: %d checks, %d failures\n", s_checks, s_failures );
    return s_failures == 0 ? 0 : 1;
}
