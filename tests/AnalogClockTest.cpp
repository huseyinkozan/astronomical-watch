// Host test of main/AnalogClock.cpp: the ring, the marks or numerals, and the hands of the analog dial. Build and run:
// sh tests/run_host_tests.sh

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "AnalogClock.h"
#include "AodGlyphs.h"
#include "Constellations.h"
#include "FaceConfig.h"

static int s_checks = 0;
static int s_failures = 0;

static void check( const char *name, bool condition )
{
    ++s_checks;
    if ( !condition ) {
        printf( "FAIL %s\n", name );
        ++s_failures;
    }
}

typedef std::vector<AnalogClock::Part> Parts;

static void collect( void *context, const AnalogClock::Part &part )
{
    static_cast<Parts *>( context )->push_back( part );
}

static FaceConfig::Page dialPage()
{
    FaceConfig::Pages pages = {};
    FaceConfig::defaults( pages );
    FaceConfig::Page page = pages.pages[0];
    page.layout = FaceConfig::Large;
    page.marks = FaceConfig::NoMarks;
    page.flags = 0;
    return page;
}

static Parts partsOf( const FaceConfig::Page &page, int hour = 10, int minute = 10, int second = 0, int radius = 140,
                      bool timeValid = true, bool secondsHand = false )
{
    Parts parts;
    AnalogClock::draw( page, radius, timeValid, hour, minute, second, secondsHand, collect, &parts );
    return parts;
}

static int countOf( const Parts &parts, int kind, int colour )
{
    int found = 0;
    for ( size_t i = 0; i < parts.size(); ++i ) {
        found += ( kind < 0 || parts[i].kind == kind ) && ( colour < 0 || parts[i].colour == colour ) ? 1 : 0;
    }
    return found;
}

// The first part of `colour` (and `kind`, unless negative); a zero part when there is none.
static AnalogClock::Part firstOf( const Parts &parts, int kind, int colour )
{
    for ( size_t i = 0; i < parts.size(); ++i ) {
        if ( ( kind < 0 || parts[i].kind == kind ) && parts[i].colour == colour ) {
            return parts[i];
        }
    }
    return AnalogClock::Part();
}

static bool convex( const AnalogClock::Part &part )
{
    int turn = 0;
    for ( int i = 0; i < part.pointCount; ++i ) {
        const int16_t *a = part.points[i];
        const int16_t *b = part.points[( i + 1 ) % part.pointCount];
        const int16_t *c = part.points[( i + 2 ) % part.pointCount];
        const float cross = static_cast<float>( ( b[0] - a[0] ) * ( c[1] - b[1] ) - ( b[1] - a[1] ) * ( c[0] - b[0] ) );
        const float length = hypotf( static_cast<float>( b[0] - a[0] ), static_cast<float>( b[1] - a[1] ) ) +
                             hypotf( static_cast<float>( c[0] - b[0] ), static_cast<float>( c[1] - b[1] ) );
        // Whole pixels: a corner may lie a pixel inside.
        if ( std::fabs( cross ) <= 1.5f * length ) {
            continue;
        }
        const int sign = cross > 0 ? 1 : -1;
        if ( turn != 0 && sign != turn ) {
            return false;
        }
        turn = sign;
    }
    return true;
}

static float reach( const AnalogClock::Part &part )
{
    float farthest = 0;
    for ( int i = 0; i < part.pointCount; ++i ) {
        farthest = std::fmax( farthest, hypotf( part.points[i][0], part.points[i][1] ) );
    }
    return farthest;
}

