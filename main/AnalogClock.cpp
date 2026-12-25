#include "AnalogClock.h"

#include <cmath>

#include "AodGlyphs.h"
#include "FaceConfig.h"

// In the dial's radius.
static const float s_hourLength = 0.62f;  // of the minute hand
static const float s_secondTail = 0.15f;
static const float s_shortMark = 0.12f;
static const float s_longMark = 0.20f;
static const float s_figureSize = 0.19f;
// In pixels.
static const int s_ringGap = 3;      // between the ring and the numerals
static const int s_arrowLength = 14;
// From this radius on the dial has the large numerals; hands and marks grow with it, up to s_widest.
static const float s_largeDial = 135;
static const float s_widest = 1.35f;

namespace
{
struct Dial
{
    const FaceConfig::Page &page;
    float radius;
    float scale;  // of the hands' and the marks' widths
    AnalogClock::DrawPart drawPart;
    void *context;
};

// A direction from the centre, `turns` of a full circle clockwise from 12 o'clock.
struct Direction
{
    float x;
    float y;
};
}

static Direction direction( float turns )
{
    const float a = turns * 2 * static_cast<float>( M_PI );
    return { sinf( a ), -cosf( a ) };
}

static int16_t pixel( float value )
{
    return static_cast<int16_t>( lroundf( value ) );
}

static int scaled( const Dial &dial, float pixels )
{
    return static_cast<int>( lroundf( pixels * dial.scale ) );
}

static AnalogClock::Part newPart( AnalogClock::Kind kind, int colour )
{
    AnalogClock::Part part = {};
    part.kind = kind;
    part.colour = static_cast<uint8_t>( colour );
    return part;
}

// Along `d` from `inner` to `outer` pixels off the centre.
static void drawLine( const Dial &dial, Direction d, float inner, float outer, int width, bool round, int colour )
{
    AnalogClock::Part part = newPart( AnalogClock::Line, colour );
    part.x0 = pixel( inner * d.x );
    part.y0 = pixel( inner * d.y );
    part.x1 = pixel( outer * d.x );
    part.y1 = pixel( outer * d.y );
    part.width = static_cast<uint8_t>( width );
    part.round = round;
    dial.drawPart( dial.context, part );
}

// A disc, a circle, a numeral, a sign or a figure `distance` pixels off the centre.
static void drawAt( const Dial &dial, AnalogClock::Part &part, Direction d, float distance )
{
    part.x0 = pixel( distance * d.x );
    part.y0 = pixel( distance * d.y );
    dial.drawPart( dial.context, part );
}

static void drawDisc( const Dial &dial, Direction d, float distance, int radius, int colour )
{
    AnalogClock::Part part = newPart( AnalogClock::Disc, colour );
    part.radius = static_cast<int16_t>( radius );
    drawAt( dial, part, d, distance );
}

static void drawCircle( const Dial &dial, float radius, int width )
{
    AnalogClock::Part part = newPart( AnalogClock::Circle, FaceConfig::RingColour );
    part.radius = pixel( radius );
    part.width = static_cast<uint8_t>( width );
    dial.drawPart( dial.context, part );
}

// A polygon's next point, `along` pixels in the direction `d` and `across` to its side.
static void addPoint( AnalogClock::Part &part, Direction d, float along, float across )
{
    if ( part.pointCount < AnalogClock::MaxPoints ) {
        part.points[part.pointCount][0] = pixel( along * d.x - across * d.y );
        part.points[part.pointCount][1] = pixel( along * d.y + across * d.x );
        ++part.pointCount;
    }
}

static bool zodiac( const FaceConfig::Page &page )
{
    return page.marks == FaceConfig::ZodiacSigns || page.marks == FaceConfig::ConstellationMarks;
}

static bool numerals( const FaceConfig::Page &page )
{
    return page.marks >= FaceConfig::LatinMarks;
}

// The Half arcs' small dial has no room for numerals and the zodiac.
static bool drawnMarks( const FaceConfig::Page &page )
{
    return page.marks != FaceConfig::NoMarks && ( page.layout != FaceConfig::HalfArcs || !( zodiac( page ) || numerals( page ) ) );
}

