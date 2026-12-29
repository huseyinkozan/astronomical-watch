#include "StarSymbol.h"

#include <cmath>

void StarSymbol::points( float radius, float x[PointCount], float y[PointCount] )
{
    for ( int i = 0; i < PointCount; ++i ) {
        const float r = i % 2 == 0 ? radius : radius * 0.42f;
        const float angle = i * static_cast<float>( M_PI ) / 5;
        x[i] = r * std::sin( angle );
        y[i] = -r * std::cos( angle );
    }
}

int StarSymbol::row( float radius, float y, bool half, float from[2], float to[2] )
{
    float px[PointCount];
    float py[PointCount];
    points( radius, px, py );
    float crossings[PointCount];
    int count = 0;
    for ( int i = 0; i < PointCount; ++i ) {
        const int next = ( i + 1 ) % PointCount;
        if ( ( py[i] <= y ) == ( py[next] <= y ) ) {
            continue;
        }
        const float x = px[i] + ( px[next] - px[i] ) * ( y - py[i] ) / ( py[next] - py[i] );
        // Kept in order.
        int at = count++;
        while ( at > 0 && crossings[at - 1] > x ) {
            crossings[at] = crossings[at - 1];
            --at;
        }
        crossings[at] = x;
    }
    int stretches = 0;
    for ( int i = 0; i + 1 < count && stretches < 2; i += 2 ) {
        const float end = half && crossings[i + 1] > 0 ? 0 : crossings[i + 1];
        if ( end > crossings[i] ) {
            from[stretches] = crossings[i];
            to[stretches++] = end;
        }
    }
    return stretches;
}
