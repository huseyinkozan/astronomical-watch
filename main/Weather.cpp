#include "Weather.h"

#include <cmath>

void Weather::clear()
{
    *this = {};
    for ( int i = 0; i < HourCount; ++i ) {
        hours[i] = { 0, UnknownDegrees, Overcast, false, false, Unknown, Unknown, Unknown, Unknown, Unknown, 0 };
    }
    for ( int i = 0; i < DayCount; ++i ) {
        days[i] = { UnknownDegrees, UnknownDegrees, Overcast, Unknown };
    }
}

int16_t Weather::tenths( double degrees )
{
    return static_cast<int16_t>( std::lround( degrees * 10 ) );
}

bool Weather::fresh( int64_t now ) const
{
    // A clock set back a little leaves the data valid.
    return takenAt != 0 && now > takenAt - 3600 && now < takenAt + MaxAgeHours * 3600LL;
}

int Weather::wholeDegrees( int tenths )
{
    return static_cast<int>( std::lround( tenths / 10.0 ) );
}

int Weather::hourAt( int64_t now ) const
{
    if ( !fresh( now ) ) {
        return -1;
    }
    int64_t index = ( now - firstHour + 1800 ) / 3600;
    index = index < 0 ? 0 : index;
    return index < hourCount ? static_cast<int>( index ) : -1;
}

int Weather::dayAt( int day, int64_t now ) const
{
    const int index = day - firstDay;
    return fresh( now ) && index >= 0 && index < dayCount ? index : -1;
}