// Whether `hour` (1 to 12) is one of the page's positions.
static bool marked( const FaceConfig::Page &page, int hour )
{
    return hour == 12 || page.positions == FaceConfig::AllHours || ( page.positions == FaceConfig::Quarters && hour % 3 == 0 );
}

// Where the ring ends towards the centre; without a ring the dial's edge.
static float ringInside( const Dial &dial )
{
    switch ( dial.page.ring ) {
    case FaceConfig::TickRing:
        return 0.94f * dial.radius;
    case FaceConfig::DotRing:
        return 0.97f * dial.radius - 1;
    case FaceConfig::RailwayRing:
        return 0.93f * dial.radius;
    case FaceConfig::FullRing:
        return dial.radius - 2;
    case FaceConfig::DoubleRing:
        return 0.95f * dial.radius - 1;
    default:
        return dial.radius;
    }
}

static void drawRing( const Dial &dial )
{
    const FaceConfig::Page &page = dial.page;
    const float r = dial.radius;
    if ( page.ring == FaceConfig::FullRing || page.ring == FaceConfig::DoubleRing ) {
        drawCircle( dial, r, 2 );
        if ( page.ring == FaceConfig::DoubleRing ) {
            drawCircle( dial, 0.95f * r, 1 );
        }
        return;
    }
    if ( page.ring == FaceConfig::NoRing ) {
        return;
    }
    const bool railway = page.ring == FaceConfig::RailwayRing;
    if ( railway ) {
        drawCircle( dial, r, 1 );
        drawCircle( dial, 0.93f * r, 1 );
    }
    // A line or a shape takes the place of its tick or dot.
    const bool marksOnRing = page.marks != FaceConfig::NoMarks && !zodiac( page ) && !numerals( page );
    for ( int minute = 0; minute < 60; ++minute ) {
        const int hour = minute == 0 ? 12 : minute / 5;
        if ( !railway && marksOnRing && minute % 5 == 0 && marked( page, hour ) ) {
            continue;
        }
        const Direction d = direction( minute / 60.0f );
        if ( page.ring == FaceConfig::DotRing ) {
            drawDisc( dial, d, 0.97f * r, 1, FaceConfig::RingColour );
        } else {
            drawLine( dial, d, ( railway ? 0.93f : 0.94f ) * r, r, 1, false, FaceConfig::RingColour );
        }
    }
}

// The line or the shape of one hour: at the dial's edge, or inside a ring of circles.
static void drawMark( const Dial &dial, Direction d )
{
    const bool inside = dial.page.ring == FaceConfig::RailwayRing || dial.page.ring == FaceConfig::DoubleRing;
    const float outer = inside ? ringInside( dial ) : dial.radius;
    const int marks = dial.page.marks;
    if ( marks >= FaceConfig::ThickShort && marks <= FaceConfig::ThinLong ) {
        const bool thick = marks == FaceConfig::ThickShort || marks == FaceConfig::ThickLong;
        const bool isLong = marks == FaceConfig::ThickLong || marks == FaceConfig::ThinLong;
        drawLine( dial, d, outer - ( isLong ? s_longMark : s_shortMark ) * dial.radius, outer, scaled( dial, thick ? 5 : 2 ), false,
                  FaceConfig::MarkColour );
    } else if ( marks == FaceConfig::DotMarks || marks == FaceConfig::RoundMarks ) {
        const int size = scaled( dial, marks == FaceConfig::DotMarks ? 4 : 7 );
        drawDisc( dial, d, outer - size - 1, size, FaceConfig::MarkColour );
    } else if ( marks == FaceConfig::DiamondMarks ) {
        AnalogClock::Part part = newPart( AnalogClock::Polygon, FaceConfig::MarkColour );
        const float half = 10 * dial.scale;
        addPoint( part, d, outer, 0 );
        addPoint( part, d, outer - half, half / 2 );
        addPoint( part, d, outer - 2 * half, 0 );
        addPoint( part, d, outer - half, -half / 2 );
        dial.drawPart( dial.context, part );
    } else if ( marks == FaceConfig::TriangleMarks ) {
        // Pointing to the centre.
        AnalogClock::Part part = newPart( AnalogClock::Polygon, FaceConfig::MarkColour );
        addPoint( part, d, outer - 18 * dial.scale, 0 );
        addPoint( part, d, outer, 7 * dial.scale );
        addPoint( part, d, outer, -7 * dial.scale );
        dial.drawPart( dial.context, part );
    }
}

