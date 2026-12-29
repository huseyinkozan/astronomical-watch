#include "FaceConfig.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "FaceFit.h"
#include "SevenSegment.h"

// A page is its numbers in encode()'s order, one byte each.
static_assert( sizeof( FaceConfig::Page ) == FaceConfig::NumbersPerPage, "the numbers of a page" );

// By FaceConfig::Palette.
static const uint32_t s_palette[FaceConfig::PaletteCount] = { 0x000000, 0xFFFFFF, 0xC8C8C8, 0x707070, 0xFFB040, 0xFFE040,
                                                              0xFF7A1A, 0xFF3030, 0xFF9AB8, 0xFF40E0, 0xA060FF, 0x3060FF,
                                                              0x80B8FF, 0x50DCFF, 0x30D060, 0xB0F040 };
// By FaceConfig::ColourPart: light grey marks, so that a hand over a mark does not look longer.
static const uint8_t s_defaultColours[FaceConfig::ColourPartCount] = { FaceConfig::Grey,     FaceConfig::LightGrey,
                                                                       FaceConfig::White,    FaceConfig::White,
                                                                       FaceConfig::White,    FaceConfig::Amber,
                                                                       FaceConfig::NoColour, FaceConfig::NoColour };

static int gaugeParameterLimit( int item );

static int itemLimit( int slot )
{
    return slot < FaceConfig::TextSlotCount ? static_cast<int>( FaceConfig::TextItemCount )
                                            : static_cast<int>( FaceConfig::CornerItemCount );
}

// How many values the parameter of a slot holding `item` can take: a city or a counter index, else
// only 0.
static int parameterLimit( int slot, int item )
{
    if ( slot < FaceConfig::TextSlotCount && item == FaceConfig::CityTime ) {
        return FaceConfig::CityCount;
    }
    if ( slot < FaceConfig::TextSlotCount && item == FaceConfig::DayCounter ) {
        return FaceConfig::CounterCount;
    }
    if ( slot >= FaceConfig::TextSlotCount && item == FaceConfig::AlarmDays ) {
        return FaceConfig::AlarmCount;
    }
    return 1;
}

