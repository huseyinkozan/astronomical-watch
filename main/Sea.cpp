#include "Sea.h"

#include <cmath>

void Sea::clear()
{
    *this = {};
    for ( int i = 0; i < StepCount; ++i ) {
        steps[i] = { Unknown, Unknown, Unknown, Unknown, UnknownDegrees };
    }
}

int Sea::stepAt( int64_t now ) const
{
    // A clock set back a little leaves the data valid.
    if ( takenAt == 0 || !exists || now < takenAt - 3600 || now > takenAt + MaxAgeHours * 3600LL ) {
        return -1;
    }
    int64_t index = ( now - firstStep + StepHours * 1800 ) / ( StepHours * 3600 );
    index = index < 0 ? 0 : index;
    return index < count ? static_cast<int>( index ) : -1;
}

Sea::Day Sea::dayOf( int day, int utcOffsetMinutes ) const
{
    Day found = { Unknown, Unknown, UnknownDegrees };
    int sum = 0;
    int waters = 0;
    for ( int i = 0; i < count; ++i ) {
        const int64_t local = firstStep + i * StepHours * 3600LL + utcOffsetMinutes * 60;
        if ( local / 86400 != day ) {
            continue;
        }
        if ( steps[i].wave != Unknown && ( found.wave == Unknown || steps[i].wave > found.wave ) ) {
            found.wave = steps[i].wave;
            found.direction = steps[i].direction;
        }
        if ( steps[i].water != UnknownDegrees ) {
            sum += steps[i].water;
            ++waters;
        }
    }
    if ( waters > 0 ) {
        found.water = static_cast<int8_t>( std::lround( static_cast<double>( sum ) / waters ) );
    }
    return found;
}

Sea::State Sea::stateOf( uint8_t wave )
{
    // In tenths of a metre, 1.25 m rounded up.
    static const uint8_t s_limits[VeryRough] = { 1, 5, 13, 25, 40 };
    int state = Calm;
    while ( state < VeryRough && wave >= s_limits[state] ) {
        ++state;
    }
    return static_cast<State>( state );
}
