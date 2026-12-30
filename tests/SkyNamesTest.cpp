// Host test of main/SkyNames.cpp with the real sky. Build and run: sh tests/run_host_tests.sh

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "Astronomy.h"
#include "Dates.h"
#include "Planets.h"
#include "SkyNames.h"

static int s_checks = 0;
static int s_failures = 0;

static void check( const char *name, bool ok, long long value )
{
    ++s_checks;
    if ( !ok ) {
        printf( "FAIL %s: %lld\n", name, value );
        ++s_failures;
    }
}

struct Faults
{
    int moments = 0;
    int outside = 0;
    int overlaps = 0;      // two names over each other
    int nameOnBody = 0;
    int crossings = 0;     // moments with two lines crossing or a line through a name
};

static double turn( double ax, double ay, double bx, double by, double cx, double cy )
{
    return ( bx - ax ) * ( cy - ay ) - ( by - ay ) * ( cx - ax );
}

// Every place from PlanetPages, for one circle and one place on the Earth.
static Faults run( const Astronomy::Observer &observer, const SkyNames::Circle &circle )
{
    const Planets::Body planets[] = { Planets::Mercury, Planets::Venus,  Planets::Mars,   Planets::Jupiter,
                                      Planets::Saturn,  Planets::Uranus, Planets::Neptune };
    const int letters[] = { 7, 5, 4, 7, 6, 6, 7 };  // the longer of the two languages
    const int radii[] = { 3, 4, 4, 6, 5, 2, 2 };
    const double degree = M_PI / 180;
    Faults faults;
    const int64_t end = Dates::dayNumber( 2036, 1, 1 ) * 86400LL;
    for ( int64_t t = Dates::dayNumber( 2026, 1, 1 ) * 86400LL; t < end; t += 61 * 3600 ) {
        SkyNames::Body bodies[SkyNames::MaxBodies];
        for ( int i = 0; i < SkyNames::MaxBodies; ++i ) {
            Astronomy::Position p;
            if ( i < 2 ) {
                p = i == 0 ? Astronomy::sunPosition( t, observer ) : Astronomy::moonPosition( t, observer );
            } else {
                const Planets::Geocentric geo = Planets::geocentric( planets[i - 2], t );
                p = Astronomy::starPosition( geo.raHours, geo.decDegrees, t, observer );
            }
            const double altitude = p.altitude * degree;
            bodies[i].x = circle.x + circle.radius * std::cos( altitude ) * std::sin( p.azimuth * degree - M_PI );
            bodies[i].y = circle.y - circle.radius * std::sin( altitude );
            bodies[i].radius = i < 2 ? 8 : radii[i - 2];
            bodies[i].up = p.altitude > 0;
            bodies[i].nameWidth = i < 2 ? 0 : letters[i - 2] * 10;
        }
        SkyNames::Name names[SkyNames::MaxBodies];
        SkyNames::place( bodies, SkyNames::MaxBodies, circle, names );
        ++faults.moments;
        bool crossing = false;
        const double half = circle.textHeight / 2.0;
        for ( int i = 2; i < SkyNames::MaxBodies; ++i ) {
            const double x0 = names[i].left;
            const double x1 = x0 + bodies[i].nameWidth;
            const double y = names[i].middle;
            const double far = std::hypot( std::fmax( std::fabs( x0 - circle.x ), std::fabs( x1 - circle.x ) ),
                                           std::fabs( y - circle.y ) + half );
            const bool ownSide = bodies[i].up ? y + half < circle.y : y - half > circle.y;
            faults.outside += far > circle.radius || !ownSide;
            for ( int j = 0; j < SkyNames::MaxBodies; ++j ) {
                const SkyNames::Body &b = bodies[j];
                faults.nameOnBody += b.x > x0 - b.radius && b.x < x1 + b.radius && std::fabs( b.y - y ) < half + b.radius;
                if ( j < 2 || j == i ) {
                    continue;
                }
                const double u0 = names[j].left;
                const double u1 = u0 + b.nameWidth;
                faults.overlaps += j > i && x0 < u1 && u0 < x1 && std::fabs( y - names[j].middle ) < 2 * half;
                const double ax = b.x, ay = b.y, bx = names[j].lineX, by = names[j].lineY;
                const double cx = bodies[i].x, cy = bodies[i].y, dx = names[i].lineX, dy = names[i].lineY;
                crossing |= turn( ax, ay, bx, by, cx, cy ) * turn( ax, ay, bx, by, dx, dy ) < 0
                            && turn( cx, cy, dx, dy, ax, ay ) * turn( cx, cy, dx, dy, bx, by ) < 0;
                for ( int k = 0; k <= 60; ++k ) {
                    const double px = ax + ( bx - ax ) * k / 60;
                    const double py = ay + ( by - ay ) * k / 60;
                    crossing |= px > x0 && px < x1 && std::fabs( py - y ) < half - 1;
                }
            }
        }
        faults.crossings += crossing;
    }
    return faults;
}

int main()
{
    const Astronomy::Observer places[] = { { 41.0, 29.0 }, { -33.9, 151.2 }, { 0.0, -78.5 }, { 65.0, 25.0 } };
    const SkyNames::Circle circles[] = { { 205, 253, 160, 17 }, { 205, 208, 150, 17 } };  // upright, turned
    for ( int c = 0; c < 2; ++c ) {
        for ( int p = 0; p < 4; ++p ) {
            const auto start = std::chrono::steady_clock::now();
            const Faults f = run( places[p], circles[c] );
            const double us = std::chrono::duration<double, std::micro>( std::chrono::steady_clock::now() - start ).count();
            if ( getenv( "SKY_NAMES_REPORT" ) != nullptr ) {
                printf( "%d/%d: %d moments, outside %d, overlaps %d, on a body %d, crossings %d, %.0f us each\n", c, p,
                        f.moments, f.outside, f.overlaps, f.nameOnBody, f.crossings, us / f.moments );
            }
            check( "names inside the circle, on their side", f.outside == 0, f.outside );
            check( "names apart", f.overlaps == 0, f.overlaps );
            // A close conjunction by the horizon leaves no better place, one name in a thousand.
            check( "names clear of the bodies", f.nameOnBody <= 7 * f.moments / 1000, f.nameOnBody );
            // Most often two planets a pixel or two apart: 1 % of the moments at 41 N; the
            // most at 65 N, where the planets stay low and close: 3 %, on the smaller turned circle 5 %.
            check( "moments with crossed lines", f.crossings <= f.moments * 6 / 100, f.crossings );
        }
    }
    printf( "Sky names: %d checks, %d failures\n", s_checks, s_failures );
    return s_failures == 0 ? 0 : 1;
}