// The owner's choice of 2026-12-26, as encode() writes them: eight different ways to see the time.
// The slots mean the same from page to page: the date or, on a face without digits, the time on the top edge, the emergency
// card's blood type on the bottom edge, the weekday ring, the time icon, the Moon's phase and the Wi-Fi icon in the corners.
// 1. Full arcs around an analog clock with the seconds hand, Milky Way and planets.
// 2. A plain dial with Latin numerals and a red seconds hand, nothing in the corners.
// 3. The Sun's day around the Earth, the time on top.
// 4. Half arcs, JetBrains Mono, Milky Way and planets; the planets of the weekday and of the hour, the Sun's altitude.
// 5. The hourglass, the time on top and the day of the month top right.
// 6. The sundial and star clock, the time on top and its own time at the bottom.
// 7. The division of time, now in cyan.
// 8. The tower.
// Then every other face of the site's examples, as its pictures show it (docs/face.md): 9 Large digits; 10 Seven
// segment; 11 Two lines; 12 Full arcs, digital; 13 With the tide; 14 With the cycle; 15 Dials: numerals; 16 Arabic
// numerals; 17 Roman numerals; 18 Quarters; 19 Diver; 20 Pilot; 21 Dress; 22 One hand; 23 Zodiac signs; 24
// Constellations; 25 Calendar; 26 Sand star; 27 Spiral; 28 24-hour dial; 29 Ezani hours; 30 Italian hours; 31
// Japanese hours; 32 The Sun's day; 33 Flower of life; 34 Rings of time; 35 Rings, Hijri; 36 Sunflower; 37 Sunflower,
// two rows; 38 Sunflower, one row.
// The corner gauges: the day or night, the battery, the Moon's pass and the display timeout.
#if CONFIG_WATCH_LANDSCAPE
// The turned screen is lower: no texts on the dials (1, 2), so that they grow; no inner texts on the half arcs (4);
// only the bottom text on the division of time (7). From 9 on: no inner texts, none at all on a dial.
static const char *const s_defaultPages =
    "1,1,1,0,7,0,0,0,0,2,14,1,17,0,0,0,0,0,0,0,0,89,0,1,0,0,3,2,1,1,1,4,0,0;"
    "0,1,0,2,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,9,3,11,0,0,3,2,1,1,1,7,0,0;"
    "0,11,3,0,1,12,0,0,20,0,0,0,17,0,0,0,0,0,0,0,0,9,2,5,0,0,3,2,1,7,4,1,0,0;"
    "2,0,0,0,6,2,0,0,20,2,8,1,17,0,0,0,0,0,0,0,0,89,0,1,0,0,3,2,1,1,1,4,0,0;"
    "0,5,0,0,1,12,0,0,20,2,4,1,17,0,0,0,0,0,0,0,0,121,0,1,0,0,3,5,1,1,4,1,0,0;"
    "0,10,0,0,1,12,0,0,21,0,0,1,17,0,0,0,0,0,0,0,0,73,0,1,0,0,3,2,1,1,4,1,0,0;"
    "0,3,1,0,1,0,0,0,20,0,0,0,0,0,0,0,0,0,0,0,0,89,0,1,0,0,3,2,1,1,13,1,0,0;"
    "0,8,0,0,1,2,0,0,20,0,0,0,17,0,0,0,0,0,0,0,0,9,2,5,0,0,3,2,1,1,4,1,0,0;"
    "0,0,0,0,0,0,0,0,20,0,0,0,0,0,0,0,0,0,0,0,0,8,0,1,0,0,3,2,1,1,1,4,0,0;"
    "0,0,1,0,0,2,0,0,20,2,8,1,17,0,0,0,0,0,0,0,0,89,0,1,0,0,3,2,1,1,1,4,0,0;"
    "3,0,1,0,0,2,0,0,20,2,8,1,17,0,0,0,0,0,0,0,0,89,0,1,0,0,3,2,1,1,1,4,0,0;"
    "1,0,1,0,6,2,0,0,20,2,0,1,17,0,0,0,0,0,0,0,0,25,0,1,0,0,3,2,1,1,1,4,0,0;"
    "1,0,1,0,6,2,0,0,20,19,0,1,17,0,0,0,0,0,0,0,0,25,0,1,0,0,3,2,1,1,1,4,0,0;"
    "2,0,0,0,6,0,0,0,20,2,8,18,17,0,0,0,0,0,0,0,0,88,0,1,0,0,3,2,1,1,1,4,0,0;"
    "0,1,0,5,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,3,11,0,0,2,1,1,1,1,6,0,0;"
    "0,1,0,3,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,12,0,0,2,1,1,1,1,9,0,0;"
    "0,1,0,2,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,3,13,0,0,2,1,1,1,1,11,0,0;"
    "0,1,0,4,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,11,0,1,1,1,1,4,4,7,0,0;"
    "0,1,0,1,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,1,0,0,1,1,1,1,1,7,0,0;"
    "0,1,0,4,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,8,0,0,2,1,1,1,1,6,0,0;"
    "0,1,0,2,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,4,0,0,2,2,1,5,5,5,0,0;"
    "0,1,0,0,8,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,11,0,0,2,1,1,6,6,1,0,0;"
    "0,1,0,3,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,5,9,0,0,3,5,1,1,1,4,0,11;"
    "0,1,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,4,10,0,0,3,12,1,1,1,4,0,0;"
    "0,4,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,0,0,3,2,1,1,4,1,0,0;"
    "0,6,0,0,1,12,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,9,0,1,0,0,3,2,1,1,4,1,0,0;"
    "0,7,0,0,1,0,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,8,0,1,0,0,3,2,1,1,4,1,0,0;"
    "0,9,0,0,1,12,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,9,0,1,0,0,11,2,1,1,4,1,0,0;"
    "0,9,0,0,1,12,0,0,21,0,0,0,0,0,0,0,0,0,0,0,0,9,0,1,1,0,11,2,1,1,4,1,0,0;"
    "0,9,0,0,1,12,0,0,21,0,0,0,0,0,0,0,0,0,0,0,0,9,0,1,2,0,11,2,1,1,4,1,0,0;"
    "0,9,0,0,1,12,0,0,21,0,0,0,0,0,0,0,0,0,0,0,0,9,0,1,3,0,11,2,1,1,4,1,0,0;"
    "0,11,0,0,1,0,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,8,0,1,0,0,3,2,1,1,4,1,0,0;"
    "0,12,0,0,1,12,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,9,0,1,0,0,3,2,1,4,1,1,0,0;"
    "0,13,0,0,1,12,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,9,0,1,0,0,3,2,1,12,4,1,0,0;"
    "0,13,0,0,65,12,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,9,0,1,0,0,3,2,1,12,4,1,0,0;"
    "0,14,0,0,1,12,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,9,0,1,0,0,3,4,1,4,1,1,0,0;"
    "0,14,0,0,33,0,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,8,0,1,0,0,3,4,1,4,1,1,0,0;"
    "0,14,0,0,65,0,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,8,0,1,0,0,3,4,1,4,1,1,0,0"
    "/1,2,3,19,0,0,0,0";