static void handTests()
{
    FaceConfig::Page page = dialPage();
    // The round end adds half the width: 85 and 137 px in all.
    page.hands = FaceConfig::Baton;
    AnalogClock::Part hand = firstOf( partsOf( page, 3, 0 ), AnalogClock::Line, FaceConfig::HourColour );
    check( "dial: 3:00 hour hand right", hand.x0 == 0 && hand.y0 == 0 && hand.x1 == 81 && hand.y1 == 0 && hand.round );
    hand = firstOf( partsOf( page, 18, 0 ), AnalogClock::Line, FaceConfig::HourColour );
    check( "dial: 18:00 hour hand down", hand.x1 == 0 && hand.y1 == 81 );
    hand = firstOf( partsOf( page, 21, 45 ), AnalogClock::Line, FaceConfig::MinuteColour );
    check( "dial: 21:45 minute hand left", hand.x1 == -135 && hand.y1 == 0 );

    const int polygonHands[4] = { FaceConfig::Sword, FaceConfig::Dauphine, FaceConfig::Leaf, FaceConfig::Pencil };
    for ( int i = 0; i < 4; ++i ) {
        page.hands = static_cast<uint8_t>( polygonHands[i] );
        bool shaped = true;
        for ( int minute = 0; minute < 720; minute += 7 ) {
            const Parts parts = partsOf( page, minute / 60, minute % 60 );
            const AnalogClock::Part hour = firstOf( parts, AnalogClock::Polygon, FaceConfig::HourColour );
            const AnalogClock::Part minutes = firstOf( parts, AnalogClock::Polygon, FaceConfig::MinuteColour );
            shaped = shaped && countOf( parts, AnalogClock::Polygon, -1 ) == 2 && hour.pointCount >= 3 &&
                     minutes.pointCount <= AnalogClock::MaxPoints && hour.width == 0 && convex( hour ) && convex( minutes ) &&
                     std::fabs( reach( hour ) - 85 ) <= 1 && std::fabs( reach( minutes ) - 137 ) <= 1;
        }
        check( "dial: polygon hands convex and as long as the baton", shaped );
    }
    page.hands = FaceConfig::ArrowBaton;
    const Parts arrows = partsOf( page, 3, 0 );
    check( "dial: arrow hands are a line and a filled triangle", countOf( arrows, AnalogClock::Line, FaceConfig::HourColour ) == 1 &&
                                                                    countOf( arrows, AnalogClock::Polygon, FaceConfig::HourColour ) == 1 &&
                                                                    firstOf( arrows, AnalogClock::Polygon, FaceConfig::HourColour ).pointCount == 3 );

    page.hands = FaceConfig::Baton;
    page.flags = FaceConfig::OneHandFlag;
    const Parts one = partsOf( page, 19, 19 );
    hand = firstOf( one, AnalogClock::Line, FaceConfig::HourColour );
    const float a = ( 7 + 19 / 60.0f ) / 12 * 2 * static_cast<float>( M_PI );
    check( "dial: one hand at 19:19", std::fabs( hand.x1 - 134.2f * sinf( a ) ) <= 0.5f && std::fabs( hand.y1 + 134.2f * cosf( a ) ) <= 0.5f );
    check( "dial: one hand has no minute hand", countOf( one, -1, FaceConfig::MinuteColour ) == 0 );

    page.flags = 0;
    page.ring = FaceConfig::TickRing;
    hand = firstOf( partsOf( page, 6, 0 ), AnalogClock::Line, FaceConfig::MinuteColour );
    check( "dial: the minute hand ends at the ticks", hand.y1 >= -131 && hand.y1 <= -127 );
    page.ring = FaceConfig::NoRing;
    check( "dial: no seconds hand unless asked", countOf( partsOf( page ), -1, FaceConfig::SecondColour ) == 0 );
    const Parts seconds = partsOf( page, 10, 10, 15, 140, true, true );
    hand = firstOf( seconds, AnalogClock::Line, FaceConfig::SecondColour );
    check( "dial: seconds hand through the centre", hand.x0 == -21 && hand.y0 == 0 && hand.x1 == 137 && hand.y1 == 0 && hand.width == 2 );
    const AnalogClock::Part disc = firstOf( seconds, AnalogClock::Disc, FaceConfig::SecondColour );
    check( "dial: the seconds hand's only disc is the centre", countOf( seconds, -1, FaceConfig::SecondColour ) == 2 && disc.x0 == 0 &&
                                                                   disc.y0 == 0 && disc.radius == 3 );

    page.marks = FaceConfig::ThickShort;
    const Parts noTime = partsOf( page, 0, 0, 0, 140, false, true );
    check( "dial: without a time the marks only", noTime.size() == 12 && countOf( noTime, -1, FaceConfig::MarkColour ) == 12 );
}

