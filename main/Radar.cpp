#include "Radar.h"

#include <cmath>
#include <cstdlib>
#include <cstring>

#include "Angles.h"
#include "Coasts.h"

namespace {

const double s_kmPerDegree = 111.32;  // of longitude at the equator, as the map services count

// The Mercator map's height of a latitude, in degrees of longitude.
double heightOf( double latitude )
{
    return Angles::toDegrees( asinh( tan( Angles::toRadians( latitude ) ) ) );
}

bool isInside( int x, int y )
{
    const int dx = x - Radar::Radius;
    const int dy = y - Radar::Radius;
    return dx * dx + dy * dy <= Radar::Radius * Radar::Radius;
}

void drawLine( uint8_t *cells, int x0, int y0, int x1, int y1, uint8_t cell )
{
    const int steps = std::abs( x1 - x0 ) > std::abs( y1 - y0 ) ? std::abs( x1 - x0 ) : std::abs( y1 - y0 );
    for ( int i = 0; i <= steps; ++i ) {
        const int x = steps == 0 ? x0 : x0 + static_cast<int>( lroundf( static_cast<float>( x1 - x0 ) * i / steps ) );
        const int y = steps == 0 ? y0 : y0 + static_cast<int>( lroundf( static_cast<float>( y1 - y0 ) * i / steps ) );
        if ( isInside( x, y ) ) {
            cells[y * Radar::Size + x] = cell;
        }
    }
}

// Takes what is (dx, dy) km east and south of the place, if it is the nearest so far.
void approach( Radar::Nearest &found, float &best, float dx, float dy )
{
    const float distance = dx * dx + dy * dy;
    if ( !found.any || distance < best ) {
        best = distance;
        found.any = true;
        found.direction = static_cast<int>( lroundf( atan2f( dx, -dy ) * 4 / static_cast<float>( M_PI ) ) + 8 ) % 8;
    }
}

}  // namespace

void Radar::positionOf( double placeLatitude, double placeLongitude, float &x, float &y ) const
{
    const double middle = latitude / 10.0;
    const double scale = s_kmPerDegree * cos( Angles::toRadians( middle ) );
    x = static_cast<float>( Radius + Angles::signedAngle( placeLongitude - longitude / 10.0 ) * scale );
    y = static_cast<float>( Radius - ( heightOf( placeLatitude ) - heightOf( middle ) ) * scale );
}

void Radar::drawLines()
{
    memset( lines, Dry, sizeof( lines ) );
    const double middle = latitude / 10.0;
    const double reachNorth = Radius / 110.0 + 0.2 + static_cast<double>( COAST_PIECE_REACH ) / COAST_UNITS;
    const double reachEast = Radius / 110.0 / cos( Angles::toRadians( fabs( middle ) + 1.5 ) ) + 0.2 + static_cast<double>( COAST_PIECE_REACH ) / COAST_UNITS;
    const int8_t( *next )[2] = coastSteps;
    for ( int i = 0; i < coastPieceCount; ++i ) {
        const CoastPiece &piece = coastPieces[i];
        const int8_t( *steps )[2] = next;
        next += piece.count;
        double pointLatitude = static_cast<double>( piece.latitude ) / COAST_UNITS;
        double pointLongitude = static_cast<double>( piece.longitude ) / COAST_UNITS;
        if ( fabs( pointLatitude - middle ) > reachNorth || fabs( Angles::signedAngle( pointLongitude - longitude / 10.0 ) ) > reachEast ) {
            continue;
        }
        float x0 = 0;
        float y0 = 0;
        positionOf( pointLatitude, pointLongitude, x0, y0 );
        for ( int s = 0; s < piece.count; ++s ) {
            pointLongitude += static_cast<double>( steps[s][0] ) / COAST_UNITS;
            pointLatitude += static_cast<double>( steps[s][1] ) / COAST_UNITS;
            float x1 = 0;
            float y1 = 0;
            positionOf( pointLatitude, pointLongitude, x1, y1 );
            drawLine( lines, lroundf( x0 ), lroundf( y0 ), lroundf( x1 ), lroundf( y1 ), piece.border != 0 ? Border : Coast );
            x0 = x1;
            y0 = y1;
        }
    }
}

bool Radar::isUnseen( int x, int y ) const
{
    for ( int k = -2; k <= 2; k += 2 ) {
        const int column = x + k;
        const int row = y + k;
        if ( ( column >= 0 && column < Size && cover[y * Size + column] != NoRadar && isInside( column, y ) ) ||
             ( row >= 0 && row < Size && cover[row * Size + x] != NoRadar && isInside( x, row ) ) ) {
            return false;
        }
    }
    return true;
}