// The farthest distance in the direction `d` at which a box of `width` x `height` stays inside the
// circle of radius `limit`.
static float boxDistance( Direction d, int width, int height, float limit )
{
    const float w = width / 2.0f;
    const float h = height / 2.0f;
    const float b = std::fabs( d.x ) * w + std::fabs( d.y ) * h;
    const float c = w * w + h * h - limit * limit;
    return c >= 0 ? 0 : sqrtf( b * b - c ) - b;
}

// The numerals or signs, all as far from the centre as the widest of them allows.
static void drawNumerals( const Dial &dial )
{
    const FaceConfig::Page &page = dial.page;
    const bool signs = page.marks == FaceConfig::ZodiacSigns;
    AnalogClock::Part part = newPart( signs ? AnalogClock::Sign : AnalogClock::Numeral, FaceConfig::MarkColour );
    part.size = page.marks == FaceConfig::RomanMarks ? 0 : 1;
    if ( dial.radius >= s_largeDial ) {
        ++part.size;
    }
    const float limit = ringInside( dial ) - ( page.ring == FaceConfig::NoRing ? 0 : s_ringGap );
    float distance = dial.radius;
    for ( int pass = 0; pass < 2; ++pass ) {
        for ( int i = 1; i <= 12; ++i ) {
            if ( !signs && !marked( page, i ) ) {
                continue;
            }
            // Aries stands at 1 o'clock, or on the wheel at 9, counter-clockwise.
            const bool wheel = signs && ( page.flags & FaceConfig::ZodiacWheelFlag ) != 0;
            const Direction d = direction( wheel ? ( 10 - i ) / 12.0f : ( i % 12 ) / 12.0f );
            const AodGlyph &glyph = signs ? aodSigns[i - 1] : aodNumerals[page.marks - FaceConfig::LatinMarks][part.size][i - 1];
            if ( pass == 0 ) {
                distance = std::fmin( distance, boxDistance( d, glyph.width, glyph.height, limit ) );
            } else {
                part.value = static_cast<uint8_t>( signs ? i - 1 : i );
                drawAt( dial, part, d, distance );
            }
        }
    }
}

static void drawConstellations( const Dial &dial )
{
    AnalogClock::Part part = newPart( AnalogClock::Figure, FaceConfig::MarkColour );
    part.radius = pixel( std::fmax( 18.0f, s_figureSize * dial.radius ) );
    for ( int i = 0; i < 12; ++i ) {
        part.value = static_cast<uint8_t>( i );
        const float turns = ( dial.page.flags & FaceConfig::ZodiacWheelFlag ) != 0 ? ( 9 - i ) / 12.0f : ( i + 1 ) / 12.0f;
        drawAt( dial, part, direction( turns ), ringInside( dial ) - part.radius - s_ringGap );
    }
}