static void polygonTests()
{
    const int16_t diamond[4][2] = { { 0, -10 }, { 10, 0 }, { 0, 10 }, { -10, 0 } };
    float left = 0;
    float right = 0;
    check( "polygon row: the middle", AnalogClock::polygonRow( diamond, 4, 0, left, right ) && left == -10 && right == 10 );
    check( "polygon row: halfway", AnalogClock::polygonRow( diamond, 4, -5, left, right ) && left == -5 && right == 5 );
    check( "polygon row: the tip", AnalogClock::polygonRow( diamond, 4, 10, left, right ) && left == 0 && right == 0 );
    check( "polygon row: outside", !AnalogClock::polygonRow( diamond, 4, 11, left, right ) );
    const int16_t box[4][2] = { { 2, 3 }, { 8, 3 }, { 8, 5 }, { 2, 5 } };
    check( "polygon row: a level edge", AnalogClock::polygonRow( box, 4, 3, left, right ) && left == 2 && right == 8 );
}

static void markTests()
{
    FaceConfig::Page page = dialPage();
    page.ring = FaceConfig::TickRing;
    check( "dial: 60 ticks without marks", countOf( partsOf( page ), AnalogClock::Line, FaceConfig::RingColour ) == 60 );
    page.marks = FaceConfig::ThickShort;
    Parts parts = partsOf( page );
    check( "dial: marks take the ticks' places", countOf( parts, AnalogClock::Line, FaceConfig::RingColour ) == 48 &&
                                                     countOf( parts, AnalogClock::Line, FaceConfig::MarkColour ) == 12 );
    page.positions = FaceConfig::Quarters;
    parts = partsOf( page );
    check( "dial: ticks at the hours without a mark", countOf( parts, AnalogClock::Line, FaceConfig::RingColour ) == 56 &&
                                                          countOf( parts, AnalogClock::Line, FaceConfig::MarkColour ) == 4 );
    page.ring = FaceConfig::RailwayRing;
    parts = partsOf( page );
    check( "dial: the railway keeps its sleepers", countOf( parts, AnalogClock::Line, FaceConfig::RingColour ) == 60 &&
                                                       countOf( parts, AnalogClock::Circle, FaceConfig::RingColour ) == 2 );

    page.ring = FaceConfig::TickRing;
    page.positions = FaceConfig::AllHours;
    page.marks = FaceConfig::DiamondMarks;
    parts = partsOf( page );
    check( "dial: small diamonds are filled", countOf( parts, AnalogClock::Polygon, FaceConfig::MarkColour ) == 12 &&
                                                  firstOf( parts, AnalogClock::Polygon, FaceConfig::MarkColour ).width == 0 );
    // A ring of circles keeps the marks inside, the others have them at the edge.
    page.marks = FaceConfig::ThinLong;
    page.positions = FaceConfig::TwelveOnly;
    const int rings[3] = { FaceConfig::NoRing, FaceConfig::TickRing, FaceConfig::RailwayRing };
    const int ends[3] = { -140, -140, -130 };
    for ( int i = 0; i < 3; ++i ) {
        page.ring = static_cast<uint8_t>( rings[i] );
        const AnalogClock::Part mark = firstOf( partsOf( page ), AnalogClock::Line, FaceConfig::MarkColour );
        check( "dial: a mark reaches the ring", mark.y1 == ends[i] && mark.y1 - mark.y0 == -28 );
    }

    page.ring = FaceConfig::NoRing;
    page.marks = FaceConfig::ArabicMarks;
    page.positions = FaceConfig::TwelveOnly;
    parts = partsOf( page );
    const AnalogClock::Part twelve = firstOf( parts, AnalogClock::Numeral, FaceConfig::MarkColour );
    check( "dial: twelve only", countOf( parts, AnalogClock::Numeral, -1 ) == 1 && twelve.value == 12 && twelve.x0 == 0 && twelve.size == 2 );
    page.ring = FaceConfig::TickRing;
    page.positions = FaceConfig::AllHours;
    parts = partsOf( page );
    check( "dial: numerals leave the ticks", countOf( parts, AnalogClock::Line, FaceConfig::RingColour ) == 60 &&
                                                 countOf( parts, -1, FaceConfig::MarkColour ) == 12 );
    check( "dial: smaller numerals on a small dial", firstOf( partsOf( page, 10, 10, 0, 100 ), AnalogClock::Numeral, FaceConfig::MarkColour ).size == 1 );
    page.marks = FaceConfig::RomanMarks;
    check( "dial: Roman numerals smallest", firstOf( partsOf( page, 10, 10, 0, 100 ), AnalogClock::Numeral, FaceConfig::MarkColour ).size == 0 &&
                                                firstOf( partsOf( page ), AnalogClock::Numeral, FaceConfig::MarkColour ).size == 1 );
}

