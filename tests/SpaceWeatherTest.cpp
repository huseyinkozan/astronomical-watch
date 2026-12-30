// Host test of main/SpaceWeather.cpp, NoaaSwpc.cpp and KpSymbol.cpp. Build and run: sh tests/run_host_tests.sh
// swpc_*_answer.json: NOAA's answers of 2026-12-30, 08:15 UTC; of the regions' month only the newest three days.

#include <cmath>
#include <cstdio>
#include <cstring>

#include "KpSymbol.h"
#include "NoaaSwpc.h"
#include "SpaceWeather.h"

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

// As Internet::fetch: in pieces, until the reader has enough.
static int feed( const char *path, JsonReader &reader, int piece )
{
    static char text[32768];
    FILE *file = fopen( path, "r" );
    const int length = file != nullptr ? static_cast<int>( fread( text, 1, sizeof( text ), file ) ) : 0;
    if ( file != nullptr ) {
        fclose( file );
    }
    int at = 0;
    for ( ; at < length && !reader.enough(); at += piece ) {
        reader.feed( text + at, length - at < piece ? length - at : piece );
    }
    return at;
}

int main( int argc, char **argv )
{
    if ( argc < 6 ) {
        printf( "usage: space_weather_test <kp> <scales> <flares> <wind> <regions>\n" );
        return 1;
    }
    const int64_t now = 1798618500;  // 2026-12-30 08:15 UTC
    static const int s_pieces[3] = { 256, 7, 100000 };
    for ( int i = 0; i < 3; ++i ) {
        SpaceWeather::Magnetic m = {};
        NoaaSwpc::KpReader kp( m, now );
        feed( argv[1], kp, s_pieces[i] );
        check( "kp complete", kp.complete(), true );
        m.takenAt = now;
        check( "kp first step", m.firstStep, now - 8100 - 86400 );
        check( "kp steps", m.count, 31 );
        check( "kp now", m.steps[m.stepAt( now )], 30 );
        check( "kp whole", m.kpAt( now ), 3 );
        check( "kp yesterday at midnight", m.steps[m.stepAt( now ) - 2], 43 );
        check( "kp highest", m.highest( now ), 37 );
        check( "kp too old", m.kpAt( now + 37 * 3600 ), SpaceWeather::Unknown );
        NoaaSwpc::ScalesReader scales( m );
        feed( argv[2], scales, s_pieces[i] );
        check( "radio", m.radio, 0 );
        check( "particles", m.particles, 0 );
        check( "chance of a flare", m.flareChance, 5 );

        SpaceWeather::Sun sun = {};
        NoaaSwpc::FlaresReader flares( sun, now );
        feed( argv[3], flares, s_pieces[i] );
        check( "flares ended", flares.ended(), true );
        check( "flare", sun.flareClass * 1000 + sun.flareTenths, 'C' * 1000 + 37 );
        check( "flare's time", sun.flareAt, now - 8 * 3600 - 15 * 60 + 2 * 3600 + 17 * 60 );
        NoaaSwpc::WindReader wind( sun );
        feed( argv[4], wind, s_pieces[i] );
        check( "wind", sun.wind, 600 );
        NoaaSwpc::RegionsReader regions( sun );
        const int read = feed( argv[5], regions, s_pieces[i] );
        check( "regions complete", regions.complete(), true );
        check( "regions: ended early", i == 2 || read < 7000, true );
        check( "spot groups", sun.spotCount, 7 );
        check( "spot number", sun.spotNumber, 7 * 10 + 18 );
        check( "a spot", sun.spots[0].latitude * 1000 + sun.spots[0].longitude, 6 * 1000 + 17 );
        check( "its area", sun.spots[0].area, 11 );
    }
    float right = 0;
    float up = 0;
    // The disc's middle on the Sun (Meeus, chapter 29): -2.74 degrees on December 30, 7.25 on September 8. The watch takes the
    // Earth's orbit as a circle: 0.4 degrees are half a pixel of its picture.
    SpaceWeather::place( { 0, 0, 1 }, now, right, up );
    check( "the disc's middle in December", std::fabs( std::asin( -up ) * 180 / M_PI + 2.74 ) < 0.4, true );
    SpaceWeather::place( { 0, 0, 1 }, now - 113 * 86400, right, up );
    check( "the disc's middle in September", std::fabs( std::asin( -up ) * 180 / M_PI - 7.25 ) < 0.4, true );
    SpaceWeather::place( { 0, 90, 1 }, now, right, up );
    check( "the east edge on the left", std::lround( right * 100 ), -100 );
    // Nothing usable: no data, not zeros.
    SpaceWeather::Magnetic none = {};
    NoaaSwpc::KpReader broken( none, now );
    broken.feed( "[{\"time_tag\":\"x\",\"kp\":null}]", 29 );
    check( "a changed format", broken.complete(), false );
    check( "no data", none.kpAt( now ), SpaceWeather::Unknown );

    check( "levels", SpaceWeather::levelOf( 3 ) * 1000 + SpaceWeather::levelOf( 4 ) * 100 + SpaceWeather::levelOf( 6 ) * 10 + SpaceWeather::levelOf( 7 ), 123 );
    check( "aurora: Tromso", SpaceWeather::aurora( 10, 69.6, 19 ), SpaceWeather::Overhead );
    check( "aurora: Edinburgh, Kp 2", SpaceWeather::aurora( 20, 56, -3.2 ), SpaceWeather::OnHorizon );
    check( "aurora: Edinburgh, Kp 8", SpaceWeather::aurora( 80, 56, -3.2 ), SpaceWeather::Overhead );
    check( "aurora: Madrid, Kp 5", SpaceWeather::aurora( 50, 40.4, -3.7 ), SpaceWeather::NotSeen );
    check( "aurora: Madrid, Kp 9", SpaceWeather::aurora( 90, 40.4, -3.7 ), SpaceWeather::OnHorizon );
    check( "aurora: Hobart, Kp 6", SpaceWeather::aurora( 60, -42.9, 147.3 ), SpaceWeather::OnHorizon );
    check( "aurora: Singapore", SpaceWeather::aurora( 90, 1.3, 103.8 ), SpaceWeather::NotSeen );

    bool inside = true;
    for ( int i = 0; i < KpSymbol::ArcCount; ++i ) {
        float x[KpSymbol::PointCount];
        float y[KpSymbol::PointCount];
        KpSymbol::cornerArc( i, x, y );
        for ( int k = 0; k < KpSymbol::PointCount; ++k ) {
            inside = inside && std::fabs( x[k] ) < KpSymbol::CornerRadius && std::fabs( y[k] ) < KpSymbol::CornerRadius && ( x[k] < 0 ) == ( i % 2 == 0 );
        }
    }
    check( "the icon's lines in their box", inside, true );
    printf( "Space weather: %d checks, %d failures\n", s_checks, s_failures );
    return s_failures == 0 ? 0 : 1;
}
