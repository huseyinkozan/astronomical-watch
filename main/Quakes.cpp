#include "Quakes.h"

#include <cmath>

bool Quakes::Limits::hasFar() const
{
    return farKm > nearKm;
}

bool Quakes::Limits::operator==( const Limits &other ) const
{
    return nearKm == other.nearKm && farKm == other.farKm && nearMagnitude == other.nearMagnitude && farMagnitude == other.farMagnitude;
}

int Quakes::Quake::distanceKm( const Astronomy::Observer &observer, int &wind ) const
{
    const double radians = M_PI / 180;
    const double from = observer.latitude * radians;
    const double to = latitude / 100.0 * radians;
    const double east = longitude / 100.0 * radians - observer.longitude * radians;
    const double x = std::cos( from ) * std::sin( to ) - std::sin( from ) * std::cos( to ) * std::cos( east );
    const double y = std::sin( east ) * std::cos( to );
    const double z = std::sin( from ) * std::sin( to ) + std::cos( from ) * std::cos( to ) * std::cos( east );
    wind = static_cast<int>( std::lround( std::atan2( y, x ) / radians / 45 ) ) & 7;
    return static_cast<int>( std::lround( 6371 * std::atan2( std::hypot( x, y ), z ) ) );
}

void Quakes::add( const Quake &quake )
{
    Quake left = quake;  // moves down the list as each older one gives its place
    for ( int i = 0; i < count; ++i ) {
        if ( left.time > list[i].time ) {
            const Quake older = list[i];
            list[i] = left;
            left = older;
        }
    }
    if ( count < MaxCount ) {
        list[count++] = left;
    } else if ( left.magnitude > list[MaxCount - 1].magnitude ) {
        list[MaxCount - 1] = left;
    }
}

bool Quakes::isFresh( int64_t now ) const
{
    return takenAt != 0 && now - takenAt < MaxAgeHours * 3600;
}

bool Quakes::hasNew( int64_t now ) const
{
    return isFresh( now ) && count > 0 && list[0].time > seenUntil && now - list[0].time < 86400;
}
