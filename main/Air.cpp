#include "Air.h"

void Air::clear()
{
    *this = {};
    for ( int i = 0; i < HourCount; ++i ) {
        hours[i] = { Unknown, Unknown, Unknown, 0, UnknownDust, UnknownDust };
    }
}

int Air::hourAt( int64_t now ) const
{
    // A clock set back a little leaves the data valid.
    if ( takenAt == 0 || now < takenAt - 3600 || now > takenAt + MaxAgeHours * 3600LL ) {
        return -1;
    }
    int64_t index = ( now - firstHour + 1800 ) / 3600;
    index = index < 0 ? 0 : index;
    return index < count ? static_cast<int>( index ) : -1;
}

Air::Day Air::dayOf( int day, int utcOffsetMinutes ) const
{
    Day found = { Unknown, 0, Unknown, 0 };
    for ( int i = 0; i < count; ++i ) {
        const int64_t local = firstHour + i * 3600LL + utcOffsetMinutes * 60;
        if ( local / 86400 != day ) {
            continue;
        }
        const Hour &hour = hours[i];
        if ( hour.uv != Unknown && ( found.uv == Unknown || hour.uv > found.uv ) ) {
            found.uv = hour.uv;
            found.uvHour = static_cast<uint8_t>( local / 3600 % 24 );
        }
        if ( hour.pollen != Unknown && ( found.pollen == Unknown || hour.pollen > found.pollen ) ) {
            found.pollen = hour.pollen;
            found.plant = hour.plant;
        }
    }
    return found;
}

Air::Band Air::bandOf( uint8_t index )
{
    int band = Good;
    while ( band < Extreme && index > ( band + 1 ) * 20 ) {
        ++band;
    }
    return static_cast<Band>( band );
}
