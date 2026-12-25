#include "AnalogClock.h"

#include <cmath>

#include "FaceConfig.h"

// Per style: hour and minute hand widths (the One hand style has one hand), as in the mock-up.
static const float s_handWidths[FaceConfig::AnalogStyleCount][2] = { { 6, 4 }, { 12, 8 }, { 5, 3 }, { 6, 0 }, { 7, 4 } };
static const float s_hourLength = 0.55f;
static const float s_minuteLength = 0.85f;
static const float s_oneHandLength = 0.92f;
static const float s_secondLength = 0.9f;
static const float s_secondTail = 0.15f;

namespace
{
struct List
{
    AnalogClock::Segment *out;
    int capacity;
    int count;
};
}

static void add( List &list, float x0, float y0, float x1, float y1, float width, AnalogClock::Role role )
{
    if ( list.count < list.capacity ) {
        list.out[list.count++] = { x0, y0, x1, y1, width, role };
    }
}

// A segment along the direction `turns` of a full circle clockwise from 12 o'clock, from
// `inner` to `outer` times the radius (inner below 0: a tail behind the centre).
static void radial( List &list, float radius, float turns, float inner, float outer, float width, AnalogClock::Role role )
{
    const float a = turns * 2 * static_cast<float>( M_PI );
    const float x = sinf( a );
    const float y = -cosf( a );
    const float x0 = inner == 0 ? 0 : inner * radius * x;
    const float y0 = inner == 0 ? 0 : inner * radius * y;
    add( list, x0, y0, outer * radius * x, outer * radius * y, width, role );
}

int AnalogClock::segments( int style, float radius, int hour, int minute, int second, bool secondsHand, Segment *out,
                           int capacity )
{
    if ( style < 0 || style >= FaceConfig::AnalogStyleCount ) {
        return 0;
    }
    List list = { out, capacity, 0 };
    const bool fine = style == FaceConfig::FineScale || style == FaceConfig::OneHand;
    const int marks = style == FaceConfig::PlainHands ? 0 : ( fine ? 60 : 12 );
    for ( int i = 0; i < marks; ++i ) {
        const bool major = !fine || i % 5 == 0;
        radial( list, radius, static_cast<float>( i ) / marks, major ? 0.86f : 0.93f, 1, major ? 3 : 1,
                major ? MajorMark : MinorMark );
    }
    const float minutes = minute + second / 60.0f;
    const float hours = ( hour % 12 ) + minute / 60.0f;
    if ( style == FaceConfig::OneHand ) {
        radial( list, radius, hours / 12, 0, s_oneHandLength, s_handWidths[style][0], OneHand );
    } else {
        radial( list, radius, hours / 12, 0, s_hourLength, s_handWidths[style][0], HourHand );
        radial( list, radius, minutes / 60, 0, s_minuteLength, s_handWidths[style][1], MinuteHand );
    }
    if ( secondsHand ) {
        // Through the centre, as on the old dial.
        const float turns = second / 60.0f;
        const float a = turns * 2 * static_cast<float>( M_PI );
        add( list, -s_secondTail * radius * sinf( a ), s_secondTail * radius * cosf( a ), s_secondLength * radius * sinf( a ),
             -s_secondLength * radius * cosf( a ), 2, SecondHand );
    }
    return list.count;
}

// --- The composed dial ---------------------------------------------------------------------------

// In the dial's radius.
static const float s_shortMark = 0.88f;
static const float s_longMark = 0.80f;
static const float s_numeralRadius = 0.74f;
static const float s_signRadius = 0.80f;
// In pixels: a numeral does not grow with the dial.
static const int s_frameRadius = 20;
static const int s_frameDiamond = 25;
static const int s_arrowLength = 14;

