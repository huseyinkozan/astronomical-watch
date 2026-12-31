// Host test of main/Satellite.cpp, Passes.cpp and CelesTrak.cpp. Build and run: sh tests/run_host_tests.sh
// celestrak_answer.json: the station's elements of 2026-12-29; pass_reference.csv: tools/make_pass_reference.py.

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "CelesTrak.h"
#include "Passes.h"
#include "Satellite.h"

static int s_checks = 0;
static int s_failures = 0;

static void check( const char *name, bool ok, double value )
{
    ++s_checks;
    if ( !ok ) {
        printf( "FAIL %s: %.3f\n", name, value );
        ++s_failures;
    }
}

static bool parse( const char *text, int length, int piece, Satellite::Elements &elements )
{
    CelesTrak parser( elements );
    for ( int at = 0; at < length; at += piece ) {
        parser.feed( text + at, length - at < piece ? length - at : piece );
    }
    return parser.complete();
}

static void search( Passes &passes )
{
    while ( !passes.step() ) {
    }
}

int main( int argc, char **argv )
{
    if ( argc < 3 ) {
        printf( "usage: passes_test <celestrak_answer.json> <pass_reference.csv>\n" );
        return 1;
    }
    static char text[2048] = {};
    FILE *file = fopen( argv[1], "r" );
    const int length = file != nullptr ? static_cast<int>( fread( text, 1, sizeof( text ) - 1, file ) ) : 0;
    if ( file != nullptr ) {
        fclose( file );
    }
    Satellite::Elements elements = {};
    check( "answer", parse( text, length, 1000, elements ), length );
    Satellite::Elements pieces = {};
    check( "answer in pieces", parse( text, length, 7, pieces ) && memcmp( &pieces, &elements, sizeof( pieces ) ) == 0, 7 );
    check( "answer cut", !parse( text, length - 20, 1000, pieces ), 0 );
    const char *refusal = "No GP data found";
    check( "refusal", !parse( refusal, static_cast<int>( strlen( refusal ) ), 1000, pieces ), 0 );
    check( "epoch", elements.epochMs == 1798557299332LL, static_cast<double>( elements.epochMs ) );

    Satellite satellite;
    check( "no elements", !satellite.set( elements ), 0 );  // takenAt is the caller's
    elements.takenAt = elements.epochMs / 1000;
    check( "elements", satellite.set( elements ), 0 );

    const int64_t start = 1798621200;  // START of the generator
    static Passes passes;
    double latitude = 1000;
    double longitude = 1000;
    int next = 0;
    int places = 0;
    int found = 0;
    double worstPlace = 0;
    double worstMoment = 0;
    char line[160];
    file = fopen( argv[2], "r" );
    while ( file != nullptr && fgets( line, sizeof( line ), file ) != nullptr ) {
        double v[6];
        if ( line[0] == 'P' && sscanf( line, "P,%lf,%lf,%lf,%lf", &v[0], &v[1], &v[2], &v[3] ) == 4 ) {
            float place[3];
            satellite.position( static_cast<int64_t>( v[0] ), place );
            const double off = std::hypot( place[0] - v[1], place[1] - v[2], place[2] - v[3] );
            worstPlace = std::fmax( worstPlace, off );
            check( "place, km", off < 0.05, off );
            ++places;
        } else if ( sscanf( line, "V,%lf,%lf,%lf,%lf,%lf,%lf", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5] ) == 6 ) {
            if ( v[0] != latitude || v[1] != longitude ) {
                check( "no more passes", latitude > 90 || next == passes.list().count, next );
                latitude = v[0];
                longitude = v[1];
                next = 0;
                check( "start", passes.start( elements, { latitude, longitude }, start ), 0 );
                search( passes );
            }
            if ( next >= passes.list().count ) {
                check( "pass missing", false, v[2] );
                continue;
            }
            const Passes::Pass &pass = passes.list().passes[next++];
            ++found;
            // The shadow's edge is soft and flattened there, here a sphere's: some seconds.
            for ( int i = 0; i < Passes::MomentCount; ++i ) {
                worstMoment = std::fmax( worstMoment, std::fabs( start + pass.times[i] - v[2 + i] ) );
                check( "moment", std::fabs( start + pass.times[i] - v[2 + i] ) <= 7, start + pass.times[i] - v[2 + i] );
            }
            check( "highest", std::fabs( pass.altitudes[Passes::Highest] - v[5] ) <= 2, pass.altitudes[Passes::Highest] - v[5] );
        }
    }
    if ( file != nullptr ) {
        fclose( file );
    }
    check( "last place's passes", next == passes.list().count, passes.list().count );
    check( "reference read", places == 60 && found == 21, found );

    // Seen from the point below it, it is overhead (that point is from the Earth's centre, not the ellipsoid's normal).
    for ( int i = 0; i < 40; ++i ) {
        const int64_t time = start + i * 1234;
        float latitude = 0;
        float longitude = 0;
        check( "below", satellite.below( time, latitude, longitude ) && std::fabs( latitude ) < 52 && std::fabs( longitude ) <= 180, latitude );
        const Astronomy::Observer under = { latitude, longitude };
        const Satellite::View view = satellite.seenFrom( under, time, Satellite::towardsSun( time ) );
        check( "overhead", view.altitude > 86, view.altitude );
        const double sun = Astronomy::sunPosition( time, under ).altitude;
        check( "the Sun's altitude", std::fabs( view.sunAltitude - sun ) < 0.05, view.sunAltitude - sun );
    }

    // Nothing is seen from the far north, and nothing is told from old elements.
    passes.start( elements, { 80, 0 }, start );
    search( passes );
    check( "none at 80 N", passes.list().count == 0 && passes.list().from == start && passes.list().next( start ) == -1, 0 );
    check( "old elements", !passes.start( elements, { 41, 29 }, start + 8 * 86400 ) && passes.step() && passes.list().count == 0, 0 );

    passes.start( elements, { 41, 29 }, start );
    const auto began = std::chrono::steady_clock::now();
    search( passes );
    const double ms = std::chrono::duration<double, std::milli>( std::chrono::steady_clock::now() - began ).count();
    const Passes::List &list = passes.list();
    check( "next", list.next( start ) == 0 && list.next( start + list.passes[0].times[Passes::Vanishes] ) == 1, 0 );

    // Both stations in one list: by time, every pass once, over ones left out, one unknown or both.
    static Passes::Station both[Passes::StationCount];
    both[Passes::Iss].list = list;
    Satellite::Elements other = elements;
    other.inclination = 41.47;
    other.node += 60;
    Passes otherPasses;
    otherPasses.start( other, { 41, 29 }, start + 1800 );
    search( otherPasses );
    both[Passes::Tiangong].list = otherPasses.list();
    const Passes::Station *stations[] = { &both[Passes::Iss], &both[Passes::Tiangong] };
    Passes::Coming inOrder[2 * Passes::MaxCount];
    const int all = Passes::coming( stations, start, inOrder, 2 * Passes::MaxCount );
    check( "all of both", both[1].list.count > 0 && all == both[0].list.count + both[1].list.count, all );
    int64_t last = 0;
    for ( int i = 0; i < all; ++i ) {
        const Passes::List &l = stations[inOrder[i].station]->list;
        const int64_t time = l.from + l.passes[inOrder[i].pass].times[Passes::Appears];
        check( "by time", time >= last, i );
        last = time;
        // From this pass's middle on it is still the first, after its end it is gone.
        Passes::Coming one = {};
        const bool any = Passes::coming( stations, l.from + l.passes[inOrder[i].pass].times[Passes::Vanishes], &one, 1 ) == 1;
        check( "over", !any || one.station != inOrder[i].station || one.pass != inOrder[i].pass, i );
    }
    check( "up to", Passes::coming( stations, start, inOrder, 3 ) == 3, 3 );
    stations[Passes::Tiangong] = nullptr;
    check( "one alone", Passes::coming( stations, start, inOrder, 2 * Passes::MaxCount ) == list.count && inOrder[0].station == Passes::Iss, 0 );
    stations[Passes::Iss] = nullptr;
    check( "none", Passes::coming( stations, start, inOrder, 7 ) == 0, 0 );

    printf( "Passes: %d checks, %d failures (worst place %.3f km, moment %.0f s, a week in %.1f ms)\n", s_checks, s_failures, worstPlace, worstMoment, ms );
    return s_failures == 0 ? 0 : 1;
}