Radar::Cell Radar::cellAt( int frame, int x, int y ) const
{
    const int i = y * Size + x;
    if ( lines[i] != Dry ) {
        return static_cast<Cell>( lines[i] );
    }
    if ( rain[frame][i] != Dry ) {
        return static_cast<Cell>( rain[frame][i] );
    }
    return isUnseen( x, y ) ? NoRadar : Dry;
}

Radar::Nearest Radar::nearest( int frame, double placeLatitude, double placeLongitude ) const
{
    float placeX = 0;
    float placeY = 0;
    positionOf( placeLatitude, placeLongitude, placeX, placeY );
    const int column = static_cast<int>( lroundf( placeX ) );
    const int row = static_cast<int>( lroundf( placeY ) );
    Nearest found = {};
    found.covered = column >= 0 && column < Size && row >= 0 && row < Size && !isUnseen( column, row );
    float best = 0;
    const uint8_t *cells = rain[frame];
    for ( int y = 0; y < Size - 1; ++y ) {
        for ( int x = 0; x < Size - 1; ++x ) {
            const int i = y * Size + x;
            // Four cells together: single ones are mostly echoes of something else.
            if ( cells[i] < Light || cells[i + 1] < Light || cells[i + Size] < Light || cells[i + Size + 1] < Light || !isInside( x, y ) ) {
                continue;
            }
            approach( found, best, x + 0.5f - placeX, y + 0.5f - placeY );
        }
    }
    found.km = static_cast<int>( lroundf( sqrtf( best ) ) );
    return found;
}

Radar::Nearest Radar::nearestFlash( double placeLatitude, double placeLongitude ) const
{
    float placeX = 0;
    float placeY = 0;
    positionOf( placeLatitude, placeLongitude, placeX, placeY );
    Nearest found = {};
    found.covered = flashesKnown;
    float best = 0;
    for ( int i = 0; i < Size * Size; ++i ) {
        if ( flashes[i] != 0 ) {
            approach( found, best, i % Size - placeX, i / Size - placeY );
        }
    }
    found.km = static_cast<int>( lroundf( sqrtf( best ) ) );
    return found;
}

int Radar::strikes( Strike *strikes ) const
{
    int count = 0;
    for ( int top = 0; top < Size; top += FlashSquare ) {
        for ( int left = 0; left < Size; left += FlashSquare ) {
            int sumX = 0;
            int sumY = 0;
            int cells = 0;
            for ( int y = top; y < top + FlashSquare && y < Size; ++y ) {
                for ( int x = left; x < left + FlashSquare && x < Size; ++x ) {
                    if ( flashes[y * Size + x] != 0 ) {
                        sumX += x;
                        sumY += y;
                        ++cells;
                    }
                }
            }
            if ( cells > 0 ) {
                strikes[count++] = { static_cast<int16_t>( sumX / cells ), static_cast<int16_t>( sumY / cells ) };
            }
        }
    }
    return count;
}

void Radar::makeScene( int64_t now )
{
    flashesKnown = true;
    askedAt = now;
    count = FrameCount;
    memset( cover, Dry, sizeof( cover ) );
    uint8_t *last = rain[FrameCount - 1];
    for ( int y = 0; y < Size; ++y ) {
        for ( int x = 0; x < Size; ++x ) {
            // A band from the south-west to the north, made uneven by a few waves.
            const float across = ( x - 98 ) * 0.9f + ( y - 150 ) * 0.35f;
            const float uneven = 10 * sinf( y * 0.09f ) + 7 * sinf( x * 0.13f + y * 0.05f ) + 4 * sinf( x * 0.41f - y * 0.37f );
            const float strength = 34 - fabsf( across + uneven ) + 5 * sinf( y * 0.23f + x * 0.19f );
            const Cell cell = strength > 34 ? Heavy : ( strength > 27 ? Moderate : ( strength > 8 ? Light : ( strength > 0 ? Weak : Dry ) ) );
            last[y * Size + x] = isInside( x, y ) ? cell : Dry;
            flashes[y * Size + x] = strength > 37 && isInside( x, y );
        }
    }
    // It came from the west, 7 km in each ten minutes.
    for ( int f = 0; f < FrameCount; ++f ) {
        const int back = FrameCount - 1 - f;
        times[f] = now - now % 600 - back * 600;
        for ( int i = 0; i < Size * Size && back > 0; ++i ) {
            const int x = i % Size + 7 * back;
            rain[f][i] = x < Size ? last[i + 7 * back] : static_cast<uint8_t>( Dry );
        }
    }
    drawLines();
}
