#include "Comet.h"

#include <cmath>

// The end of nautical twilight.
static const double s_darkSun = -12;
static const int s_step = 600;

bool Comet::best( int64_t now, const Astronomy::Observer &observer, Best &best ) const
{
    double highest = -90;
    bool dark = false;
    for ( int64_t time = now; time < now + 86400; time += s_step ) {
        if ( Astronomy::sunPosition( time, observer ).altitude > s_darkSun ) {
            if ( dark ) {
                break;
            }
            continue;
        }
        dark = true;
        const Astronomy::Position place = Astronomy::starPosition( rightAscension, declination, time, observer );
        if ( place.altitude > highest ) {
            highest = place.altitude;
            best = { time, static_cast<int>( std::lround( place.altitude ) ), static_cast<int>( std::lround( place.azimuth / 45 ) ) & 7 };
        }
    }
    return highest >= LowestDegrees;
}