#else
static const char *const s_defaultPages =
    "1,1,1,0,7,2,0,0,20,2,14,1,17,0,0,0,0,0,0,0,0,89,0,1,0,0,3,2,1,1,1,4,0,0;"
    "0,1,0,2,1,2,0,0,20,0,0,0,0,0,0,0,0,0,0,0,0,9,3,11,0,0,3,2,1,1,1,7,0,0;"
    "0,11,3,0,1,12,0,0,20,0,0,0,17,0,0,0,0,0,0,0,0,9,2,5,0,0,3,2,1,7,4,1,0,0;"
    "2,0,0,0,6,2,23,22,20,2,8,1,17,0,0,0,0,0,0,0,0,89,0,1,0,0,3,2,1,1,1,4,0,0;"
    "0,5,0,0,1,12,0,0,20,2,4,1,17,0,0,0,0,0,0,0,0,121,0,1,0,0,3,5,1,1,4,1,0,0;"
    "0,10,0,0,1,12,0,0,21,0,0,1,17,0,0,0,0,0,0,0,0,73,0,1,0,0,3,2,1,1,4,1,0,0;"
    "0,3,1,0,1,2,0,0,20,2,0,1,17,0,0,0,0,0,0,0,0,89,0,1,0,0,3,2,1,1,13,1,0,0;"
    "0,8,0,0,1,2,0,0,20,0,0,0,17,0,0,0,0,0,0,0,0,9,2,5,0,0,3,2,1,1,4,1,0,0;"
    "0,0,0,0,0,0,2,4,20,0,0,0,0,0,0,0,0,0,0,0,0,8,0,1,0,0,3,2,1,1,1,4,0,0;"
    "0,0,1,0,0,2,5,0,20,2,8,1,17,0,0,0,0,0,0,0,0,89,0,1,0,0,3,2,1,1,1,4,0,0;"
    "3,0,1,0,0,2,5,0,20,2,8,1,17,0,0,0,0,0,0,0,0,89,0,1,0,0,3,2,1,1,1,4,0,0;"
    "1,0,1,0,6,2,4,0,20,2,0,1,17,0,0,0,0,0,0,0,0,25,0,1,0,0,3,2,1,1,1,4,0,0;"
    "1,0,1,0,6,2,4,0,20,19,0,1,17,0,0,0,0,0,0,0,0,25,0,1,0,0,3,2,1,1,1,4,0,0;"
    "2,0,0,0,6,0,0,0,20,2,8,18,17,0,0,0,0,0,0,0,0,88,0,1,0,0,3,2,1,1,1,4,0,0;"
    "0,1,0,5,1,13,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,9,3,11,0,0,2,1,1,1,1,6,0,0;"
    "0,1,0,3,1,13,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,9,1,12,0,0,2,1,1,1,1,9,0,0;"
    "0,1,0,2,1,13,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,9,3,13,0,0,2,1,1,1,1,11,0,0;"
    "0,1,0,4,1,13,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,9,1,11,0,1,1,1,1,4,4,7,0,0;"
    "0,1,0,1,1,13,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,9,1,1,0,0,1,1,1,1,1,7,0,0;"
    "0,1,0,4,1,13,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,9,1,8,0,0,2,1,1,1,1,6,0,0;"
    "0,1,0,2,1,13,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,9,0,4,0,0,2,2,1,5,5,5,0,0;"
    "0,1,0,0,8,13,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,9,1,11,0,0,2,1,1,6,6,1,0,0;"
    "0,1,0,3,1,13,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,9,5,9,0,0,3,5,1,1,1,4,0,11;"
    "0,1,0,0,1,13,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,9,4,10,0,0,3,12,1,1,1,4,0,0;"
    "0,4,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,0,0,3,2,1,1,4,1,0,0;"
    "0,6,0,0,1,12,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,9,0,1,0,0,3,2,1,1,4,1,0,0;"
    "0,7,0,0,1,0,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,8,0,1,0,0,3,2,1,1,4,1,0,0;"
    "0,9,0,0,1,12,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,9,0,1,0,0,11,2,1,1,4,1,0,0;"
    "0,9,0,0,1,12,0,0,21,0,0,0,0,0,0,0,0,0,0,0,0,9,0,1,1,0,11,2,1,1,4,1,0,0;"
    "0,9,0,0,1,12,0,0,21,0,0,0,0,0,0,0,0,0,0,0,0,9,0,1,2,0,11,2,1,1,4,1,0,0;"
    "0,9,0,0,1,12,0,0,21,0,0,0,0,0,0,0,0,0,0,0,0,9,0,1,3,0,11,2,1,1,4,1,0,0;"
    "0,11,0,0,1,0,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,8,0,1,0,0,3,2,1,1,4,1,0,0;"
    "0,12,0,0,1,12,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,9,0,1,0,0,3,2,1,4,1,1,0,0;"
    "0,13,0,0,1,12,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,9,0,1,0,0,3,2,1,12,4,1,0,0;"
    "0,13,0,0,65,12,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,9,0,1,0,0,3,2,1,12,4,1,0,0;"
    "0,14,0,0,1,12,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,9,0,1,0,0,3,4,1,4,1,1,0,0;"
    "0,14,0,0,33,0,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,8,0,1,0,0,3,4,1,4,1,1,0,0;"
    "0,14,0,0,65,0,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,8,0,1,0,0,3,4,1,4,1,1,0,0"
    "/1,2,3,19,0,0,0,0";
