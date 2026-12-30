#include "Asteroids.h"

#include <cmath>

int Asteroids::first( int64_t now, int rows ) const
{
    int over = 0;
    while ( over < count && list[over].time < now ) {
        ++over;
    }
    int from = over - 2;
    if ( from > count - rows ) {
        from = count - rows;
    }
    return from > 0 ? from : 0;
}

bool Asteroids::isFresh( int64_t now ) const
{
    return takenAt != 0 && now - takenAt < MaxAgeHours * 3600;
}

uint16_t Asteroids::metresOf( double magnitude )
{
    // The usual relation, with a reflected part of the light of 0.14.
    const double metres = 1329000 / std::sqrt( 0.14 ) * std::pow( 10, -magnitude / 5 );
    return static_cast<uint16_t>( metres < 65535 ? std::lround( metres ) : 65535 );
}