static void zodiacTests()
{
    FaceConfig::Page page = dialPage();
    page.marks = FaceConfig::ZodiacSigns;
    page.positions = FaceConfig::TwelveOnly;
    Parts parts = partsOf( page );
    check( "zodiac: always twelve signs", countOf( parts, AnalogClock::Sign, FaceConfig::MarkColour ) == 12 );
    AnalogClock::Part aries = firstOf( parts, AnalogClock::Sign, FaceConfig::MarkColour );
    check( "zodiac: Aries at 1 o'clock", aries.value == 0 && aries.x0 > 0 && aries.y0 < 0 && std::fabs( aries.x0 / static_cast<float>( -aries.y0 ) - 0.577f ) < 0.02f );
    page.flags = FaceConfig::ZodiacWheelFlag;
    page.marks = FaceConfig::ConstellationMarks;
    parts = partsOf( page );
    aries = firstOf( parts, AnalogClock::Figure, FaceConfig::MarkColour );
    check( "zodiac: the wheel starts at 9 o'clock", countOf( parts, AnalogClock::Figure, -1 ) == 12 && aries.value == 0 &&
                                                        aries.x0 == -110 && aries.y0 == 0 );
    bool taurusBelow = false;
    for ( size_t i = 0; i < parts.size(); ++i ) {
        taurusBelow = taurusBelow || ( parts[i].kind == AnalogClock::Figure && parts[i].value == 1 && parts[i].x0 < 0 && parts[i].y0 > 0 );
    }
    check( "zodiac: the wheel turns counter-clockwise", taurusBelow );
    check( "zodiac: the figures' size", aries.radius == 27 && firstOf( partsOf( page, 10, 10, 0, 100 ), AnalogClock::Figure, FaceConfig::MarkColour ).radius == 19 );
}

// The box of a numeral's always-on bitmap around the dial's centre: left, top, right, bottom.
static void inkBox( const AnalogClock::Part &part, int system, int box[4] )
{
    const AodGlyph &glyph = system < 3 ? aodNumerals[system][part.size][part.value - 1] : aodSigns[part.value];
    box[0] = part.x0 - glyph.width / 2;
    box[1] = part.y0 - glyph.height / 2;
    box[2] = box[0] + glyph.width;
    box[3] = box[1] + glyph.height;
}

// The numerals and the signs on every dial: out to the ring or the edge but not over it, and clear
// of their neighbours.
static void numeralTests()
{
    const float insides[FaceConfig::RingCount] = { 1.0f, 0.94f, 0.965f, 0.93f, 0.985f, 0.94f };
    for ( int system = 0; system < 4; ++system ) {
        for ( int ring = 0; ring < FaceConfig::RingCount; ++ring ) {
            FaceConfig::Page page = dialPage();
            page.ring = static_cast<uint8_t>( ring );
            page.marks = static_cast<uint8_t>( system < 3 ? FaceConfig::LatinMarks + system : FaceConfig::ZodiacSigns );
            for ( int r = 100; r <= 189; ++r ) {
                const Parts all = partsOf( page, 0, 0, 0, r, false );
                Parts parts;
                for ( size_t i = 0; i < all.size(); ++i ) {
                    if ( all[i].kind >= AnalogClock::Numeral ) {
                        parts.push_back( all[i] );
                    }
                }
                float farthest = 0;
                bool apart = parts.size() == 12;
                for ( size_t i = 0; i < parts.size(); ++i ) {
                    int box[4];
                    int next[4];
                    inkBox( parts[i], system, box );
                    inkBox( parts[( i + 1 ) % parts.size()], system, next );
                    farthest = std::fmax( farthest, hypotf( std::fmax( abs( box[0] ), abs( box[2] ) ), std::fmax( abs( box[1] ), abs( box[3] ) ) ) );
                    apart = apart && ( box[0] >= next[2] + 2 || next[0] >= box[2] + 2 || box[1] >= next[3] + 2 || next[1] >= box[3] + 2 );
                }
                char name[96];
                snprintf( name, sizeof( name ), "dial: numerals %d in ring %d at R %d: %.1f", system, ring, r, farthest );
                check( name, apart && farthest <= insides[ring] * r + 1.5f && farthest >= insides[ring] * r - 8 );
            }
        }
    }
}