#endif

const char *FaceConfig::defaultText()
{
    return s_defaultPages;
}

void FaceConfig::defaults( Pages &pages )
{
    pages = {};
    if ( !decode( s_defaultPages, pages ) ) {
        // Not reached while the host tests pass: one Large page with the Mono digits.
        pages = {};
        pages.count = 1;
        pages.pages[0].layout = Large;
        pages.pages[0].clock = DigitalClock;
        clamp( pages );
    }
}

uint32_t FaceConfig::rgb( int palette )
{
    return palette >= 0 && palette < PaletteCount ? s_palette[palette] : 0;
}

bool FaceConfig::moonOrbitScale( const Page &page )
{
    return page.layout == FullArcs && page.clock == AnalogClock && page.ring == NoRing && page.marks == NoMarks;
}

bool FaceConfig::slotOffered( const Page &page, int slot )
{
    switch ( page.clock ) {
    case DivisionFace:
        return slot != TopInner && slot != BottomInner;
    case CalendarFace:
        return slot == BottomEdge;
    case SpiralFace:
        return slot != TopInner;
    default:
        return true;
    }
}

bool FaceConfig::wide( const Page &page )
{
    return page.items[TopInner] == NoText && page.items[BottomInner] == NoText;
}

// The Full arcs' wide digits: the seven segments' height, the largest whose box stays inside the Moon's orbit
// with every corner and edge in use (JetBrains Mono Light 80 is a little narrower).
static const int s_wideDigitHeight = 79;
// The Sun's dot reaches this far beyond its orbit.
static const float s_sunDot = 9;
// The Half arcs' wide clock goes below the horizon, between these centre lines.
static const int s_lowestCentre = Screen::Height - 32;
// Without the wide layout: the clock between the horizon and the bottom slots, and its dial.
static const int s_halfClockY = FaceConfig::HorizonY + ( Screen::Landscape ? 70 : 78 );
static const int s_halfDialRadius = Screen::Landscape ? 58 : 70;
static const float s_smallestDial = Screen::Landscape ? 120 : 140;

