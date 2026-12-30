#include "Launches.h"

#include <cstdio>
#include <cstring>

int Launches::first( int64_t now ) const
{
    int from = 0;
    while ( from < count - Rows && list[from].time < now - 3600 ) {
        ++from;
    }
    return from;
}

bool Launches::isFresh( int64_t now ) const
{
    return takenAt != 0 && now - takenAt < MaxAgeHours * 3600;
}

void Launches::shortName( const char *rocket, int letters, char *out, int size )
{
    int length = static_cast<int>( strlen( rocket ) );
    if ( length > letters ) {
        length = letters;
        // Back to the end of a whole word, if there is one.
        int end = length;
        while ( end > 0 && rocket[end] != ' ' ) {
            --end;
        }
        length = end > 0 ? end : length;
    }
    snprintf( out, size, "%.*s", length, rocket );
}
