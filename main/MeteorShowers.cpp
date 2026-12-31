#include "MeteorShowers.h"

#include <cmath>

#include "Angles.h"

namespace {

struct Stream
{
    double sunLongitude;  // at the peak, J2000
    double rightAscension;  // of the radiant at the peak, degrees
    double declination;
    int hourlyRate;
};

// IMO, Meteor Shower Calendar 2027, table 5 (docs/sources.md).
const Stream s_streams[MeteorShowers::ShowerCount] = {
    { 283.15, 230, 49, 80 }, { 32.32, 271, 34, 18 },  { 45.5, 338, -1, 50 },   { 128.0, 340, -16, 25 }, { 140.0, 48, 58, 110 },
    { 208.0, 95, 16, 20 },   { 235.27, 152, 22, 15 }, { 262.2, 112, 33, 150 }, { 270.7, 217, 76, 10 },
};

const int s_daySeconds = 86400;
const double s_yearSeconds = 365.2564 * s_daySeconds;  // round the stars, as the streams' longitudes
const double s_lowestRadiant = 10;

double sunLongitudeJ2000( int64_t time )
{
    double rightAscension = 0;
    double declination = 0;
    Astronomy::sunEquatorial( time, rightAscension, declination );
    const double alpha = Angles::toRadians( rightAscension );
    const double longitude = std::atan2( std::sin( alpha ), std::cos( alpha ) * std::cos( Angles::toRadians( Astronomy::obliquityOfDate( time ) ) ) );
    // Back over the precession since 2000, 1.397 degrees a century.
    const double centuries = ( time - 946728000 ) / ( 36525.0 * s_daySeconds );
    return Angles::normalised( Angles::toDegrees( longitude ) - 1.39697 * centuries );
}

}  // namespace

int MeteorShowers::hourlyRate( Shower shower )
{
    return s_streams[shower].hourlyRate;
}

int64_t MeteorShowers::nextPeak( Shower shower, int64_t after )
{
    const double target = s_streams[shower].sunLongitude;
    const double secondsPerDegree = s_yearSeconds / 360;
    int64_t time = after + static_cast<int64_t>( Angles::normalised( target - sunLongitudeJ2000( after ) ) * secondsPerDegree );
    // The Sun is up to 2 degrees off its mean pace: a few steps bring it to the minute.
    for ( int i = 0; i < 4; ++i ) {
        time += static_cast<int64_t>( Angles::signedAngle( target - sunLongitudeJ2000( time ) ) * secondsPerDegree );
    }
    return time;
}

int MeteorShowers::comingNights( int64_t now, int utcOffsetMinutes, const Astronomy::Observer &observer, Night *nights, int count )
{
    const int64_t offset = utcOffsetMinutes * 60;
    const int64_t local = now + offset - s_daySeconds / 2;
    const int64_t tonight = local - local % s_daySeconds + s_daySeconds / 2 - offset;
    int found = 0;
    for ( int i = 0; i < ShowerCount; ++i ) {
        const Stream &stream = s_streams[i];
        if ( 90 - std::fabs( observer.latitude - stream.declination ) < s_lowestRadiant ) {
            continue;
        }
        Night night = { static_cast<Shower>( i ), 0, 0 };
        const int64_t fromNoon = nextPeak( night.shower, tonight ) - tonight;
        night.noon = tonight + fromNoon / s_daySeconds * s_daySeconds;
        int place = found < count ? found : count;
        while ( place > 0 && nights[place - 1].noon > night.noon ) {
            if ( place < count ) {
                nights[place] = nights[place - 1];
            }
            --place;
        }
        if ( place < count ) {
            nights[place] = night;
            found = found < count ? found + 1 : count;
        }
    }
    for ( int i = 0; i < found; ++i ) {
        nights[i].moon = static_cast<int>( lround( Astronomy::moonIllumination( nights[i].noon + s_daySeconds / 2 ) * 100 ) );
    }
    return found;
}

MeteorShowers::Best MeteorShowers::best( const Night &night, const Astronomy::Observer &observer )
{
    const Stream &stream = s_streams[night.shower];
    const int step = 600;
    // Where a summer night does not get dark, its twilight.
    const double darks[] = { Astronomy::SunNautical, Astronomy::SunCivil };
    Best best = {};
    for ( int d = 0; d < 2; ++d ) {
        bool dark = false;
        for ( int64_t time = night.noon; time < night.noon + s_daySeconds; time += step ) {
            const double sun = Astronomy::sunPosition( time, observer ).altitude;
            if ( sun >= darks[d] ) {
                // No need to look again before the Sun can be down.
                time += ( Astronomy::stepsOnSide( sun - darks[d], step ) - 1 ) * step;
                continue;
            }
            dark = true;
            const Astronomy::Position radiant = Astronomy::starPosition( stream.rightAscension / 15, stream.declination, time, observer );
            if ( radiant.altitude > ( best.occurs ? best.radiant.altitude : 0 ) ) {
                best = { true, time, radiant };
            }
        }
        if ( dark ) {
            break;
        }
    }
    return best;
}