FaceConfig::ClockPlace FaceConfig::clockPlace( const Page &page )
{
    // The mock-up's places: Full arcs inside the Moon's orbit (r 122), Half arcs below the
    // horizon (y 232) and above the bottom slots.
    const bool grow = wide( page );
    if ( page.layout == FullArcs ) {
        // As the Moon's orbit is the hands' scale, they reach closer to it.
        const float dial = moonOrbitScale( page ) ? 108.0f : 100.0f;
        const float free = ( FaceFit::freeRadius( page, CentreX, ClockY ) - s_sunDot ) / 150;
        if ( !grow ) {
            // The turned screen is too low for the full orbits between inner texts.
            const float narrow = Screen::Landscape ? std::fmin( 1.0f, free ) : 1.0f;
            return { ClockY, 64, static_cast<int>( dial * narrow ), narrow, ClockY, MediumDigits };
        }
        const float scale = std::fmax( 1.0f, free );
        return { ClockY, s_wideDigitHeight, static_cast<int>( std::lround( dial * scale ) ), scale, ClockY, WideDigits };
    }
    if ( page.layout == HalfArcs ) {
        if ( !grow ) {
            return { s_halfClockY, 64, s_halfDialRadius, 1, HorizonY, MediumDigits };
        }
        const int horizon = HorizonY;
        const float scale = std::fmax( 1.0f, ( FaceFit::freeRadius( page, CentreX, horizon ) - s_sunDot ) / 150 );
        // The analog dial: the largest below the horizon.
        int dialY = s_halfClockY;
        float dialRadius = s_halfDialRadius;
        for ( int y = horizon + FaceFit::Margin; y <= s_lowestCentre; ++y ) {
            const float r = std::fmin( FaceFit::freeRadius( page, CentreX, y ), static_cast<float>( y - horizon - FaceFit::Margin ) );
            if ( r > dialRadius ) {
                dialRadius = r;
                dialY = y;
            }
        }
        // The Large digits, in the middle of the centre lines where they fit below the horizon. As
        // wide as the wider of the two digit styles: the seven segments (JetBrains Mono Light 110
        // takes 5 x 66 px).
        const float halfWidth = std::fmax( SevenSegment::timeWidth( 122 ), 5 * 66.0f ) / 2;
        const int half = 61;
        int first = -1;
        int last = -1;
        for ( int y = horizon + FaceFit::Margin + half; y <= s_lowestCentre; ++y ) {
            if ( FaceFit::boxFits( page, CentreX, y, halfWidth, half ) ) {
                first = first < 0 ? y : first;
                last = y;
            } else if ( first >= 0 ) {
                break;
            }
        }
        const bool digitsFit = first >= 0;
        const int digitsY = digitsFit ? ( first + last ) / 2 : s_halfClockY;
        const bool analog = page.clock == AnalogClock;
        return { analog ? dialY : digitsY, digitsFit ? 122 : 64, static_cast<int>( dialRadius ), scale, horizon,
                 static_cast<uint8_t>( digitsFit ? LargeDigits : MediumDigits ) };
    }
    const int radius = static_cast<int>( std::fmax( s_smallestDial, FaceFit::freeRadius( page, CentreX, ClockY ) ) );
    if ( page.layout == TwoLines && page.clock != AnalogClock ) {
        // 140 px digits: the largest that keep the margins with every slot in use.
        return { ClockY, 140, radius, 1, ClockY, TwoLineDigits };
    }
    if ( page.clock == SunDayFace ) {
        // The digits inside the Sun's orbit, as on Full arcs.
        const float reach = std::hypot( SevenSegment::timeWidth( s_wideDigitHeight ) / 2, s_wideDigitHeight / 2.0f );
        const bool large = reach + FaceFit::Margin <= sunOrbit( static_cast<float>( radius ) );
        return { ClockY, large ? s_wideDigitHeight : 64, radius, 1, ClockY, static_cast<uint8_t>( large ? WideDigits : MediumDigits ) };
    }
    return { ClockY, 122, radius, 1, ClockY, LargeDigits };
}

