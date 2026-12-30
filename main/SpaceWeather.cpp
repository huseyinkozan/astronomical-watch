#include "SpaceWeather.h"

#include <cmath>

// A clock set back a little is no reason to hide the data.
static bool fresh( int64_t takenAt, int64_t now )
{
    return takenAt != 0 && now <= takenAt + SpaceWeather::MaxAgeHours * 3600LL && now >= takenAt - 3600;
}

int SpaceWeather::Magnetic::stepAt( int64_t now ) const
{
    if ( !fresh( takenAt, now ) || now < firstStep ) {
        return -1;
    }
    const int64_t step = ( now - firstStep ) / StepSeconds;
    return step < count ? static_cast<int>( step ) : -1;
}

int SpaceWeather::Magnetic::kpAt( int64_t now ) const
{
    const int step = stepAt( now );
    return step < 0 ? Unknown : ( steps[step] + 5 ) / 10;
}

int SpaceWeather::Magnetic::highest( int64_t now ) const
{
    const int step = stepAt( now );
    int most = 0;
    for ( int i = step; step >= 0 && i < count && i <= step + 8; ++i ) {
        most = steps[i] > most ? steps[i] : most;
    }
    return most;
}

bool SpaceWeather::Sun::isFresh( int64_t now ) const
{
    return fresh( takenAt, now );
}

SpaceWeather::Level SpaceWeather::levelOf( int kp )
{
    return kp < 4 ? Quiet : ( kp < 5 ? Active : ( kp < 7 ? Storm : Severe ) );
}

bool SpaceWeather::disturbed( int kp )
{
    return kp != Unknown && levelOf( kp ) >= Active;
}

SpaceWeather::Aurora SpaceWeather::aurora( int tenths, float latitude, float longitude )
{
    // The magnetic latitude from the geomagnetic pole of 2025.
    const float degree = static_cast<float>( M_PI ) / 180;
    const float pole = 80.8f * degree;
    const float magnetic = std::fabs( std::asin( std::sin( latitude * degree ) * std::sin( pole ) +
                                                 std::cos( latitude * degree ) * std::cos( pole ) * std::cos( ( longitude + 72.8f ) * degree ) ) ) / degree;
    // The oval's edge towards the equator by NOAA's table, 66.5 degrees at Kp 0 to 48.1 at 9; seen low from 10 degrees farther.
    const float edge = 66.5f - 0.205f * tenths;
    return magnetic >= edge ? Overhead : ( magnetic >= edge - 10 ? OnHorizon : NotSeen );
}

void SpaceWeather::place( const Spot &spot, int64_t now, float &right, float &up )
{
    const float degree = static_cast<float>( M_PI ) / 180;
    // The middle of the disc is on the Sun's equator about June 6 (day 156 of the year) and December 7.
    const float days = static_cast<float>( now % 31557600 ) / 86400 - 156;
    const float middle = 7.25f * degree * std::sin( days / 365.25f * 2 * static_cast<float>( M_PI ) );
    const float latitude = spot.latitude * degree;
    const float longitude = spot.longitude * degree;
    right = -std::cos( latitude ) * std::sin( longitude );
    up = std::sin( latitude ) * std::cos( middle ) - std::cos( latitude ) * std::cos( longitude ) * std::sin( middle );
}