namespace
{
struct Dial
{
    const FaceConfig::Page &page;
    float radius;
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

static void drawCircle( const Dial &dial, Direction d, float distance, int radius, int width, int colour )
{
    AnalogClock::Part part = newPart( AnalogClock::Circle, colour );
    part.radius = static_cast<int16_t>( radius );
    part.width = static_cast<uint8_t>( width );
    drawAt( dial, part, d, distance );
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

// Whether the page's marks are zodiac signs or constellations, which take the numerals' place.
static bool zodiac( const FaceConfig::Page &page )
{
    return page.marks == FaceConfig::ZodiacSigns || page.marks == FaceConfig::ConstellationMarks;
}

// The Half arcs' small dial has no room for numerals and the zodiac.
static bool numerals( const FaceConfig::Page &page )
{
    return page.numerals != FaceConfig::NoNumerals && !zodiac( page ) && page.layout != FaceConfig::HalfArcs;
}

// Whether the marks are frames around the numerals, off the ring.
static bool framed( const FaceConfig::Page &page )
{
    return numerals( page ) && ( page.marks == FaceConfig::RoundMarks || page.marks == FaceConfig::DiamondMarks );
}

// Whether `hour` (1 to 12) is one of the page's positions.
static bool marked( const FaceConfig::Page &page, int hour )
{
    return hour == 12 || page.positions == FaceConfig::AllHours || ( page.positions == FaceConfig::Quarters && hour % 3 == 0 );
}

static void drawRing( const Dial &dial )
{
    const FaceConfig::Page &page = dial.page;
    const float r = dial.radius;
    const Direction centre = {};
    if ( page.ring == FaceConfig::FullRing || page.ring == FaceConfig::DoubleRing ) {
        drawCircle( dial, centre, 0, pixel( r ), 2, FaceConfig::RingColour );
        if ( page.ring == FaceConfig::DoubleRing ) {
            drawCircle( dial, centre, 0, pixel( 0.95f * r ), 1, FaceConfig::RingColour );
        }
        return;
    }
    if ( page.ring == FaceConfig::NoRing ) {
        return;
    }
    const bool railway = page.ring == FaceConfig::RailwayRing;
    if ( railway ) {
        drawCircle( dial, centre, 0, pixel( r ), 1, FaceConfig::RingColour );
        drawCircle( dial, centre, 0, pixel( 0.93f * r ), 1, FaceConfig::RingColour );
    }
    // A mark on the ring takes the place of its tick or dot.
    const bool marksOnRing = page.marks != FaceConfig::NoMarks && !zodiac( page ) && !framed( page );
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

// The mark of one hour on the ring.
static void drawMark( const Dial &dial, Direction d )
{
    const float r = dial.radius;
    const int marks = dial.page.marks;
    if ( marks >= FaceConfig::ThickShort && marks <= FaceConfig::ThinLong ) {
        const bool thick = marks == FaceConfig::ThickShort || marks == FaceConfig::ThickLong;
        const bool isLong = ( marks == FaceConfig::ThickLong || marks == FaceConfig::ThinLong ) && !numerals( dial.page );
        drawLine( dial, d, ( isLong ? s_longMark : s_shortMark ) * r, r, thick ? 5 : 2, false, FaceConfig::MarkColour );
    } else if ( marks == FaceConfig::DotMarks ) {
        drawDisc( dial, d, 0.93f * r, 4, FaceConfig::MarkColour );
    } else if ( marks == FaceConfig::RoundMarks ) {
        drawDisc( dial, d, 0.92f * r, 6, FaceConfig::MarkColour );
    } else if ( marks == FaceConfig::DiamondMarks ) {
        AnalogClock::Part part = newPart( AnalogClock::Polygon, FaceConfig::MarkColour );
        const float middle = 0.91f * r;
        addPoint( part, d, middle + 9, 0 );
        addPoint( part, d, middle, 4.5f );
        addPoint( part, d, middle - 9, 0 );
        addPoint( part, d, middle, -4.5f );
        dial.drawPart( dial.context, part );
    } else if ( marks == FaceConfig::TriangleMarks ) {
        // Pointing to the centre.
        AnalogClock::Part part = newPart( AnalogClock::Polygon, FaceConfig::MarkColour );
        const float middle = 0.90f * r;
        addPoint( part, d, middle - 8, 0 );
        addPoint( part, d, middle + 9, 6 );
        addPoint( part, d, middle + 9, -6 );
        dial.drawPart( dial.context, part );
    }
}

// The numeral of one hour, with its frame.
static void drawNumeral( const Dial &dial, Direction d, int hour )
{
    float distance = s_numeralRadius * dial.radius;
    if ( dial.page.numerals == FaceConfig::RomanNumerals ) {
        // The long ones are up to 50 px wide: farther from the marks.
        distance = std::fmin( distance, s_shortMark * dial.radius - 25 );
    }
    if ( framed( dial.page ) && dial.page.marks == FaceConfig::RoundMarks ) {
        drawCircle( dial, d, distance, s_frameRadius, 2, FaceConfig::MarkColour );
    } else if ( framed( dial.page ) ) {
        // Upright, not turned with the hour.
        static const int s_corners[4][2] = { { 0, -s_frameDiamond }, { s_frameDiamond, 0 }, { 0, s_frameDiamond }, { -s_frameDiamond, 0 } };
        AnalogClock::Part part = newPart( AnalogClock::Polygon, FaceConfig::MarkColour );
        part.width = 2;
        part.pointCount = 4;
        for ( int i = 0; i < 4; ++i ) {
            part.points[i][0] = static_cast<int16_t>( pixel( distance * d.x ) + s_corners[i][0] );
            part.points[i][1] = static_cast<int16_t>( pixel( distance * d.y ) + s_corners[i][1] );
        }
        dial.drawPart( dial.context, part );
    }
    AnalogClock::Part part = newPart( AnalogClock::Numeral, FaceConfig::NumeralColour );
    part.value = static_cast<uint8_t>( hour );
    part.framed = framed( dial.page );
    drawAt( dial, part, d, distance );
}

static void drawZodiac( const Dial &dial )
{
    const bool signs = dial.page.marks == FaceConfig::ZodiacSigns;
    AnalogClock::Part part = newPart( signs ? AnalogClock::Sign : AnalogClock::Figure, FaceConfig::MarkColour );
    if ( !signs ) {
        part.radius = pixel( std::fmax( 18.0f, 0.157f * dial.radius ) );
    }
    for ( int i = 0; i < 12; ++i ) {
        part.value = static_cast<uint8_t>( i );
        const float turns = ( dial.page.flags & FaceConfig::ZodiacWheelFlag ) != 0 ? ( 9 - i ) / 12.0f : ( i + 1 ) / 12.0f;
        drawAt( dial, part, direction( turns ), ( signs ? s_signRadius : s_numeralRadius ) * dial.radius );
    }
}

// A hand towards `d`; its polygons are the mock-up's (mock.py in the design's folder).
static void drawHand( const Dial &dial, Direction d, float length, int width, int colour )
{
    const float w = width / 2.0f;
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
        drawLine( dial, d, 0, arrow ? length - s_arrowLength : length, width, true, colour );
        if ( !arrow ) {
            return;
        }
        addPoint( part, d, length - s_arrowLength - 2, 3.2f * w );
        addPoint( part, d, length, 0 );
        addPoint( part, d, length - s_arrowLength - 2, -3.2f * w );
    }
    dial.drawPart( dial.context, part );
}

void AnalogClock::draw( const FaceConfig::Page &page, int radius, bool timeValid, int hour, int minute, int second, bool secondsHand,
                        DrawPart drawPart, void *context )
{
    const Dial dial = { page, static_cast<float>( radius ), drawPart, context };
    drawRing( dial );
    if ( zodiac( page ) && page.layout != FaceConfig::HalfArcs ) {
        drawZodiac( dial );
    }
    for ( int i = 1; i <= 12; ++i ) {
        if ( !marked( page, i ) ) {
            continue;
        }
        const Direction d = direction( ( i % 12 ) / 12.0f );
        if ( !framed( page ) ) {
            drawMark( dial, d );
        }
        if ( numerals( page ) ) {
            drawNumeral( dial, d, i );
        }
    }
    if ( !timeValid ) {
        return;
    }
    const Direction hours = direction( ( ( hour % 12 ) + minute / 60.0f ) / 12 );
    if ( ( page.flags & FaceConfig::OneHandFlag ) != 0 ) {
        drawHand( dial, hours, s_oneHandLength * dial.radius, 6, FaceConfig::HourColour );
    } else {
        drawHand( dial, hours, s_hourLength * dial.radius, 8, FaceConfig::HourColour );
        drawHand( dial, direction( ( minute + second / 60.0f ) / 60 ), s_minuteLength * dial.radius, 5, FaceConfig::MinuteColour );
    }
    const Direction centre = {};
    if ( secondsHand ) {
        drawLine( dial, direction( second / 60.0f ), -s_secondTail * dial.radius, s_secondLength * dial.radius, 2, true, FaceConfig::SecondColour );
    }
    drawDisc( dial, centre, 0, 6, FaceConfig::HourColour );
    if ( secondsHand ) {
        drawDisc( dial, centre, 0, 3, FaceConfig::SecondColour );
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