// Every part needs a colour except the backgrounds, which take no grey (a large grey area
// shimmers on this panel).
static bool colourValid( int part, int colour )
{
    if ( part == FaceConfig::PageBackground || part == FaceConfig::DialBackground ) {
        return colour < FaceConfig::PaletteCount && colour != FaceConfig::LightGrey && colour != FaceConfig::Grey;
    }
    return colour > FaceConfig::NoColour && colour < FaceConfig::PaletteCount;
}

static int digitalLimit( const FaceConfig::Page &page )
{
    return page.clock == FaceConfig::SunDayFace ? FaceConfig::DigitalStyleCount : FaceConfig::NoDigits;
}

static bool pageValid( const FaceConfig::Page &page )
{
    if ( page.layout >= FaceConfig::TemplateCount || page.clock >= FaceConfig::ClockTypeCount ||
         page.digital >= digitalLimit( page ) || page.hands >= FaceConfig::HandsCount ||
         page.ring >= FaceConfig::RingCount || page.marks >= FaceConfig::MarksCount || page.outerRing >= FaceConfig::OuterRingCount ||
         ( FaceConfig::isTimeFace( page ) && page.layout != FaceConfig::Large ) ||
         page.positions >= FaceConfig::PositionsCount ) {
        return false;
    }
    for ( int part = 0; part < FaceConfig::ColourPartCount; ++part ) {
        if ( !colourValid( part, page.colours[part] ) ) {
            return false;
        }
    }
    for ( int slot = 0; slot < FaceConfig::SlotCount; ++slot ) {
        if ( page.items[slot] != 0 && !FaceConfig::slotOffered( page, slot ) ) {
            return false;
        }
        if ( page.items[slot] >= itemLimit( slot ) || page.parameters[slot] >= parameterLimit( slot, page.items[slot] ) ) {
            return false;
        }
    }
    return true;
}

bool FaceConfig::valid( const Pages &pages )
{
    for ( int i = 0; i < 4; ++i ) {
        if ( pages.gauges[i] >= GaugeItemCount || pages.gaugeParameters[i] >= gaugeParameterLimit( pages.gauges[i] ) ) {
            return false;
        }
    }
    if ( pages.count < 1 || pages.count > MaxPages ) {
        return false;
    }
    for ( int i = 0; i < pages.count; ++i ) {
        if ( !pageValid( pages.pages[i] ) ) {
            return false;
        }
    }
    return true;
}