// Every combination at every dial size: nothing outside the dial, nothing of the numerals' band on
// the Half arcs' small dial.
static void combinationTests()
{
    const int radii[4] = { 70, 100, 140, 189 };
    bool inside = true;
    bool halfArcs = true;
    int most = 0;
    for ( int r = 0; r < 4; ++r ) {
        for ( int n = 0; n < FaceConfig::RingCount * FaceConfig::MarksCount * FaceConfig::PositionsCount; ++n ) {
            FaceConfig::Page page = dialPage();
            page.layout = radii[r] == 70 ? FaceConfig::HalfArcs : FaceConfig::Large;
            page.ring = n % FaceConfig::RingCount;
            page.marks = n / FaceConfig::RingCount % FaceConfig::MarksCount;
            page.positions = static_cast<uint8_t>( n / ( FaceConfig::RingCount * FaceConfig::MarksCount ) );
            page.hands = n % FaceConfig::HandsCount;
            page.flags = n % 5 == 0 ? FaceConfig::OneHandFlag : 0;
            const Parts parts = partsOf( page, n % 24, n % 60, n % 60, radii[r], true, true );
            most = parts.size() > static_cast<size_t>( most ) ? static_cast<int>( parts.size() ) : most;
            for ( size_t i = 0; i < parts.size(); ++i ) {
                const AnalogClock::Part &part = parts[i];
                const float centre = hypotf( part.x0, part.y0 ) + ( part.kind == AnalogClock::Line || part.kind == AnalogClock::Polygon ? 0 : part.radius );
                inside = inside && centre <= radii[r] + 8 && hypotf( part.x1, part.y1 ) <= radii[r] + 8;
                if ( part.kind == AnalogClock::Polygon ) {
                    // The points are around the clock's centre, like every other place.
                    inside = inside && reach( part ) <= radii[r] + 8 && part.pointCount <= AnalogClock::MaxPoints;
                }
                halfArcs = halfArcs && ( page.layout != FaceConfig::HalfArcs || part.kind < AnalogClock::Numeral );
            }
        }
    }
    check( "dial: every combination inside the dial", inside );
    check( "dial: no numerals and no zodiac on Half arcs", halfArcs );
    printf( "Analog clock: at most %d parts\n", most );
}

// main/Constellations.c, made by tools/make_constellations.py.
static void constellationTests()
{
    bool sound = true;
    for ( int i = 0; i < 12; ++i ) {
        const Constellation &figure = constellations[i];
        sound = sound && figure.starCount >= 2 && figure.starCount <= 20 && figure.lineCount >= 1 && figure.lineCount <= 20;
        bool fills = false;
        for ( int n = 0; n < figure.starCount; ++n ) {
            const ConstellationStar &star = figure.stars[n];
            fills = fills || abs( star.x ) == 100 || abs( star.y ) == 100;
            sound = sound && abs( star.x ) <= 100 && abs( star.y ) <= 100 && star.radius >= 1 && star.radius <= 3;
        }
        for ( int n = 0; n < figure.lineCount; ++n ) {
            sound = sound && figure.lines[n][0] < figure.starCount && figure.lines[n][1] < figure.starCount;
        }
        sound = sound && fills;
    }
    check( "constellations: twelve figures that fill their box", sound );
}

static void dialTests()
{
    constellationTests();
    handTests();
    polygonTests();
    markTests();
    numeralTests();
    zodiacTests();
    combinationTests();
}

int main()
{
    dialTests();

    printf( "Analog clock: %d checks, %d failures\n", s_checks, s_failures );
    return s_failures == 0 ? 0 : 1;
}
