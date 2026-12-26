#include "FaceFit.h"
#include "Screen.h"

#include <cmath>

static const float s_width = Screen::Width;
static const float s_height = Screen::Height;
static const float s_cornerRadius = 120;

// The obstacles of a page: the corner items and the texts in use.
static int cornerRadius( const FaceConfig::Page &page, int corner )
{
    const int item = page.items[FaceConfig::TopLeft + corner];
    if ( item == FaceConfig::NoCorner ) {
        return 0;
    }
    return item == FaceConfig::CycleIcon ? FaceFit::CycleRadius : FaceFit::CornerRadius;
}

// The distance from (x, y) to the box around (cx, cy), 0 inside it.
static float boxDistance( float x, float y, float cx, float cy, float halfWidth, float halfHeight )
{
    const float dx = std::fmax( 0.0f, std::fabs( x - cx ) - halfWidth );
    const float dy = std::fmax( 0.0f, std::fabs( y - cy ) - halfHeight );
    return std::hypot( dx, dy );
}

float FaceFit::outlineDistance( float x, float y )
{
    // Within a corner's square the outline is the quarter circle around the square's inner corner.
    const float cornerX = x < s_cornerRadius ? s_cornerRadius : ( x > s_width - s_cornerRadius ? s_width - s_cornerRadius : x );
    const float cornerY = y < s_cornerRadius ? s_cornerRadius : ( y > s_height - s_cornerRadius ? s_height - s_cornerRadius : y );
    if ( cornerX != x && cornerY != y ) {
        return s_cornerRadius - std::hypot( x - cornerX, y - cornerY );
    }
    return std::fmin( std::fmin( x, s_width - x ), std::fmin( y, s_height - y ) );
}

float FaceFit::freeRadius( const FaceConfig::Page &page, float cx, float cy )
{
    // The outline is convex: the largest circle inside it reaches its nearest point.
    float radius = outlineDistance( cx, cy ) - OutlineMargin;
    for ( int i = 0; i < 4; ++i ) {
        const int item = cornerRadius( page, i );
        if ( item > 0 ) {
            const float d = std::hypot( cx - FaceConfig::CornerX[i], cy - FaceConfig::CornerY[i] );
            radius = std::fmin( radius, d - item - Margin );
        }
    }
    for ( int slot = 0; slot < FaceConfig::TextSlotCount; ++slot ) {
        if ( page.items[slot] != FaceConfig::NoText ) {
            const float d = boxDistance( cx, cy, FaceConfig::CentreX, FaceConfig::TextY[slot],
                                         FaceConfig::textWidth( page, slot ) / 2.0f, TextHalfHeight );
            radius = std::fmin( radius, d - Margin );
        }
    }
    return std::fmax( 0.0f, radius );
}

bool FaceFit::boxFits( const FaceConfig::Page &page, float cx, float cy, float halfWidth, float halfHeight )
{
    // The box and the outline are convex: the box is inside when its four corners are.
    for ( int i = 0; i < 4; ++i ) {
        const float x = cx + ( i % 2 == 0 ? -halfWidth : halfWidth );
        const float y = cy + ( i < 2 ? -halfHeight : halfHeight );
        if ( outlineDistance( x, y ) < OutlineMargin ) {
            return false;
        }
    }
    for ( int i = 0; i < 4; ++i ) {
        const int item = cornerRadius( page, i );
        if ( item > 0 && boxDistance( FaceConfig::CornerX[i], FaceConfig::CornerY[i], cx, cy, halfWidth, halfHeight ) <
                             item + Margin ) {
            return false;
        }
    }
    for ( int slot = 0; slot < FaceConfig::TextSlotCount; ++slot ) {
        if ( page.items[slot] == FaceConfig::NoText ) {
            continue;
        }
        // Two boxes: apart when the gap on either axis is at least the margin.
        const float gapX = std::fabs( cx - FaceConfig::CentreX ) - halfWidth - FaceConfig::textWidth( page, slot ) / 2.0f;
        const float gapY = std::fabs( cy - FaceConfig::TextY[slot] ) - halfHeight - TextHalfHeight;
        if ( gapX < Margin && gapY < Margin ) {
            return false;
        }
    }
    return true;
}
