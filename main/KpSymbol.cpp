#include "KpSymbol.h"

#include <cmath>

void KpSymbol::arc( int index, float rx, float ry, float stepX, float stepY, float *x, float *y )
{
    const float side = index % 2 == 0 ? -1.0f : 1.0f;
    const float outer = static_cast<float>( index / 2 );
    for ( int i = 0; i < PointCount; ++i ) {
        const float angle = ( -50 + 100.0f * i / ( PointCount - 1 ) ) * static_cast<float>( M_PI ) / 180;
        x[i] = side * ( rx + outer * stepX ) * std::cos( angle );
        y[i] = ( ry + outer * stepY ) * std::sin( angle );
    }
}

void KpSymbol::cornerArc( int index, float *x, float *y )
{
    arc( index, 17, 17, 8, 4, x, y );
}
