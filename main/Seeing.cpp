#include "Seeing.h"

void Seeing::clear()
{
    *this = {};
    for ( int i = 0; i < StepCount; ++i ) {
        steps[i] = { Unknown, Unknown };
    }
}

Seeing::Step Seeing::at( int64_t time, int64_t now ) const
{
    const Step none = { Unknown, Unknown };
    const int64_t span = stepHours * 3600LL;
    // A clock set back a little is no reason to hide it.
    if ( takenAt == 0 || span == 0 || now > takenAt + MaxAgeHours * 3600LL || now < takenAt - 3600 || time < firstStep - span / 2 ) {
        return none;
    }
    const int64_t index = ( time - firstStep + span / 2 ) / span;
    return index < count && index < StepCount ? steps[index] : none;
}