// A hand towards `d`; its polygons are the mock-up's (mock.py in the design's folder).
static void drawHand( const Dial &dial, Direction d, float length, int width, int colour )
{
    const float w = scaled( dial, static_cast<float>( width ) ) / 2.0f;
    const int hands = dial.page.hands;
    AnalogClock::Part part = newPart( AnalogClock::Polygon, colour );
    if ( hands == FaceConfig::Sword ) {
        addPoint( part, d, 0, 0.5f * w );
        addPoint( part, d, 0.72f * length, 1.3f * w );
        addPoint( part, d, length, 0 );
        addPoint( part, d, 0.72f * length, -1.3f * w );
        addPoint( part, d, 0, -0.5f * w );
    } else if ( hands == FaceConfig::Dauphine ) {
        addPoint( part, d, -8, 0.4f * w );
        addPoint( part, d, 0.25f * length, 1.6f * w );
        addPoint( part, d, length, 0 );
        addPoint( part, d, 0.25f * length, -1.6f * w );
        addPoint( part, d, -8, -0.4f * w );
    } else if ( hands == FaceConfig::Leaf ) {
        const int steps = 10;
        addPoint( part, d, -6, 0 );
        for ( int k = 1; k < 2 * steps; ++k ) {
            // Out along one side, back along the other.
            const float along = ( k <= steps ? k : 2 * steps - k ) / static_cast<float>( steps );
            const float side = k < steps ? 1.0f : ( k == steps ? 0.0f : -1.0f );
            addPoint( part, d, along * length, side == 0 ? 0 : side * 1.8f * w * powf( sinf( static_cast<float>( M_PI ) * along ), 0.8f ) );
        }
    } else if ( hands == FaceConfig::Pencil ) {
        addPoint( part, d, -10, w );
        addPoint( part, d, length - 2.2f * w, w );
        addPoint( part, d, length, 0 );
        addPoint( part, d, length - 2.2f * w, -w );
        addPoint( part, d, -10, -w );
    } else {
        const bool arrow = hands == FaceConfig::ArrowBaton;
        const float head = s_arrowLength * dial.scale;
        drawLine( dial, d, 0, arrow ? length - head : length - w, scaled( dial, static_cast<float>( width ) ), true, colour );
        if ( !arrow ) {
            return;
        }
        addPoint( part, d, length - head - 2, 3.2f * w );
        addPoint( part, d, length, 0 );
        addPoint( part, d, length - head - 2, -3.2f * w );
    }
    dial.drawPart( dial.context, part );
}

void AnalogClock::draw( const FaceConfig::Page &page, int radius, bool timeValid, int hour, int minute, int second, bool secondsHand,
                        DrawPart drawPart, void *context )
{
    const float scale = std::fmin( s_widest, std::fmax( 1.0f, radius / 140.0f ) );
    const Dial dial = { page, static_cast<float>( radius ), scale, drawPart, context };
    drawRing( dial );
    if ( drawnMarks( page ) ) {
        if ( page.marks == FaceConfig::ConstellationMarks ) {
            drawConstellations( dial );
        } else if ( page.marks == FaceConfig::ZodiacSigns || numerals( page ) ) {
            drawNumerals( dial );
        } else {
            for ( int i = 1; i <= 12; ++i ) {
                if ( marked( page, i ) ) {
                    drawMark( dial, direction( ( i % 12 ) / 12.0f ) );
                }
            }
        }
    }
    if ( !timeValid ) {
        return;
    }
    // The hands reach the ring, or the edge without one.
    const float reach = page.ring == FaceConfig::NoRing ? 0.98f * radius : ringInside( dial ) - 1;
    const Direction hours = direction( ( ( hour % 12 ) + minute / 60.0f ) / 12 );
    if ( ( page.flags & FaceConfig::OneHandFlag ) != 0 ) {
        drawHand( dial, hours, reach, 6, FaceConfig::HourColour );
    } else {
        drawHand( dial, hours, s_hourLength * reach, 8, FaceConfig::HourColour );
        drawHand( dial, direction( ( minute + second / 60.0f ) / 60 ), reach, 5, FaceConfig::MinuteColour );
    }
    const Direction centre = {};
    if ( secondsHand ) {
        drawLine( dial, direction( second / 60.0f ), -s_secondTail * dial.radius, reach, 2, true, FaceConfig::SecondColour );
    }
    drawDisc( dial, centre, 0, scaled( dial, 6 ), FaceConfig::HourColour );
    if ( secondsHand ) {
        drawDisc( dial, centre, 0, scaled( dial, 3 ), FaceConfig::SecondColour );
    }
}

bool AnalogClock::polygonRow( const int16_t ( *points )[2], int count, float y, float &left, float &right )
{
    bool found = false;
    for ( int i = 0; i < count; ++i ) {
        const int16_t *a = points[i];
        const int16_t *b = points[( i + 1 ) % count];
        // A level edge is found at its ends, through the edges beside it.
        if ( a[1] == b[1] || y < std::fmin( a[1], b[1] ) || y > std::fmax( a[1], b[1] ) ) {
            continue;
        }
        const float x = a[0] + ( b[0] - a[0] ) * ( y - a[1] ) / ( b[1] - a[1] );
        left = found ? std::fmin( left, x ) : x;
        right = found ? std::fmax( right, x ) : x;
        found = true;
    }
    return found;
}