static void clampPage( FaceConfig::Page &page )
{
    if ( page.layout >= FaceConfig::TemplateCount ) {
        page.layout = 0;
    }
    if ( page.clock >= FaceConfig::ClockTypeCount ) {
        page.clock = 0;
    }
    if ( page.digital >= digitalLimit( page ) ) {
        page.digital = 0;
    }
    if ( page.hands >= FaceConfig::HandsCount ) {
        page.hands = 0;
    }
    if ( page.ring >= FaceConfig::RingCount ) {
        page.ring = 0;
    }
    if ( page.marks >= FaceConfig::MarksCount ) {
        page.marks = 0;
    }
    if ( page.outerRing >= FaceConfig::OuterRingCount ) {
        page.outerRing = 0;
    }
    if ( FaceConfig::isTimeFace( page ) ) {
        page.layout = FaceConfig::Large;
    }
    if ( page.positions >= FaceConfig::PositionsCount ) {
        page.positions = 0;
    }
    for ( int part = 0; part < FaceConfig::ColourPartCount; ++part ) {
        if ( !colourValid( part, page.colours[part] ) ) {
            page.colours[part] = s_defaultColours[part];
        }
    }
    for ( int slot = 0; slot < FaceConfig::SlotCount; ++slot ) {
        if ( page.items[slot] >= itemLimit( slot ) || !FaceConfig::slotOffered( page, slot ) ) {
            page.items[slot] = 0;
        }
        if ( page.parameters[slot] >= parameterLimit( slot, page.items[slot] ) ) {
            page.parameters[slot] = 0;
        }
    }
}

static int gaugeParameterLimit( int item )
{
    if ( item == FaceConfig::DayCounterGauge ) {
        return 16;
    }
    return item == FaceConfig::HourGauge ? 2 : 1;
}

static void clampGauges( FaceConfig::Pages &pages )
{
    for ( int i = 0; i < 4; ++i ) {
        if ( pages.gauges[i] >= FaceConfig::GaugeItemCount ) {
            pages.gauges[i] = FaceConfig::NoGauge;
        }
        if ( pages.gaugeParameters[i] >= gaugeParameterLimit( pages.gauges[i] ) ) {
            pages.gaugeParameters[i] = 0;
        }
    }
}

void FaceConfig::clamp( Pages &pages )
{
    clampGauges( pages );
    if ( pages.count < 1 ) {
        pages.count = 1;
    }
    if ( pages.count > MaxPages ) {
        pages.count = MaxPages;
    }
    for ( int i = 0; i < pages.count; ++i ) {
        clampPage( pages.pages[i] );
    }
}

int FaceConfig::encode( const Pages &pages, char *text, int size )
{
    int length = 0;
    for ( int i = 0; i < pages.count; ++i ) {
        const uint8_t *numbers = reinterpret_cast<const uint8_t *>( &pages.pages[i] );
        for ( int n = 0; n < NumbersPerPage; ++n ) {
            const char *separator = n > 0 ? "," : ( i > 0 ? ";" : "" );
            const int written = snprintf( text + length, size - length, "%s%d", separator, numbers[n] );
            if ( written < 0 || written >= size - length ) {
                return -1;
            }
            length += written;
        }
    }
    // The corner gauges after the pages: "/" and their four items and four parameters.
    for ( int n = 0; n < 8; ++n ) {
        const int value = n < 4 ? pages.gauges[n] : pages.gaugeParameters[n - 4];
        const int written = snprintf( text + length, size - length, "%s%d", n == 0 ? "/" : ",", value );
        if ( written < 0 || written >= size - length ) {
            return -1;
        }
        length += written;
    }
    return length;
}

