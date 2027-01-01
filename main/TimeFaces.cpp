#include "TimeFaces.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "Astrolabe.h"
#include "Astronomy.h"
#include "Dates.h"
#include "Earth.h"
#include "KpSymbol.h"
#include "Language.h"
#include "SevenSegment.h"

namespace
{
struct Point
{
    float x;
    float y;
};

struct Face
{
    const FaceConfig::Page &page;
    const TimeFaces::Input &in;
    float radius;
    AnalogClock::DrawPart drawPart;
    void *context;
};

// The colours' meaning on a time face.
enum Colour
{
    ToCome = FaceConfig::RingColour,
    Passed = FaceConfig::MarkColour,
    Digits = FaceConfig::DigitColour,
    Now = FaceConfig::HourColour,
    Amount = FaceConfig::MinuteColour,
    CometColour = FaceConfig::SecondColour
};
}

// `turns` of a full circle clockwise from 12 o'clock, `r` from the centre.
static Point at( float turns, float r )
{
    const float a = turns * 2 * static_cast<float>( M_PI );
    return { r * sinf( a ), -r * cosf( a ) };
}

static Point between( Point a, Point b, float t )
{
    return { a.x + ( b.x - a.x ) * t, a.y + ( b.y - a.y ) * t };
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

static void drawLine( const Face &face, Point a, Point b, float width, int colour, bool round = false )
{
    AnalogClock::Part part = newPart( AnalogClock::Line, colour );
    part.x0 = pixel( a.x );
    part.y0 = pixel( a.y );
    part.x1 = pixel( b.x );
    part.y1 = pixel( b.y );
    part.width = static_cast<uint8_t>( std::fmax( 1.0f, roundf( width ) ) );
    part.round = round;
    face.drawPart( face.context, part );
}

static void drawDisc( const Face &face, Point p, float radius, int colour, int fade = 0 )
{
    AnalogClock::Part part = newPart( AnalogClock::Disc, colour );
    part.x0 = pixel( p.x );
    part.y0 = pixel( p.y );
    part.radius = pixel( std::fmax( 1.0f, radius ) );
    part.fade = static_cast<uint8_t>( fade );
    face.drawPart( face.context, part );
}

static void drawCircle( const Face &face, Point p, float radius, int width, int colour )
{
    AnalogClock::Part part = newPart( AnalogClock::Circle, colour );
    part.x0 = pixel( p.x );
    part.y0 = pixel( p.y );
    part.radius = pixel( radius );
    part.width = static_cast<uint8_t>( width );
    face.drawPart( face.context, part );
}

static void drawPolygon( const Face &face, const Point *points, int count, int width, int colour,
                         AnalogClock::Pattern pattern = AnalogClock::Solid, int fade = 0 )
{
    AnalogClock::Part part = newPart( AnalogClock::Polygon, colour );
    part.width = static_cast<uint8_t>( width );
    part.pattern = pattern;
    part.fade = static_cast<uint8_t>( fade );
    part.pointCount = static_cast<int16_t>( count );
    for ( int i = 0; i < count && i < AnalogClock::MaxPoints; ++i ) {
        part.points[i][0] = pixel( points[i].x );
        part.points[i][1] = pixel( points[i].y );
    }
    face.drawPart( face.context, part );
}

static void drawText( const Face &face, Point p, int size, const char *text, int colour, int fade = 0 )
{
    AnalogClock::Part part = newPart( AnalogClock::Text, colour );
    part.x0 = pixel( p.x );
    part.y0 = pixel( p.y );
    part.size = static_cast<uint8_t>( size );
    part.fade = static_cast<uint8_t>( fade );
    snprintf( part.text, sizeof( part.text ), "%s", text );
    face.drawPart( face.context, part );
}

static void drawNumber( const Face &face, Point p, int size, int number, int colour )
{
    char text[12];
    snprintf( text, sizeof( text ), "%d", number );
    drawText( face, p, size, text, colour );
}

// From `from` to `to` turns clockwise.
static void drawSector( const Face &face, float from, float to, float outer, float inner, int width, int colour, int fade = 0 )
{
    AnalogClock::Part part = newPart( AnalogClock::Sector, colour );
    const int start = static_cast<int>( lroundf( from * 360 ) );
    const int span = static_cast<int>( lroundf( to * 360 ) ) - start;
    if ( span <= 0 ) {
        return;
    }
    part.from = static_cast<int16_t>( ( start % 360 + 360 ) % 360 );
    part.span = static_cast<int16_t>( span < 360 ? span : 360 );
    part.radius = pixel( outer );
    part.thickness = static_cast<int16_t>( part.radius - pixel( inner ) );
    part.width = static_cast<uint8_t>( width );
    part.fade = static_cast<uint8_t>( fade );
    face.drawPart( face.context, part );
}

// ---- Division and Calendar: rows of boxes, the present one opening into the next row. ----

static const int s_rowLeft = -180;
static const int s_rowWidth = 360;
static const int s_darkest = 185;  // the always-on face leaves out more

namespace
{
// The present box of a row, from `left` to `right`, and the row's boxes from `top` to `bottom`.
struct Opening
{
    float left;
    float right;
    int bottom;
};

// The number above a row's present box, and the rectangle it keeps free.
struct Label
{
    float x;
    int y;
    float halfWidth;
    int halfHeight;
};
}

// `state` below 0: passed, 0: now, above 0: to come.
static void drawBox( const Face &face, float left, float width, int top, int height, int state, int fade = 0 )
{
    AnalogClock::Part part = newPart( AnalogClock::Box, state < 0 ? Passed : ( state == 0 ? Amount : ToCome ) );
    part.x0 = static_cast<int16_t>( pixel( left ) + 1 );
    part.x1 = static_cast<int16_t>( pixel( left + width ) - 2 );
    part.y0 = static_cast<int16_t>( top );
    part.y1 = static_cast<int16_t>( top + height - 1 );
    part.width = state > 0 ? 1 : 0;
    part.fade = static_cast<uint8_t>( fade );
    face.drawPart( face.context, part );
}

// A row that comes from the past and goes to the future, now in the middle.
static Opening drawEndless( const Face &face, int top, int height, float width, int reach )
{
    for ( int k = -reach; k <= reach; ++k ) {
        drawBox( face, -width / 2 + k * width, width, top, height, k, 255 * std::abs( k ) / ( reach + 1 ) );
    }
    return { -width / 2, width / 2, top + height };
}

// A row of `count` parts, the `index`-th now, every `every`-th longer. The passed ones come out of the dark.
static Opening drawParts( const Face &face, int top, int height, int count, int index, int every, int tail )
{
    const float width = static_cast<float>( s_rowWidth ) / count;
    // At the start of a row only a few steps of the whole scale.
    const int scale = std::max( index, count / 4 );
    for ( int i = 0; i < count; ++i ) {
        const int fade = i < index ? s_darkest * ( index - i ) / scale : 0;
        drawBox( face, s_rowLeft + i * width, width, top, height + ( i % every == 0 ? tail : 0 ), i - index, fade );
    }
    return { s_rowLeft + index * width, s_rowLeft + ( index + 1 ) * width, top + height };
}

// The label of the box in the middle of `left` and `right`, inside the row's ends.
static Label labelAbove( float middle, int y, float halfWidth, int halfHeight )
{
    const float limit = s_rowWidth / 2.0f - halfWidth;
    return { std::fmax( -limit, std::fmin( limit, middle ) ), y, halfWidth, halfHeight };
}

// From `a` to `b`, leaving out what lies in the label's rectangle.
static void drawAround( const Face &face, Point a, Point b, const Label &label )
{
    float first = 0;
    float last = 1;
    const float from[2] = { a.x - label.x, a.y - label.y };
    const float step[2] = { b.x - a.x, b.y - a.y };
    const float half[2] = { label.halfWidth + 4, label.halfHeight + 2.0f };
    for ( int axis = 0; axis < 2; ++axis ) {
        if ( std::fabs( step[axis] ) < 0.01f ) {
            if ( std::fabs( from[axis] ) > half[axis] ) {
                last = -1;
            }
            continue;
        }
        const float t0 = ( -half[axis] - from[axis] ) / step[axis];
        const float t1 = ( half[axis] - from[axis] ) / step[axis];
        first = std::fmax( first, std::fmin( t0, t1 ) );
        last = std::fmin( last, std::fmax( t0, t1 ) );
    }
    if ( last <= first ) {
        drawLine( face, a, b, 1, Amount );
        return;
    }
    if ( first > 0.02f ) {
        drawLine( face, a, between( a, b, first ), 1, Amount );
    }
    if ( last < 0.98f ) {
        drawLine( face, between( a, b, last ), b, 1, Amount );
    }
}

// The lines from the present box of a row to the ends of the next one at `top`.
static void drawOpening( const Face &face, const Opening &box, int top, const Label &label )
{
    const float y0 = box.bottom + 3.0f;
    const float y1 = top - 4.0f;
    drawAround( face, { box.left + 1, y0 }, { s_rowLeft, y1 }, label );
    drawAround( face, { box.right - 1, y0 }, { static_cast<float>( s_rowLeft + s_rowWidth ), y1 }, label );
}

static const int s_divisionTop = -139;
static const int s_divisionStep = 124;
static const int s_divisionHeight = 42;

static void drawDivision( const Face &face )
{
    const int height = s_divisionHeight;
    Opening box = drawEndless( face, s_divisionTop, height, 24, 7 );
    char text[8];
    snprintf( text, sizeof( text ), "%02d", face.in.hour );
    drawText( face, { 0, s_divisionTop - 24.0f }, 2, text, Digits );
    for ( int side = -1; side <= 1; side += 2 ) {
        drawNumber( face, { side * 96.0f, s_divisionTop - 15.0f }, 0, ( face.in.hour + side * 4 + 24 ) % 24, ToCome );
    }
    const int values[2] = { face.in.minute, face.in.second };
    for ( int row = 0; row < ( face.in.seconds ? 2 : 1 ); ++row ) {
        const int top = s_divisionTop + ( row + 1 ) * s_divisionStep;
        const Opening next = drawParts( face, top, height, 60, values[row], 5, 6 );
        const Label label = labelAbove( ( next.left + next.right ) / 2, top - 24, 22, 14 );
        drawOpening( face, box, top, label );
        snprintf( text, sizeof( text ), "%02d", values[row] );
        drawText( face, { label.x, static_cast<float>( label.y ) }, 2, text, Digits );
        box = next;
    }
}

static const int s_calendarTop = -197;
static const int s_calendarStep = 70;
static const int s_calendarHeight = 22;

static void drawCalendar( const Face &face )
{
    const TimeFaces::Input &in = face.in;
    char text[12];
    snprintf( text, sizeof( text ), "%d", in.year );
    Opening box = drawEndless( face, s_calendarTop, s_calendarHeight, 36, 4 );
    drawText( face, { 0, s_calendarTop - 17.0f }, 1, text, Digits );
    const int counts[5] = { 12, Dates::daysInMonth( in.year, in.month ), 24, 60, 60 };
    const int indices[5] = { in.month - 1, in.day - 1, in.hour, in.minute, in.second };
    const int every[5] = { 3, 7, 6, 5, 5 };
    for ( int row = 0; row < ( in.seconds ? 5 : 4 ); ++row ) {
        const int top = s_calendarTop + ( row + 1 ) * s_calendarStep;
        const Opening next = drawParts( face, top, s_calendarHeight, counts[row], indices[row], every[row], 5 );
        if ( row == 0 ) {
            snprintf( text, sizeof( text ), "%s", Language::shortMonth( in.month ) );
        } else {
            snprintf( text, sizeof( text ), row == 1 ? "%d" : "%02d", row == 1 ? in.day : indices[row] );
        }
        const Label label = labelAbove( ( next.left + next.right ) / 2, top - 17, row == 0 ? 24 : 16, 11 );
        drawOpening( face, box, top, label );
        drawText( face, { label.x, static_cast<float>( label.y ) }, 1, text, Digits );
        box = next;
    }
}

// ---- Hourglass and Sand star. ----

// An upright flame: a disc and a tip above it.
static void drawFlame( const Face &face, Point p, float radius, float tall, int colour )
{
    drawDisc( face, p, radius, colour );
    // Where the lines from the tip touch the disc.
    const float turn = acosf( radius / tall ) / ( 2 * static_cast<float>( M_PI ) );
    const Point left = at( -turn, radius );
    const Point right = at( turn, radius );
    const Point flame[3] = { { p.x, p.y - tall }, { p.x + right.x, p.y + right.y }, { p.x + left.x, p.y + left.y } };
    drawPolygon( face, flame, 3, 0, colour );
}

static void drawHourglass( const Face &face )
{
    const float k = face.radius / 184;
    const float height = 92 * k;
    const float width = 60 * k;
    const float neck = 4 * k;
    // The sand's levels, so that its area goes with the minutes.
    const float level = height * sqrtf( 1 - face.in.minute / 60.0f );
    const float half = neck + ( width - neck ) * level / height;
    const Point upper[3] = { { -half, -level }, { half, -level }, { 0, 0 } };
    if ( level > 2 ) {
        drawPolygon( face, upper, 3, 0, Amount, AnalogClock::Sand );
    }
    const Point lower[4] = { { -half, level }, { half, level }, { width, height }, { -width, height } };
    if ( height - level > 1 ) {
        drawPolygon( face, lower, 4, 0, Amount, AnalogClock::Sand );
    }
    drawLine( face, { 0, 0 }, { 0, level }, 2, Amount );
    for ( int side = -1; side <= 1; side += 2 ) {
        drawLine( face, { side * width, -height }, { side * neck, 0 }, 3, Now, true );
        drawLine( face, { side * neck, 0 }, { side * width, height }, 3, Now, true );
        drawLine( face, { -width - 10 * k, side * height }, { width + 10 * k, side * height }, 6, Now, true );
    }
    const int passed = ( face.in.hour + 11 ) % 12 + 1;
    for ( int i = 1; i <= 12; ++i ) {
        // Lower than its place, as the tip reaches up.
        Point p = at( i / 12.0f, 158 * k );
        p.y += 5 * k;
        if ( i > passed ) {
            drawDisc( face, p, 3.5f * k, ToCome );
            continue;
        }
        const bool now = i == passed;
        drawFlame( face, p, ( now ? 13 : 10 ) * k, ( now ? 32 : 25 ) * k, Amount );
        drawFlame( face, { p.x, p.y + 3 * k }, ( now ? 7 : 5 ) * k, ( now ? 17 : 12 ) * k, now ? Now : Passed );
    }
}

// The 24 triangles, four in each tip from the top clockwise (the outermost, the left, the middle and
// the right one), in the order they fill: from the bottom row up, in a row the outer ones first, right then left.
static const uint8_t s_starOrder[24] = { 12, 13, 15, 14, 8, 16, 10, 18, 11, 17, 9, 19, 7, 21, 4, 20, 6, 22, 5, 23, 3, 1, 2, 0 };

// Triangle `index` of the star with its tips at `radius`, its sides moved in by `inset`.
static void starTriangle( int index, float radius, float inset, Point triangle[3] )
{
    const float tip = static_cast<float>( index / 4 );
    const float inner = radius / sqrtf( 3 );
    const Point a = at( tip / 6, radius );
    const Point b = at( tip / 6 - 1 / 12.0f, inner );
    const Point c = at( tip / 6 + 1 / 12.0f, inner );
    const Point ab = between( a, b, 0.5f );
    const Point ac = between( a, c, 0.5f );
    const Point bc = between( b, c, 0.5f );
    const Point corners[4][3] = { { a, ab, ac }, { ab, b, bc }, { ab, bc, ac }, { ac, bc, c } };
    Point middle = {};
    for ( int i = 0; i < 3; ++i ) {
        triangle[i] = corners[index % 4][i];
        middle.x += triangle[i].x / 3;
        middle.y += triangle[i].y / 3;
    }
    const float reach = hypotf( triangle[0].x - middle.x, triangle[0].y - middle.y );
    for ( int i = 0; i < 3; ++i ) {
        triangle[i] = between( triangle[i], middle, inset / reach );
    }
}

static float area( const Point *points, int count )
{
    float sum = 0;
    for ( int i = 0; i < count; ++i ) {
        const Point &a = points[i];
        const Point &b = points[( i + 1 ) % count];
        sum += a.x * b.y - b.x * a.y;
    }
    return std::fabs( sum ) / 2;
}

static const int s_mostCorners = 6;  // the hexagon's

// The part of a convex polygon below row `y`: up to two points more.
static int below( const Point *points, int count, float y, Point *out )
{
    int found = 0;
    for ( int i = 0; i < count; ++i ) {
        const Point &a = points[i];
        const Point &b = points[( i + 1 ) % count];
        if ( a.y >= y ) {
            out[found++] = a;
        }
        if ( ( a.y >= y ) != ( b.y >= y ) ) {
            out[found++] = between( a, b, ( y - a.y ) / ( b.y - a.y ) );
        }
    }
    return found;
}

// The lower `part` (0 to 1) of a convex polygon's area as sand.
static void drawSand( const Face &face, const Point *points, int count, float part )
{
    float top = points[0].y;
    float bottom = top;
    for ( int i = 1; i < count; ++i ) {
        top = std::fmin( top, points[i].y );
        bottom = std::fmax( bottom, points[i].y );
    }
    Point sand[s_mostCorners + 2];
    const float full = area( points, count );
    float low = top;
    float high = bottom;
    for ( int i = 0; i < 12; ++i ) {
        const float y = ( low + high ) / 2;
        const int found = below( points, count, y, sand );
        if ( area( sand, found ) > part * full ) {
            low = y;
        } else {
            high = y;
        }
    }
    const int found = below( points, count, part >= 1 ? top : high, sand );
    if ( part > 0 && found >= 3 ) {
        drawPolygon( face, sand, found, 0, Amount, AnalogClock::Sand );
    }
}

static void drawSandStar( const Face &face )
{
    const float radius = face.radius;
    const float inset = 6 * radius / 192;
    Point now[3] = {};
    for ( int i = 0; i < 24; ++i ) {
        Point triangle[3];
        starTriangle( s_starOrder[i], radius, inset, triangle );
        if ( i == face.in.hour ) {
            for ( int k = 0; k < 3; ++k ) {
                now[k] = triangle[k];
            }
        } else {
            drawPolygon( face, triangle, 3, i < face.in.hour ? 0 : 1, i < face.in.hour ? Passed : ToCome );
        }
    }
    const float part = face.in.minute / 60.0f;
    drawSand( face, now, 3, part );
    drawPolygon( face, now, 3, 2, Amount );
    Point hexagon[s_mostCorners];
    for ( int i = 0; i < 6; ++i ) {
        hexagon[i] = at( i / 6.0f + 1 / 12.0f, radius / 2 );
    }
    drawSand( face, hexagon, 6, 1 - part );
    drawPolygon( face, hexagon, 6, 2, Now );
    // Grains on their way from the hexagon to the hour's triangle.
    const Point goal = { ( now[0].x + now[1].x + now[2].x ) / 3, ( now[0].y + now[1].y + now[2].y ) / 3 };
    const float far = hypotf( goal.x, goal.y );
    for ( float r = radius / 2 + 4; r < far - 4; r += 7 ) {
        drawDisc( face, { goal.x * r / far, goal.y * r / far }, 1, Amount );
    }
}

// ---- Spiral and Tower, with a comet for the seconds. ----

static const int s_cometSteps = 48;

namespace
{
struct CometTrack
{
    float radius;
    float tail;  // turns
};
}

static CometTrack comet( const FaceConfig::Page &page, float radius )
{
    if ( page.clock == FaceConfig::SpiralFace ) {
        return { 183 * radius / 189, 0.15f };
    }
    return { 172 * radius / 178, 0.15f };
}

static const float s_cometHead = 4.5f;

static void drawComet( const Face &face )
{
    const CometTrack path = comet( face.page, face.radius );
    for ( int k = s_cometSteps; k >= 0; --k ) {
        const float light = 1 - static_cast<float>( k ) / s_cometSteps;
        const float turn = face.in.cometSecond / 60 - path.tail * ( 1 - light );
        drawDisc( face, at( turn, path.radius ), s_cometHead * ( 0.25f + 0.75f * light ), CometColour, static_cast<int>( 255 * ( 1 - light * light ) ) );
    }
}

static void drawSpiral( const Face &face )
{
    const TimeFaces::Input &in = face.in;
    const float k = face.radius / 189;
    const float now = in.hour + in.minute / 60.0f;
    // A turn is 12 hours, so that an hour stands where a clock has it.
    const float turnRadius = 116 * k;
    const float turnStep = 38 * k;
    const float half = 9.5f * k;
    for ( int i = in.hour - 12; i <= in.hour + 13; ++i ) {
        const float away = i + 0.5f - now;
        const float shade = ( std::fabs( away ) - 7 ) / 6;
        if ( shade > 0.95f ) {
            continue;
        }
        const int fade = shade > 0 ? static_cast<int>( 255 * shade ) : 0;
        const float r = turnRadius + turnStep * away / 12;
        const float from = ( i + 0.05f ) / 12;
        if ( i < in.hour ) {
            drawSector( face, from, from + 0.075f, r + half, r - half, 0, Passed, fade );
            continue;
        }
        if ( i == in.hour ) {
            drawSector( face, from, from + 0.075f * in.minute / 60, r + half, r - half, 0, Amount );
        }
        drawSector( face, from, from + 0.075f, r + half, r - half, i == in.hour ? 2 : 1, i == in.hour ? Amount : ToCome, fade );
    }
    // Midnight, on the turn where it lies: the upright line that parts two days.
    const bool ahead = in.hour >= 12;
    const float midnight = turnRadius + turnStep * ( ( ahead ? 24 : 0 ) - now ) / 12;
    const float top = -207;
    drawLine( face, { 0, -midnight + 16 * k }, { 0, top }, 3, Now );
    int year = 0;
    int month = 0;
    int day = 0;
    const int today = Dates::dayNumber( in.year, in.month, in.day );
    Dates::civil( ahead ? today + 1 : today - 1, year, month, day );
    drawNumber( face, { -30, top + 10 }, 1, ahead ? in.day : day, ahead ? Digits : ToCome );
    drawNumber( face, { 30, top + 10 }, 1, ahead ? day : in.day, ahead ? ToCome : Digits );
    char text[8];
    snprintf( text, sizeof( text ), "%02d:%02d", in.hour, in.minute );
    drawText( face, { 0, 0 }, k < 0.9f ? 1 : 2, text, Digits );
    if ( in.seconds ) {
        drawComet( face );
    }
}

static void drawTower( const Face &face )
{
    const TimeFaces::Input &in = face.in;
    const float k = face.radius / 178;
    const float shaft = 40 * k;
    const int now = in.hour % 12;
    for ( int i = 0; i < 12; ++i ) {
        // Each step is a little higher, so nearer to the eye: larger and lighter.
        const float outer = ( 100 + 2.4f * i ) * k;
        const int fade = 45 - 45 * i / 11;
        const float from = ( i + 0.04f ) / 12;
        const float to = ( i + 0.96f ) / 12;
        if ( i == now ) {
            drawSector( face, from, to, outer, shaft, 0, Amount );
        } else if ( i < now ) {
            // Tiled, as the panel shimmers in large grey areas.
            Point step[8];
            for ( int p = 0; p < 6; ++p ) {
                step[p] = at( from + ( to - from ) * p / 5, outer );
            }
            step[6] = at( to, shaft );
            step[7] = at( from, shaft );
            drawPolygon( face, step, 8, 0, Passed, AnalogClock::Tiles, fade );
        } else {
            drawSector( face, from, to, outer, shaft, 1, ToCome, fade );
        }
    }
    drawLine( face, at( 0, shaft ), at( 0, 134 * k ), 3, Now );
    if ( in.seconds ) {
        drawComet( face );
    }
    // A torch for each minute on the tower's wall, lit once the minute has come.
    for ( int i = 0; i < 60; ++i ) {
        const float turn = i / 60.0f;
        const bool large = i % 5 == 0;
        if ( i > in.minute ) {
            drawDisc( face, at( turn, 150 * k ), large ? 2 : 1, ToCome );
            continue;
        }
        // The flame: thick below, a thin tip.
        const float tall = ( large ? 9 : 6 ) * k;
        drawLine( face, at( turn, 150 * k - 0.4f * tall ), at( turn, 150 * k + 0.2f * tall ), large ? 6 : 4, Amount, true );
        drawLine( face, at( turn, 150 * k ), at( turn, 150 * k + tall ), large ? 3 : 2, Amount, true );
    }
}

// ---- The 24-hour dial. ----

// The place of an hour of the watch's time: noon at the top.
static float dayTurn( float hour )
{
    return ( hour - 12 ) / 24;
}

static void drawDayDial( const Face &face )
{
    const TimeFaces::Input &in = face.in;
    const bool ring = face.page.outerRing != FaceConfig::NoOuterRing && in.located && in.sunKnown;
    // Without an outer ring the rest takes its room.
    const float k = face.radius / ( ring ? 180 : 146 );
    if ( in.located && in.sunKnown ) {
        const float day = in.sunset - in.sunrise + ( in.sunset < in.sunrise ? 24 : 0 );
        const float rise = dayTurn( in.sunrise );
        drawSector( face, rise, rise + day / 24, 124 * k, 112 * k, 0, Amount );
        drawSector( face, rise + day / 24, rise + 1, 124 * k, 112 * k, 0, ToCome );
    }
    for ( int i = 0; i < 24; ++i ) {
        const float turn = dayTurn( static_cast<float>( i ) );
        drawLine( face, at( turn, 131 * k ), at( turn, ( i % 6 == 0 ? 145 : 139 ) * k ), i % 6 == 0 ? 3 : 2, Passed );
        if ( i % 2 == 0 ) {
            drawNumber( face, at( turn, 94 * k ), ring ? 0 : 1, i, Digits );
        }
    }
    const float outer = 166 * k;
    if ( ring && face.page.outerRing == FaceConfig::JapaneseRing ) {
        const float day = in.sunset - in.sunrise + ( in.sunset < in.sunrise ? 24 : 0 );
        for ( int i = 0; i < 12; ++i ) {
            // The short nights of high latitudes: only every second or third animal has room.
            const float step = 2 * static_cast<float>( M_PI ) * outer * ( i < 6 ? day : 24 - day ) / 24 / 6;
            if ( i % 6 % ( step >= 27 ? 1 : ( step >= 13.5f ? 2 : ( step >= 9 ? 3 : 6 ) ) ) != 0 ) {
                continue;
            }
            const float hour = i < 6 ? in.sunrise + day * i / 6 : in.sunset + ( 24 - day ) * ( i - 6 ) / 6;
            AnalogClock::Part part = newPart( AnalogClock::Animal, i % 6 == 0 ? Amount : Digits );
            const Point p = at( dayTurn( hour ), outer );
            part.x0 = pixel( p.x );
            part.y0 = pixel( p.y );
            part.value = static_cast<uint8_t>( i );
            face.drawPart( face.context, part );
        }
    } else if ( ring ) {
        const int count = face.page.outerRing == FaceConfig::ItalianRing ? 24 : 12;
        for ( int i = 1; i <= 24; ++i ) {
            const int number = ( i - 1 ) % count + 1;
            drawNumber( face, at( dayTurn( in.lastSunset + i ), outer ), 0, number, number == count ? Amount : Digits );
        }
    }
    const float turn = dayTurn( in.hour + in.minute / 60.0f );
    drawLine( face, at( turn + 0.5f, 14 * k ), at( turn, 139 * k ), 5, Now, true );
    drawDisc( face, { 0, 0 }, 7 * k, Now );
}

// ---- The sundial by day, the nocturnal by night. ----

// Near the equator a level sundial has no hours to tell apart: its lines stay as at this latitude.
static const float s_leastLatitude = 15;

// The angle in turns of the hour line or the shadow at `hour` of the apparent solar time.
static float shadowTurn( const TimeFaces::Input &in, float hour )
{
    const double latitude = std::fmax( s_leastLatitude, std::fabs( in.latitude ) );
    const float turn = static_cast<float>( Astrolabe::sundialAngle( latitude, ( hour - 12 ) * 15 ) / 360 );
    return in.south ? -turn : turn;
}

static void drawSundial( const Face &face )
{
    const TimeFaces::Input &in = face.in;
    const float k = face.radius / 189;
    const Point foot = { 0, 95 * k };
    // From the foot to the face's edge in a direction.
    const auto reach = [&]( float turn ) {
        const Point d = at( turn, 1 );
        const float b = foot.y * d.y;
        return std::fmin( 186 * k, sqrtf( b * b + face.radius * face.radius - foot.y * foot.y ) - b );
    };
    const auto place = [&]( float turn, float r ) {
        const Point p = at( turn, r );
        return Point{ foot.x + p.x, foot.y + p.y };
    };
    const float now = in.solarSeconds / 3600.0f;
    // The hours with the Sun up, as far as the lines do not lie behind the foot.
    const float up = in.sunKnown ? ( in.sunset - in.sunrise + ( in.sunset < in.sunrise ? 24 : 0 ) ) / 2 : 12;
    // Near the equator the lines are close at noon: a number that would meet one already drawn is left out,
    // so the third hours come first.
    static const uint8_t s_hours[19] = { 12, 9, 15, 6, 18, 3, 21, 10, 14, 8, 16, 11, 13, 7, 17, 5, 19, 4, 20 };
    Point numbers[19];
    int numberCount = 0;
    for ( int n = 0; n < 19; ++n ) {
        const int i = s_hours[n];
        const float turn = shadowTurn( in, static_cast<float>( i ) );
        if ( std::abs( i - 12 ) > up || std::fabs( turn ) > 0.32f ) {
            continue;
        }
        const bool third = i % 3 == 0;
        const float end = reach( turn );
        drawLine( face, place( turn, 28 * k ), place( turn, end - 22 ), third ? 2 : 1, third ? Passed : ToCome );
        const Point number = place( turn, end - 9 );
        bool free = true;
        for ( int other = 0; other < numberCount; ++other ) {
            free = free && ( std::fabs( numbers[other].x - number.x ) >= 23 || std::fabs( numbers[other].y - number.y ) >= 15 );
        }
        if ( free ) {
            numbers[numberCount++] = number;
            drawNumber( face, number, 0, i, third ? Digits : Passed );
        }
    }
    const float turn = shadowTurn( in, now );
    const float end = reach( turn ) - 24;
    const Point side = at( turn + 0.25f, 1 );
    const Point tip = place( turn, end );
    const Point shadow[4] = { { foot.x - 2 * side.x, foot.y - 2 * side.y }, { tip.x - 5 * side.x, tip.y - 5 * side.y },
                              { tip.x + 5 * side.x, tip.y + 5 * side.y }, { foot.x + 2 * side.x, foot.y + 2 * side.y } };
    drawPolygon( face, shadow, 4, 0, Amount );
    drawDisc( face, foot, 7 * k, Amount );
}

namespace
{
struct Star
{
    float rightAscension;  // degrees, J2000
    float poleDistance;
};
}

// The Big Dipper from its pointers on, Cassiopeia; the Southern Cross (its long arm first, then its short one),
// the two pointers beside it (Alpha and Beta Centauri).
static const Star s_dipper[7] = { { 165.93f, 28.25f }, { 165.46f, 33.62f }, { 178.46f, 36.31f }, { 183.86f, 32.97f },
                                  { 193.51f, 34.04f }, { 200.98f, 35.07f }, { 206.89f, 40.69f } };
static const uint8_t s_dipperLines[7][2] = { { 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 0 }, { 3, 4 }, { 4, 5 }, { 5, 6 } };
static const Star s_cassiopeia[5] = { { 2.29f, 30.85f }, { 10.13f, 33.46f }, { 14.18f, 29.28f }, { 21.45f, 29.76f }, { 28.60f, 26.33f } };
static const uint8_t s_cassiopeiaLines[4][2] = { { 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 4 } };
static const Star s_cross[4] = { { 187.79f, 32.89f }, { 186.65f, 26.90f }, { 191.93f, 30.31f }, { 183.79f, 31.25f } };
static const uint8_t s_crossLines[2][2] = { { 0, 1 }, { 2, 3 } };
static const Star s_centauri[2] = { { 219.90f, 29.17f }, { 210.96f, 29.63f } };
static const uint8_t s_centauriLines[1][2] = { { 0, 1 } };
// The right ascension of the line through the Big Dipper's and the Southern Cross's pointers, hours.
static const float s_northLine = 165.7f / 15;
static const float s_southLine = 187.2f / 15;

static void drawStars( const Face &face, const Star *stars, int count, const uint8_t ( *lines )[2], int lineCount, float size, bool bright )
{
    const float k = face.radius / 192;
    const float sidereal = face.in.siderealSeconds / 3600.0f;
    const float sense = face.in.south ? 1 : -1;
    Point places[7];
    for ( int i = 0; i < count; ++i ) {
        places[i] = at( sense * ( sidereal - stars[i].rightAscension / 15 ) / 24, stars[i].poleDistance * 3.4f * k );
    }
    for ( int i = 0; i < lineCount; ++i ) {
        drawLine( face, places[lines[i][0]], places[lines[i][1]], 1, ToCome );
    }
    for ( int i = 0; i < count; ++i ) {
        drawDisc( face, places[i], size * k, bright ? Now : Passed );
    }
}

// The stars around the pole as they stand in the sky, and a ring of hours turned so that the line through the
// pointers shows the watch's time: seen to the north the sky turns against the clock, to the south with it.
static void drawNocturnal( const Face &face )
{
    const TimeFaces::Input &in = face.in;
    const float k = face.radius / 192;
    const float sense = in.south ? 1 : -1;
    const float line = in.siderealSeconds / 3600.0f - ( in.south ? s_southLine : s_northLine );
    const float now = in.hour + in.minute / 60.0f;
    for ( int i = 0; i < 24; ++i ) {
        const float turn = sense * ( line + i - now ) / 24;
        drawLine( face, at( turn, 158 * k ), at( turn, 165 * k ), 2, Passed );
        if ( i % 2 == 0 ) {
            drawNumber( face, at( turn, 179 * k ), 0, i, Digits );
        }
    }
    drawLine( face, { 0, 0 }, at( sense * line / 24, 156 * k ), 2, Amount );
    if ( in.south ) {
        drawStars( face, s_centauri, 2, s_centauriLines, 1, 3, false );
        drawStars( face, s_cross, 4, s_crossLines, 2, 3.5f, true );
    } else {
        drawStars( face, s_cassiopeia, 5, s_cassiopeiaLines, 4, 3, false );
        drawStars( face, s_dipper, 7, s_dipperLines, 7, 5, true );
    }
    drawDisc( face, { 0, 0 }, 5 * k, Amount );
}

// ---- The Sun's day: its orbit of 24 hours, solar noon at the top. ----

// The magnetic field's lines around the Sun at `p`, while the field is disturbed; `k` as the Sun's own scale.
static void drawFieldLines( const Face &face, Point p, float k )
{
    for ( int i = 0; face.in.fieldLines && i < KpSymbol::ArcCount; ++i ) {
        float x[KpSymbol::PointCount];
        float y[KpSymbol::PointCount];
        KpSymbol::arc( i, 25 * k, 25 * k, 8 * k, 8 * k, x, y );
        for ( int j = 1; j < KpSymbol::PointCount; ++j ) {
            drawLine( face, { p.x + x[j - 1], p.y + y[j - 1] }, { p.x + x[j], p.y + y[j] }, 2, Amount );
        }
    }
}

// A space station above the Earth, along its way: a body with two pairs of panels, Tiangong with one: the red night mode
// has no colours to tell them apart.
static void drawStation( const Face &face, float radius, int id )
{
    const TimeFaces::Station &station = face.in.stations[id];
    const int colour = id == Passes::Iss ? static_cast<int>( Digits ) : FaceConfig::StationColour;
    if ( !station.known ) {
        return;
    }
    const auto onEarth = [&]( float latitude, float longitude ) {
        return at( ( face.in.longitude - longitude ) / 360, Earth::distance( radius, latitude ) );
    };
    const Point p = onEarth( station.latitude, station.longitude );
    const Point next = onEarth( station.nextLatitude, station.nextLongitude );
    const float length = std::hypot( next.x - p.x, next.y - p.y );
    const float x = length > 0 ? ( next.x - p.x ) / length : 1;
    const float y = length > 0 ? ( next.y - p.y ) / length : 0;
    drawDisc( face, p, 11, Digits, 255 );
    // Across its way, the panels along it.
    drawLine( face, { p.x + 9 * y, p.y - 9 * x }, { p.x - 9 * y, p.y + 9 * x }, 2, colour );
    // The inner two are the ISS's alone.
    static const float s_panels[4] = { -7.5f, 7.5f, -4, 4 };
    for ( int i = 0; i < ( id == Passes::Iss ? 4 : 2 ); ++i ) {
        const Point middle = { p.x - s_panels[i] * y, p.y + s_panels[i] * x };
        drawLine( face, { middle.x - 4.5f * x, middle.y - 4.5f * y }, { middle.x + 4.5f * x, middle.y + 4.5f * y }, 2, colour );
    }
    drawDisc( face, p, 2, colour );
}

// A bright comet on the Sun's orbit: a head with a tail along the orbit, away from the Sun as a real one. Outwards it looked
// like a fall to the Earth, and with three tails like the Sputnik (the owner).
static void drawBrightComet( const Face &face, float orbit, float sun )
{
    const float turn = face.in.brightComet.turn;
    const Point head = at( turn, orbit );
    const float back = turn + ( std::remainder( turn - sun, 1.0f ) < 0 ? -0.25f : 0.25f );
    // Clear of the orbit's dots.
    for ( int i = 0; i < 3; ++i ) {
        const Point dark = at( back, i * 8.0f );
        drawDisc( face, { head.x + dark.x, head.y + dark.y }, 8, Digits, 255 );
    }
    const Point tail = at( back, 22 );
    drawLine( face, head, { head.x + tail.x, head.y + tail.y }, 2, Digits );
    drawDisc( face, head, 4, Digits );
}

// The Earth below the Sun, with a dot at the wearer's place, on the meridian of solar noon.
static void drawEarth( const Face &face, float sun )
{
    double declination = 0;
    double equation = 0;
    Astronomy::sunDeclinationAndEquation( face.in.now, declination, equation );
    AnalogClock::Part globe = {};
    globe.kind = AnalogClock::Globe;
    globe.colour = Amount;
    globe.radius = static_cast<int16_t>( FaceConfig::earthRadius( face.radius ) );
    globe.thickness = static_cast<int16_t>( std::lround( face.in.longitude * 10 ) );
    globe.from = static_cast<int16_t>( ( std::lround( sun * 360 ) % 360 + 360 ) % 360 );
    globe.span = static_cast<int16_t>( std::lround( declination * 10 ) );
    face.drawPart( face.context, globe );
    drawCircle( face, { 0, 0 }, globe.radius + 1, 1, ToCome );
    // Below the dot: over the wearer's head both are seen.
    drawStation( face, globe.radius, Passes::Tiangong );
    drawStation( face, globe.radius, Passes::Iss );
    const float latitude = std::fmax( face.in.latitude, static_cast<float>( Earth::SouthEdge ) );
    const Point place = at( 0, Earth::distance( globe.radius, latitude ) );
    drawDisc( face, place, 6, Now, 255 );
    drawDisc( face, place, 4, Now );
}

static void drawSunDay( const Face &face )
{
    const TimeFaces::Input &in = face.in;
    const float k = face.radius / 189;
    const float orbit = FaceConfig::sunOrbit( face.radius );
    const float now = in.hour + in.minute / 60.0f;
    // The watch's time of solar noon; without a location noon itself.
    const float noon = in.located ? now + 12 - in.solarSeconds / 3600.0f : 12;
    const float sun = ( now - noon ) / 24;
    const float day = in.sunset - in.sunrise + ( in.sunset < in.sunrise ? 24 : 0 );
    // Whether the Sun is up at a place of the orbit: around noon as long as the day, all or nothing without a
    // rise and a set.
    const float middle = in.sunrise + day / 2 - noon;
    const auto up = [&]( float turn ) {
        return in.sunKnown ? std::fabs( std::remainder( turn * 24 - middle, 24.0f ) ) <= day / 2 : in.located && in.sunUp;
    };
    static const int s_dots = 120;
    const float sunRoom = 23 * k / orbit / ( 2 * static_cast<float>( M_PI ) );
    for ( int i = 0; i < s_dots; ++i ) {
        const float turn = static_cast<float>( i ) / s_dots;
        const bool lit = up( turn );
        // The night: fewer and darker dots.
        if ( ( lit || i % 2 == 0 ) && ( !in.located || std::fabs( std::remainder( turn - sun, 1.0f ) ) > sunRoom ) ) {
            drawDisc( face, at( turn, orbit ), lit ? 2 : 1, Amount, lit ? 0 : 130 );
        }
    }
    for ( int side = 0; in.sunKnown && side < 2; ++side ) {
        const float turn = ( ( side == 0 ? in.sunrise : in.sunset ) - noon ) / 24;
        drawLine( face, at( turn, orbit - 9 * k ), at( turn, orbit + 9 * k ), 3, Amount );
    }
    for ( int i = 0; i < 24; ++i ) {
        const float turn = ( i - noon ) / 24;
        const int colour = up( turn ) || !in.located ? Digits : ToCome;
        if ( i % 3 == 0 ) {
            drawNumber( face, at( turn, face.radius - 11 ), 0, i, colour );
        } else {
            drawDisc( face, at( turn, orbit + 24 * k ), 1, ToCome );
        }
    }
    if ( !in.located ) {
        return;
    }
    if ( face.page.digital == FaceConfig::EarthPicture ) {
        drawEarth( face, sun );
        if ( in.brightComet.known ) {
            drawBrightComet( face, orbit, sun );
        }
    }
    const Point p = at( sun, orbit );
    drawFieldLines( face, p, k );
    if ( !in.sunUp ) {
        drawCircle( face, p, 12 * k, 3, Amount );
        return;
    }
    drawDisc( face, p, 12 * k, Amount );
    for ( int i = 0; i < 12; ++i ) {
        const Point from = at( i / 12.0f, 15 * k );
        const Point to = at( i / 12.0f, 19 * k );
        drawLine( face, { p.x + from.x, p.y + from.y }, { p.x + to.x, p.y + to.y }, 2, Amount );
    }
}

// ---- The flower of life. ----

// The lattice of the flower: its middle, six corners around it, twelve around these; the first of each at 12 o'clock.
static const int s_corners = 6;
static const int s_rim = 12;

static Point corner( int i, float length )
{
    return at( i / 6.0f, length );
}

static Point rimPoint( int i, float length )
{
    const Point a = at( i / 2 / 6.0f, 2 * length );
    return i % 2 == 0 ? a : between( a, at( ( i / 2 + 1 ) / 6.0f, 2 * length ), 0.5f );
}

// A petal lit up to `part` of its length, the rest its rim alone.
static void drawPetal( const Face &face, Point a, Point b, float part, int colour, TimeFaces::PetalInside inside )
{
    const int filled = static_cast<int>( std::fmax( 0.0f, std::fmin( 1.0f, part ) ) * 250 );
    for ( int lit = filled < 250 ? 0 : 1; lit < ( filled > 0 ? 2 : 1 ); ++lit ) {
        AnalogClock::Part petal = newPart( AnalogClock::Petal, lit == 1 ? colour : static_cast<int>( ToCome ) );
        petal.x0 = pixel( a.x );
        petal.y0 = pixel( a.y );
        petal.x1 = pixel( b.x );
        petal.y1 = pixel( b.y );
        petal.width = lit == 1 ? 2 : 1;
        petal.value = static_cast<uint8_t>( lit == 1 ? inside : TimeFaces::PetalEmpty );
        petal.from = static_cast<int16_t>( lit == 1 ? filled : 250 );
        face.drawPart( face.context, petal );
    }
}

// The petals along the hour's and the minute's ring, beans, fill slowly; those towards a corner, leaves, light once it
// is reached.
// A full hour shows the minutes' part full for its first minute, 12 o'clock the whole flower.
static void drawFlower( const Face &face )
{
    const TimeFaces::Input &in = face.in;
    const float length = ( face.radius - 8 ) / 2;
    const int minutes = in.minute == 0 ? 60 : in.minute;
    const float hours = in.minute == 0 && in.hour % 12 == 0 ? 12 : in.hour % 12 + in.minute / 60.0f;
    drawCircle( face, { 0, 0 }, face.radius, 1, ToCome );
    for ( int i = 0; i < s_rim; ++i ) {
        const Point p = rimPoint( i, length );
        for ( int k = 0; k < s_corners; ++k ) {
            const Point c = corner( k, length );
            if ( std::fabs( hypotf( p.x - c.x, p.y - c.y ) - length ) < 1 ) {
                drawPetal( face, c, p, minutes >= i * 5 ? 1 : 0, Amount, TimeFaces::PetalLeaf );
            }
        }
        drawPetal( face, p, rimPoint( ( i + 1 ) % s_rim, length ), minutes / 5.0f - i, Amount, TimeFaces::PetalBean );
    }
    for ( int k = 0; k < s_corners; ++k ) {
        drawPetal( face, { 0, 0 }, corner( k, length ), hours >= k * 2 ? 1 : 0, Now, TimeFaces::PetalLeaf );
        drawPetal( face, corner( k, length ), corner( k + 1, length ), hours / 2 - k, Now, TimeFaces::PetalBean );
    }
}

int TimeFaces::petalLines( int x1, int y1, int filled, int inside, float lines[MaxPetalLines][4] )
{
    const float length = hypotf( static_cast<float>( x1 ), static_cast<float>( y1 ) );
    if ( length < 1 || filled <= 0 ) {
        return 0;
    }
    const float ux = x1 / length;
    const float uy = y1 / length;
    const float end = length * filled / 250;
    // Half the petal's width at `s` along it: between two circles through each other's middle.
    const auto half = [&]( float s ) {
        const float middle = s - length / 2;
        return std::fmax( 0.0f, sqrtf( length * length - middle * middle ) - length * 0.8660254f );
    };
    int count = 0;
    const auto add = [&]( float s0, float t0, float s1, float t1 ) {
        float *line = lines[count++];
        line[0] = ux * s0 - uy * t0;
        line[1] = uy * s0 + ux * t0;
        line[2] = ux * s1 - uy * t1;
        line[3] = uy * s1 + ux * t1;
    };
    static const int s_steps = PetalRimLines / 2;
    for ( int side = -1; side <= 1; side += 2 ) {
        for ( int i = 0; i < s_steps; ++i ) {
            const float a = end * i / s_steps;
            const float b = end * ( i + 1 ) / s_steps;
            add( a, side * half( a ), b, side * half( b ) );
        }
    }
    if ( inside == PetalBean ) {
        // One long wave, from tip to tip.
        const auto wave = [&]( float s ) { return 0.035f * length * sinf( s / length * 2 * static_cast<float>( M_PI ) ); };
        const float from = length * 0.08f;
        const float to = std::fmin( end, length * 0.92f );
        for ( int i = 0; i < s_steps && to > from; ++i ) {
            const float a = from + ( to - from ) * i / s_steps;
            const float b = from + ( to - from ) * ( i + 1 ) / s_steps;
            add( a, wave( a ), b, wave( b ) );
        }
    }
    if ( inside != PetalLeaf ) {
        return count;
    }
    add( length * 0.05f, 0, std::fmax( length * 0.05f, filled < 250 ? end : length * 0.95f ), 0 );
    static const int s_veins = 5;
    for ( int i = 0; i < s_veins; ++i ) {
        // Towards the tip at 40 degrees, up to the rim.
        const float start = length * ( 0.11f + 0.7f * i / ( s_veins - 1 ) );
        float reach = 0;
        for ( float step = length / 16; step > 0.3f; step /= 2 ) {
            const float next = reach + step;
            reach = start + next * 1.19f < end && next + 0.5f < half( start + next * 1.19f ) ? next : reach;
        }
        for ( int side = -1; side <= 1 && start < end; side += 2 ) {
            add( start, 0, start + reach * 1.19f, side * reach );
        }
    }
    return count;
}

// ---- The rings of time. ----

static const int s_ringCount = 5;

namespace
{
struct TimeRing
{
    float middle;
    float half;  // from the middle to its outlines
};
}

// Ring `index` from the outside; the numbers' discs keep their size and reach the face's edge.
static const float s_beadRadius = 13;
static TimeRing timeRing( float radius, int index )
{
    const float step = ( radius - s_beadRadius ) / 6;
    return { radius - s_beadRadius - index * step, step * 0.4f };
}

// The Moon at `age` days: its outline, and the lit part row by row.
static void drawRingsMoon( const Face &face, float radius, float age )
{
    const int r = static_cast<int>( radius );
    const float terminator = cosf( age / 29.53f * 2 * static_cast<float>( M_PI ) );
    const bool right = ( age < 14.77f ) != face.in.south;
    drawCircle( face, { 0, 0 }, radius, 1, Passed );
    for ( int y = 1 - r; y < r; ++y ) {
        const float edge = sqrtf( static_cast<float>( r * r - y * y ) );
        const Point from = { ( right ? 1 : -1 ) * terminator * edge, static_cast<float>( y ) };
        const Point to = { ( right ? 1 : -1 ) * edge, static_cast<float>( y ) };
        if ( std::fabs( to.x - from.x ) >= 1 ) {
            drawLine( face, from, to, 1, Passed );
        }
    }
}

// Five rings: a turn of each is one part of the next, from the second to the year.
static void drawRings( const Face &face )
{
    const TimeFaces::Input &in = face.in;
    const bool hijri = ( face.page.flags & FaceConfig::HijriFlag ) != 0;
    const int days = hijri ? in.hijriLength : Dates::daysInMonth( in.year, in.month );
    const int day = hijri ? in.hijriDay : in.day;
    const float ofMinute = in.seconds ? in.second / 60.0f : 0;
    const float ofHour = ( in.minute + ofMinute ) / 60;
    const float ofDay = hijri ? in.hijriDayPart : ( in.hour + ofHour ) / 24;
    struct Unit
    {
        int count;
        int now;
        float part;  // how much of the present one has passed
        int number;
        int colour;
    };
    const Unit units[s_ringCount] = {
        { 60, in.second, 0, in.second, Digits },
        { 60, in.minute, ofMinute, in.minute, Digits },
        { 24, in.hour, ofHour, in.hour, Amount },
        { days, day - 1, ofDay, day, Digits },
        { 12, ( hijri ? in.hijriMonth : in.month ) - 1, day > 0 ? ( day - 1 + ofDay ) / days : 0, hijri ? in.hijriMonth : in.month, Now },
    };
    const bool secondsOutside = ( face.page.flags & FaceConfig::SecondsOutsideFlag ) != 0;
    // The numbers last: their discs may touch the next ring.
    for ( int layer = 0; layer < 2; ++layer ) {
        for ( int i = in.seconds ? 0 : 1; i < s_ringCount; ++i ) {
            const Unit &unit = units[i];
            const TimeRing ring = timeRing( face.radius, secondsOutside ? i : s_ringCount - 1 - i );
            // After a 29th the Hijri day may not be known: a ring without a present day.
            const bool known = unit.now >= 0;
            if ( layer == 1 ) {
                if ( known ) {
                    const Point p = at( ( unit.now + unit.part ) / unit.count, ring.middle );
                    drawDisc( face, p, s_beadRadius, unit.colour );
                    char text[12];
                    snprintf( text, sizeof( text ), "%d", unit.number );
                    AnalogClock::Part number = newPart( AnalogClock::Text, unit.colour );
                    number.x0 = pixel( p.x );
                    number.y0 = pixel( p.y );
                    number.fade = 255;  // black on its disc
                    snprintf( number.text, sizeof( number.text ), "%s", text );
                    face.drawPart( face.context, number );
                }
                continue;
            }
            drawCircle( face, { 0, 0 }, ring.middle + ring.half, 1, ToCome );
            drawCircle( face, { 0, 0 }, ring.middle - ring.half, 1, ToCome );
            const float outer = ring.middle + ring.half * 0.75f;
            const float inner = ring.middle - ring.half * 0.75f;
            for ( int k = 0; k < unit.count; ++k ) {
                const float from = static_cast<float>( k ) / unit.count;
                if ( k >= unit.now ) {
                    drawLine( face, at( from, inner ), at( from, outer ), 1, ToCome );
                }
                if ( k > unit.now || !known ) {
                    continue;
                }
                const float gap = 0.5f / 360;
                AnalogClock::Part piece = newPart( AnalogClock::Sector, k < unit.now ? Passed : Amount );
                const float to = k < unit.now ? from + 1.0f / unit.count - gap : from + unit.part / unit.count;
                const int start = static_cast<int>( lroundf( ( from + gap ) * 360 ) );
                const int span = static_cast<int>( lroundf( to * 360 ) ) - start;
                if ( span > 0 ) {
                    piece.from = static_cast<int16_t>( start );
                    piece.span = static_cast<int16_t>( span );
                    piece.radius = pixel( outer );
                    piece.thickness = static_cast<int16_t>( pixel( outer ) - pixel( inner ) );
                    piece.pattern = k < unit.now ? AnalogClock::Tiles : AnalogClock::Solid;
                    face.drawPart( face.context, piece );
                }
            }
        }
    }
    const float middle = std::fmin( 14.0f, timeRing( face.radius, s_ringCount - 1 ).middle * 0.3f );
    if ( hijri ) {
        // The month begins a day or so after the new Moon.
        drawRingsMoon( face, middle + 4, day > 0 ? day + ofDay : 29.5f );
        return;
    }
    drawDisc( face, { 0, 0 }, middle, Amount );
    for ( int i = 0; i < 12; ++i ) {
        drawLine( face, at( i / 12.0f, middle + 4 ), at( i / 12.0f, middle + 9 ), 2, Amount );
    }
    drawFieldLines( face, { 0, 0 }, middle / 14 );
}

// ---- The sunflower. ----

static const float s_seedStep = 6;

bool TimeFaces::nextSeed( Seed &seed, float reach )
{
    // The golden angle, 137.50776 degrees.
    static const float s_cosine = -0.7373688f;
    static const float s_sine = 0.6754903f;
    const float cosine = seed.count == 0 ? 1 : seed.cosine * s_cosine - seed.sine * s_sine;
    seed.sine = seed.count == 0 ? 0 : seed.sine * s_cosine + seed.cosine * s_sine;
    seed.cosine = cosine;
    const float r = s_seedStep * sqrtf( seed.count + 0.5f );
    ++seed.count;
    seed.x = r * seed.sine;
    seed.y = -r * seed.cosine;
    return r <= reach;
}

// The seeds under a hand are filled; the shorter hour hand lies on the minute hand, whose end stays in sight.
// A layout of the time in seeds, in pixels at a reach of 186: a digit's box between its strokes'
// centre lines, half a stroke's width, and the digits' centres, the hours' two first. A stroke
// narrower or two digits closer, and the seeds no longer show which segments are lit.
struct SeedDigits
{
    float width;
    float height;
    float half;
    Point centres[4];
};
static const SeedDigits s_seedRows = { 62, 100, 9.5f, { { -54, -72 }, { 54, -72 }, { -54, 72 }, { 54, 72 } } };
static const SeedDigits s_seedLine = { 56, 130, 7.5f, { { -142, 0 }, { -56, 0 }, { 56, 0 }, { 142, 0 } } };

// Whether (x, y) from the digit's centre lies on one of its lit segments.
static bool onDigit( const SeedDigits &layout, int digit, float x, float y )
{
    static const float s_segments[7][4] = { { -1, -1, 1, -1 }, { 1, -1, 1, 0 }, { 1, 0, 1, 1 }, { -1, 1, 1, 1 }, { -1, 0, -1, 1 }, { -1, -1, -1, 0 }, { -1, 0, 1, 0 } };
    // Most seeds are beside the digit: the always-on face looks at all of them each minute.
    if ( std::fabs( x ) > layout.width / 2 + layout.half || std::fabs( y ) > layout.height / 2 + layout.half ) {
        return false;
    }
    const int lit = SevenSegment::segmentBits( digit );
    for ( int i = 0; i < 7; ++i ) {
        if ( ( lit & ( 1 << i ) ) == 0 ) {
            continue;
        }
        // The segments are upright or level: the distance to the nearest point of each.
        const float *s = s_segments[i];
        const float dx = x - std::clamp( x, s[0] * layout.width / 2, s[2] * layout.width / 2 );
        const float dy = y - std::clamp( y, s[1] * layout.height / 2, s[3] * layout.height / 2 );
        if ( dx * dx + dy * dy <= layout.half * layout.half ) {
            return true;
        }
    }
    return false;
}

static void drawSeedDigits( const Face &face, const SeedDigits &layout, float reach )
{
    const float scale = 186 / reach;
    const int digits[4] = { face.in.hour / 10, face.in.hour % 10, face.in.minute / 10, face.in.minute % 10 };
    TimeFaces::Seed seed = {};
    while ( TimeFaces::nextSeed( seed, reach ) ) {
        const float x = seed.x * scale;
        const float y = seed.y * scale;
        // The colon of the one line.
        bool lit = &layout == &s_seedLine && hypotf( x, std::fabs( y ) - 26 ) <= 10;
        int colour = Amount;
        for ( int i = 0; i < 4 && !lit; ++i ) {
            lit = onDigit( layout, digits[i], x - layout.centres[i].x, y - layout.centres[i].y );
            colour = i < 2 ? Now : Amount;
        }
        if ( lit ) {
            drawDisc( face, { seed.x, seed.y }, 4, colour );
        }
    }
}

static void drawSunflower( const Face &face )
{
    const TimeFaces::Input &in = face.in;
    const float reach = face.radius - 3;
    AnalogClock::Part seeds = newPart( AnalogClock::Seeds, Passed );
    seeds.radius = pixel( reach );
    face.drawPart( face.context, seeds );
    if ( ( face.page.flags & ( FaceConfig::DigitRowsFlag | FaceConfig::DigitLineFlag ) ) != 0 ) {
        drawSeedDigits( face, ( face.page.flags & FaceConfig::DigitRowsFlag ) != 0 ? s_seedRows : s_seedLine, reach );
        return;
    }
    const Point hour = at( ( in.hour % 12 + in.minute / 60.0f ) / 12, 1 );
    const Point minute = at( in.minute / 60.0f, 1 );
    const auto under = []( const TimeFaces::Seed &seed, Point hand, float length, float half ) {
        const float along = seed.x * hand.x + seed.y * hand.y;
        return along >= -2 * s_seedStep && along <= length && std::fabs( seed.x * hand.y - seed.y * hand.x ) <= half;
    };
    TimeFaces::Seed seed = {};
    while ( TimeFaces::nextSeed( seed, reach ) ) {
        const bool onHour = under( seed, hour, reach * 0.6f, s_seedStep * 1.5f );
        if ( onHour || under( seed, minute, reach * 0.925f, s_seedStep * 1.05f ) ) {
            drawDisc( face, { seed.x, seed.y }, 4, onHour ? Now : Amount );
        }
    }
}

// ---- The binary clock. ----

// A lamp with its value inside: filled, or its ring.
static void drawLamp( const Face &face, Point p, float radius, int value, bool lit, int colour )
{
    char text[12];
    snprintf( text, sizeof( text ), "%d", value );
    if ( lit ) {
        drawDisc( face, p, radius, colour );
    } else {
        drawCircle( face, p, radius, 2, ToCome );
    }
    // Black on a lit lamp.
    drawText( face, p, radius < 24 ? AnalogClock::SmallText : AnalogClock::NormalText, text, lit ? Now : ToCome, lit ? 255 : 0 );
}

// The lamps' places at a radius of 191, which they reach.
static void drawBinary( const Face &face )
{
    const float scale = std::fmin( 1.0f, face.radius / 191 );
    if ( ( face.page.flags & FaceConfig::WholeNumbersFlag ) != 0 ) {
        for ( int row = 0; row < 2; ++row ) {
            const int value = row == 0 ? face.in.hour : face.in.minute;
            const float y = row == 0 ? -72.0f : 48.0f;
            for ( int i = row == 0 ? 1 : 0; i < 6; ++i ) {
                const int bit = 32 >> i;
                drawLamp( face, { ( i * 60 - 150 ) * scale, y * scale }, 26 * scale, bit, ( value & bit ) != 0, row == 0 ? Now : Amount );
            }
            drawNumber( face, { 0, ( y + 55 ) * scale }, AnalogClock::NormalText, value, Digits );
        }
        return;
    }
    static const float s_columns[4] = { -118, -44, 44, 118 };
    static const int s_highest[4] = { 2, 8, 4, 8 };  // no digit there needs a higher lamp
    const int digits[4] = { face.in.hour / 10, face.in.hour % 10, face.in.minute / 10, face.in.minute % 10 };
    for ( int i = 0; i < 4; ++i ) {
        for ( int row = 0; row < 4; ++row ) {
            const int bit = 8 >> row;
            if ( bit <= s_highest[i] ) {
                drawLamp( face, { s_columns[i] * scale, ( row * 70 - 112 ) * scale }, 28 * scale, bit, ( digits[i] & bit ) != 0, i < 2 ? Now : Amount );
            }
        }
        drawNumber( face, { s_columns[i] * scale, 150 * scale }, AnalogClock::NormalText, digits[i], Digits );
    }
}

// ---- The time in words. ----

// The unlit letters at a quarter of their colour: too faint for the always-on face, which leaves them out.
static const int s_unlitFade = 191;

static void drawLetterTable( const Face &face )
{
    const float halfHeight = Screen::Landscape ? 130 : 155;
    const float halfWidth = 165;
    Language::LitWord words[Language::MaxLitWords];
    int dots = 0;
    const int count = Language::litWords( face.in.hour, face.in.minute, words, dots );
    for ( int row = 0; row < Language::TableRows; ++row ) {
        const char *letters = Language::tableRow( row );
        const float y = -halfHeight + 2 * halfHeight * row / ( Language::TableRows - 1 );
        int column = 0;
        for ( const char *letter = letters; *letter != '\0'; ++column ) {
            int bytes = 1;
            while ( ( letter[bytes] & 0xC0 ) == 0x80 ) {
                ++bytes;
            }
            int colour = ToCome;
            for ( int i = 0; i < count; ++i ) {
                const char *word = words[i].row == row ? strstr( letters, words[i].text ) : nullptr;
                if ( word != nullptr && letter >= word && letter < word + strlen( words[i].text ) ) {
                    colour = words[i].hour ? Now : Amount;
                }
            }
            char text[5];
            snprintf( text, sizeof( text ), "%.*s", bytes, letter );
            drawText( face, { -halfWidth + 2 * halfWidth * column / ( Language::TableColumns - 1 ), y }, AnalogClock::NormalText, text, colour,
                      colour == ToCome ? s_unlitFade : 0 );
            letter += bytes;
        }
    }
    // The minutes since the five shown.
    for ( int i = 0; i < 4 && dots >= 0; ++i ) {
        drawDisc( face, { i * 20.0f - 30, halfHeight + ( Screen::Landscape ? 24 : 27 ) }, 4, i < dots ? Amount : ToCome, i < dots ? 0 : s_unlitFade );
    }
}

static void drawWords( const Face &face )
{
    if ( ( face.page.flags & FaceConfig::LetterTableFlag ) != 0 ) {
        drawLetterTable( face );
        return;
    }
    Language::TimeWord words[3];
    const int count = Language::timeInWords( face.in.hour, face.in.minute, words );
    for ( int i = 0; i < count; ++i ) {
        drawText( face, { 0, ( i - ( count - 1 ) / 2.0f ) * 74 }, AnalogClock::WordText, words[i].text, words[i].hour ? Now : Amount );
    }
}

// ---- Base 16. ----

static void drawHex( const Face &face )
{
    char text[12];
    snprintf( text, sizeof( text ), "%02X:%02X", face.in.hour & 0xFF, face.in.minute & 0xFF );
    drawText( face, { 0, -16 }, AnalogClock::HugeText, text, Digits );
    snprintf( text, sizeof( text ), "%02d : %02d", face.in.hour % 100, face.in.minute % 100 );
    drawText( face, { 0, 75 }, AnalogClock::NormalText, text, ToCome );
}

// ---- The class. ----

bool TimeFaces::ready( const FaceConfig::Page &page, const Input &input )
{
    const bool hijriRings = page.clock == FaceConfig::RingsFace && ( page.flags & FaceConfig::HijriFlag ) != 0;
    return ( page.clock != FaceConfig::SunStarFace || input.located ) && ( !hijriRings || input.hijriMonth > 0 );
}

void TimeFaces::draw( const FaceConfig::Page &page, int radius, const Input &input, AnalogClock::DrawPart drawPart, void *context )
{
    if ( !input.timeValid || !ready( page, input ) ) {
        return;
    }
    const Face face = { page, input, static_cast<float>( radius ), drawPart, context };
    switch ( page.clock ) {
    case FaceConfig::DivisionFace:
        drawDivision( face );
        break;
    case FaceConfig::CalendarFace:
        drawCalendar( face );
        break;
    case FaceConfig::HourglassFace:
        drawHourglass( face );
        break;
    case FaceConfig::SandStarFace:
        drawSandStar( face );
        break;
    case FaceConfig::SpiralFace:
        drawSpiral( face );
        break;
    case FaceConfig::TowerFace:
        drawTower( face );
        break;
    case FaceConfig::DayDialFace:
        drawDayDial( face );
        break;
    case FaceConfig::SunStarFace:
        if ( input.sunUp ) {
            drawSundial( face );
        } else {
            drawNocturnal( face );
        }
        break;
    case FaceConfig::SunDayFace:
        drawSunDay( face );
        break;
    case FaceConfig::FlowerFace:
        drawFlower( face );
        break;
    case FaceConfig::RingsFace:
        drawRings( face );
        break;
    case FaceConfig::SunflowerFace:
        drawSunflower( face );
        break;
    case FaceConfig::BinaryFace:
        drawBinary( face );
        break;
    case FaceConfig::WordsFace:
        drawWords( face );
        break;
    case FaceConfig::HexFace:
        drawHex( face );
        break;
    default:
        break;
    }
}

bool TimeFaces::secondsBox( const FaceConfig::Page &page, int radius, int second, int box[4] )
{
    if ( page.clock == FaceConfig::RingsFace ) {
        // The number's disc a second ago and now, with the part it has passed.
        const bool secondsOutside = ( page.flags & FaceConfig::SecondsOutsideFlag ) != 0;
        const float middle = timeRing( static_cast<float>( radius ), secondsOutside ? 0 : s_ringCount - 1 ).middle;
        const Point a = at( ( second - 1 ) / 60.0f, middle );
        const Point b = at( second / 60.0f, middle );
        const float margin = s_beadRadius + 2;
        box[0] = static_cast<int>( floorf( std::fmin( a.x, b.x ) - margin ) );
        box[1] = static_cast<int>( floorf( std::fmin( a.y, b.y ) - margin ) );
        box[2] = static_cast<int>( ceilf( std::fmax( a.x, b.x ) + margin ) );
        box[3] = static_cast<int>( ceilf( std::fmax( a.y, b.y ) + margin ) );
        return true;
    }
    if ( page.clock != FaceConfig::DivisionFace && page.clock != FaceConfig::CalendarFace ) {
        return false;
    }
    // The last row with its number and the lines to it.
    const bool division = page.clock == FaceConfig::DivisionFace;
    const int top = division ? s_divisionTop + 2 * s_divisionStep : s_calendarTop + 5 * s_calendarStep;
    const int above = division ? s_divisionStep - s_divisionHeight : s_calendarStep - s_calendarHeight;
    const int below = division ? s_divisionHeight + 8 : s_calendarHeight + 7;
    box[0] = s_rowLeft - 2;
    box[1] = top - above;
    box[2] = s_rowLeft + s_rowWidth + 2;
    box[3] = top + below;
    return true;
}

bool TimeFaces::cometBox( const FaceConfig::Page &page, int radius, float second, int box[4] )
{
    if ( page.clock != FaceConfig::SpiralFace && page.clock != FaceConfig::TowerFace ) {
        return false;
    }
    const CometTrack path = comet( page, static_cast<float>( radius ) );
    const float margin = s_cometHead + 2;
    const int steps = 24;
    for ( int i = 0; i <= steps; ++i ) {
        const Point p = at( second / 60 - ( path.tail + 1 / 60.0f ) * i / steps, path.radius );
        const int sides[4] = { static_cast<int>( floorf( p.x - margin ) ), static_cast<int>( floorf( p.y - margin ) ),
                               static_cast<int>( ceilf( p.x + margin ) ), static_cast<int>( ceilf( p.y + margin ) ) };
        for ( int side = 0; side < 4; ++side ) {
            if ( i == 0 || ( side < 2 ? sides[side] < box[side] : sides[side] > box[side] ) ) {
                box[side] = sides[side];
            }
        }
    }
    return true;
}

static float hourOfDay( float hour )
{
    const float rest = std::fmod( hour, 24.0f );
    return rest < 0 ? rest + 24 : rest;
}

static int secondOfDay( int64_t seconds )
{
    return static_cast<int>( ( seconds % 86400 + 86400 ) % 86400 );
}

void TimeFaces::setSky( Input &input, const Corners::Input &corners, double latitude, double longitude, int equationOfTime, int64_t now )
{
    input.located = true;
    input.south = latitude < 0;
    input.latitude = static_cast<float>( latitude );
    input.longitude = static_cast<float>( longitude );
    input.now = now;
    input.sunUp = !Corners::night( corners, now );
    input.solarSeconds = secondOfDay( now + std::lround( longitude * 240 ) + equationOfTime );
    double sidereal = std::fmod( Astronomy::greenwichSiderealTime( now ) + longitude, 360.0 );
    sidereal += sidereal < 0 ? 360 : 0;
    input.siderealSeconds = static_cast<int>( sidereal * 240 );
    Corners::Pass pass = {};
    input.sunKnown = corners.valid && Corners::pass( corners.sun, now, pass ) && pass.upEnd > pass.upStart && pass.downEnd > pass.upEnd;
    if ( !input.sunKnown ) {
        return;
    }
    const float hour = input.hour + input.minute / 60.0f + input.second / 3600.0f;
    const auto hourOf = [&]( int64_t time ) { return hourOfDay( hour + static_cast<float>( time - now ) / 3600 ); };
    input.sunrise = hourOf( pass.upStart );
    input.sunset = hourOf( pass.upEnd );
    // By day the sunset before this day, else the one that has passed.
    input.lastSunset = input.sunset;
    for ( int i = 0; i < corners.sun.count; ++i ) {
        if ( !corners.sun.rising[i] && corners.sun.times[i] <= now ) {
            input.lastSunset = hourOf( corners.sun.times[i] );
        }
    }
    const int64_t start = pass.up ? pass.upStart : pass.upEnd;
    const int64_t end = pass.up ? pass.upEnd : pass.downEnd;
    input.dayPart = static_cast<float>( now - start ) / static_cast<float>( end - start );
}

void TimeFaces::setStations( Station places[Passes::StationCount], const Passes::Station *const stations[Passes::StationCount], int64_t now )
{
    for ( int i = 0; i < Passes::StationCount; ++i ) {
        Station &place = places[i];
        Satellite satellite;
        // As long as the passes are shown.
        place.known = stations[i] != nullptr && now * 1000 - stations[i]->elements.epochMs < 7 * 86400000LL &&
                      satellite.set( stations[i]->elements ) && satellite.below( now, place.latitude, place.longitude ) &&
                      satellite.below( now + 60, place.nextLatitude, place.nextLongitude );
    }
}

TimeFaces::BrightComet TimeFaces::cometAt( const Comet *comet, int64_t now, double longitude )
{
    if ( comet == nullptr || !comet->isShown( now ) ) {
        return {};
    }
    double rightAscension = 0;
    double declination = 0;
    Astronomy::precess( comet->rightAscension, comet->declination, now, rightAscension, declination );
    return { true, static_cast<float>( std::remainder( Astronomy::greenwichSiderealTime( now ) + longitude - rightAscension, 360.0 ) / 360 ) };
}

void TimeFaces::setHijri( Input &input, const FaceTable &table, int64_t now )
{
    Hijri::Date date = {};
    int second = 0;
    if ( !table.hijri( Dates::dayNumber( input.year, input.month, input.day ), now, date, second ) ) {
        return;
    }
    input.hijriMonth = date.month;
    input.hijriDay = date.day;
    // Known only on the last day itself; 30 until then, as on the Hijri month's gauge.
    input.hijriLength = date.day == 29 && table.hijriDay == 29 && table.hijriNext.day == 1 ? 29 : 30;
    input.hijriDayPart = std::fmax( 0.0f, std::fmin( 1.0f, second / 86400.0f ) );
}

void TimeFaces::dialTime( const FaceConfig::Page &page, const Input &input, char *out, int size )
{
    out[0] = '\0';
    if ( !input.timeValid || !input.located ) {
        return;
    }
    const char *name = nullptr;
    int seconds = 0;
    if ( page.clock == FaceConfig::SunDayFace ) {
        name = Language::text( Language::Solar );
        seconds = input.solarSeconds;
    } else if ( page.clock == FaceConfig::SunStarFace ) {
        name = Language::text( input.sunUp ? Language::Solar : Language::StarTime );
        seconds = input.sunUp ? input.solarSeconds : input.siderealSeconds;
    } else if ( page.clock == FaceConfig::DayDialFace && input.sunKnown && page.outerRing == FaceConfig::JapaneseRing ) {
        // An hour is named by the animal in its middle.
        const int half = static_cast<int>( input.dayPart * 6 + 0.5f );
        snprintf( out, size, "%s", Language::animal( ( ( input.sunUp ? 0 : 6 ) + half ) % 12 ) );
        return;
    } else if ( page.clock == FaceConfig::DayDialFace && input.sunKnown && page.outerRing != FaceConfig::NoOuterRing ) {
        const bool ezani = page.outerRing == FaceConfig::EzaniRing;
        name = Language::text( ezani ? Language::Ezani : Language::Italian );
        seconds = static_cast<int>( hourOfDay( input.hour + input.minute / 60.0f + input.second / 3600.0f - input.lastSunset ) * 3600 + 0.5f );
        if ( ezani ) {
            seconds %= 12 * 3600;
            seconds += seconds < 3600 ? 12 * 3600 : 0;
        }
    }
    if ( name != nullptr ) {
        snprintf( out, size, "%s %02d:%02d", name, seconds / 3600 % 24, seconds / 60 % 60 );
    }
}