static bool decodePages( const char *text, FaceConfig::Pages &result )
{
    result = {};
    const char *cursor = text;
    while ( true ) {
        if ( result.count >= FaceConfig::MaxPages ) {
            return false;
        }
        uint8_t *numbers = reinterpret_cast<uint8_t *>( &result.pages[result.count++] );
        for ( int n = 0; n < FaceConfig::NumbersPerPage; ++n ) {
            char *end = nullptr;
            const long value = strtol( cursor, &end, 10 );
            if ( end == cursor || value < 0 || value > 255 ) {
                return false;
            }
            numbers[n] = static_cast<uint8_t>( value );
            cursor = end;
            const char expected = n < FaceConfig::NumbersPerPage - 1 ? ',' : ';';
            if ( *cursor == expected ) {
                ++cursor;
            } else if ( !( n == FaceConfig::NumbersPerPage - 1 && ( *cursor == '\0' || *cursor == '/' ) ) ) {
                return false;
            }
        }
        if ( *cursor == '\0' || *cursor == '/' ) {
            break;
        }
    }
    // Development builds before v0.0.13 kept an analog dial's numerals in the outer ring's byte.
    for ( int i = 0; i < result.count; ++i ) {
        FaceConfig::Page &page = result.pages[i];
        if ( page.clock == FaceConfig::AnalogClock && page.outerRing >= 1 && page.outerRing <= 3 ) {
            page.marks = page.marks == FaceConfig::NoMarks ? static_cast<uint8_t>( FaceConfig::LatinMarks + page.outerRing - 1 ) : page.marks;
            page.outerRing = FaceConfig::NoOuterRing;
        }
    }
    // The corner gauges; an older string without them gets the default four (named here: the
    // defaults themselves are decoded from a string).
    static const uint8_t s_defaultGauges[4] = { FaceConfig::DayNightGauge, FaceConfig::BatteryGauge, FaceConfig::MoonPassGauge, FaceConfig::TimeoutGauge };
    for ( int i = 0; i < 4; ++i ) {
        result.gauges[i] = s_defaultGauges[i];
        result.gaugeParameters[i] = 0;
    }
    if ( *cursor == '/' ) {
        ++cursor;
        for ( int n = 0; n < 8; ++n ) {
            char *end = nullptr;
            const long value = strtol( cursor, &end, 10 );
            if ( end == cursor || value < 0 || value > 255 || ( n < 7 && *end != ',' ) || ( n == 7 && *end != '\0' ) ) {
                return false;
            }
            if ( n < 4 ) {
                result.gauges[n] = static_cast<uint8_t>( value );
            } else {
                result.gaugeParameters[n - 4] = static_cast<uint8_t>( value );
            }
            cursor = end + ( n < 7 ? 1 : 0 );
        }
    }
    FaceConfig::clamp( result );
    return true;
}

bool FaceConfig::decode( const char *text, Pages &pages )
{
    const bool valid = decodePages( text, pages );
    if ( !valid ) {
        pages.count = 0;
    }
    return valid;
}

int FaceConfig::shown( const Pages &pages, int list[MaxPages] )
{
    int count = 0;
    for ( int i = 0; i < pages.count && i < MaxPages; ++i ) {
        if ( ( pages.pages[i].flags & HiddenFlag ) == 0 ) {
            list[count++] = i;
        }
    }
    if ( count == 0 ) {
        list[count++] = 0;
    }
    return count;
}

bool FaceConfig::alwaysOnSlot( const Page &page, int slot )
{
    if ( slot < 0 || slot >= SlotCount || ( page.alwaysOn & ( 1 << slot ) ) == 0 ) {
        return false;
    }
    if ( slot < TextSlotCount ) {
        return page.items[slot] != Seconds;
    }
    return page.items[slot] != SecondCorner;
}

int FaceConfig::textWidth( const Page &page, int slot )
{
    // Measured on the panel with the 26 px font (16 px a character): 11 characters between the
    // gauges' ends at the edges; an inner slot keeps clear of a corner's icon or three letters
    // (13 characters), or reaches the gauges (20 characters).
    // The turned screen has 92 px more between the corners.
    const int extra = Screen::Width - 410;
    if ( slot == TopEdge || slot == BottomEdge ) {
        return 176 + extra;
    }
    if ( slot != TopInner && slot != BottomInner ) {
        return 0;
    }
    const int left = slot == TopInner ? TopLeft : BottomLeft;
    const int right = slot == TopInner ? TopRight : BottomRight;
    return page.items[left] != NoCorner || page.items[right] != NoCorner ? 208 + extra : 320 + extra;
}
