// Host test of main/FaceConfig.cpp. Build and run: sh tests/run_host_tests.sh

#include <cmath>
#include <cstdio>
#include <cstring>

#include "FaceConfig.h"
#include "FaceFit.h"
#include "SevenSegment.h"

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

int main( int argc, char **argv )
{
    FaceConfig::Pages pages = {};
    FaceConfig::defaults( pages );
    // The owner's choice of 2026-12-29 among all faces; the first eight of 2026-12-26 now stand in the groups.
    static const int defaultCount = 24;
    static const int firstCount = 8;
    static const int firstPages[firstCount] = { 0, 1, 12, 5, 15, 13, 19, 18 };
    check( "defaults: how many", pages.count == defaultCount );
    check( "defaults: valid", FaceConfig::valid( pages ) );
    int list[FaceConfig::MaxPages] = {};
    check( "defaults: all shown", FaceConfig::shown( pages, list ) == defaultCount );
    static const uint8_t layouts[firstCount] = { FaceConfig::FullArcs, FaceConfig::Large, FaceConfig::Large, FaceConfig::HalfArcs,
                                                           FaceConfig::Large,    FaceConfig::Large, FaceConfig::Large, FaceConfig::Large };
    static const uint8_t clocks[firstCount] = { FaceConfig::AnalogClock,  FaceConfig::AnalogClock,   FaceConfig::SunDayFace,
                                                          FaceConfig::DigitalClock, FaceConfig::HourglassFace, FaceConfig::SunStarFace,
                                                          FaceConfig::DivisionFace, FaceConfig::TowerFace };
    for ( int i = 0; i < firstCount; ++i ) {
        const FaceConfig::Page &page = pages.pages[firstPages[i]];
        check( "defaults: the page's clock", page.layout == layouts[i] && page.clock == clocks[i] );
        if ( i == 1 ) {
            check( "defaults: the plain dial as the other dials, the weekday on top and the date at the bottom",
                   page.items[FaceConfig::TopEdge] == FaceConfig::WeekdayText && page.items[FaceConfig::BottomEdge] == FaceConfig::ShortDate &&
                       page.items[FaceConfig::BottomRight] == FaceConfig::NoCorner );
            continue;
        }
        // Faces without digits of their own have the time on the top edge, the others the date.
        const bool noDigits = page.clock == FaceConfig::SunDayFace || page.clock == FaceConfig::HourglassFace ||
                              page.clock == FaceConfig::SunStarFace;
        check( "defaults: the top edge", page.items[FaceConfig::TopEdge] == ( noDigits ? FaceConfig::TimeText : FaceConfig::ShortDate ) &&
                                             FaceConfig::alwaysOnSlot( page, FaceConfig::TopEdge ) );
        check( "defaults: the emergency card on the bottom edge, the star clock's own time there",
               page.items[FaceConfig::BottomEdge] ==
                       ( page.clock == FaceConfig::SunStarFace ? FaceConfig::DialTime : FaceConfig::EmergencyText ) &&
                   FaceConfig::alwaysOnSlot( page, FaceConfig::BottomEdge ) );
        // Bottom right the Wi-Fi icon, never on the always-on face.
        check( "defaults: the Wi-Fi icon",
               page.items[FaceConfig::BottomRight] == FaceConfig::WifiIcon &&
                   !FaceConfig::alwaysOnSlot( page, FaceConfig::BottomRight ) );
    }
    const uint8_t arcFlags = FaceConfig::MilkyWayFlag | FaceConfig::PlanetsFlag;
    check( "defaults: the arcs with the Milky Way and the planets",
           ( pages.pages[0].flags & arcFlags ) == arcFlags && ( pages.pages[5].flags & arcFlags ) == arcFlags );
    check( "defaults: Latin numerals", pages.pages[1].marks == FaceConfig::LatinMarks );
    check( "defaults: the Earth in the Sun's day", pages.pages[12].digital == FaceConfig::EarthPicture );
    check( "defaults: today's corner gauges", pages.gauges[0] == FaceConfig::DayNightGauge &&
                                                  pages.gauges[1] == FaceConfig::BatteryGauge &&
                                                  pages.gauges[2] == FaceConfig::MoonPassGauge &&
                                                  pages.gauges[3] == FaceConfig::TimeoutGauge );

    // The small icons stand on one default page each, in corners that cost the clock nothing (2026-12-31).
    static const uint8_t onceIcons[] = { FaceConfig::AirIcon, FaceConfig::StationIcon, FaceConfig::ShowerIcon,
                                         FaceConfig::TideIcon, FaceConfig::TimeIcon };
    for ( int i = 0; i < static_cast<int>( sizeof( onceIcons ) ); ++i ) {
        int shown = 0;
        for ( int p = 0; p < pages.count; ++p ) {
            for ( int slot = FaceConfig::TopLeft; slot <= FaceConfig::BottomRight; ++slot ) {
                shown += pages.pages[p].items[slot] == onceIcons[i] && FaceConfig::alwaysOnSlot( pages.pages[p], slot );
            }
        }
        check( "defaults: the icon on one page, always-on too", shown == 1 );
    }

    // The clock's place and size by template: with an inner text, today's places.
    FaceConfig::Page normal = {};
    normal.items[FaceConfig::TopInner] = FaceConfig::ShortDate;
    normal.layout = FaceConfig::Large;
    const FaceConfig::ClockPlace large = FaceConfig::clockPlace( normal );
    check( "clock: large", large.centreY == 251 && large.digitHeight == 122 &&
                               large.analogRadius == static_cast<int>( FaceFit::freeRadius( normal, 205, 251 ) ) && large.analogRadius >= 140 &&
                               large.digitSet == FaceConfig::LargeDigits );
    normal.layout = FaceConfig::FullArcs;
    const FaceConfig::ClockPlace fullPlace = FaceConfig::clockPlace( normal );
    check( "clock: full arcs", fullPlace.centreY == 251 && fullPlace.digitHeight == 64 && fullPlace.analogRadius == 100 &&
                                   fullPlace.arcScale == 1 && fullPlace.arcY == 251 &&
                                   fullPlace.digitSet == FaceConfig::MediumDigits );
    normal.layout = FaceConfig::HalfArcs;
    const FaceConfig::ClockPlace halfPlace = FaceConfig::clockPlace( normal );
    check( "clock: half arcs", halfPlace.centreY == 310 && halfPlace.digitHeight == 64 && halfPlace.analogRadius == 70 &&
                                   halfPlace.arcScale == 1 && halfPlace.arcY == 232 &&
                                   halfPlace.digitSet == FaceConfig::MediumDigits );
    normal.layout = 9;
    check( "clock: unknown template as large", FaceConfig::clockPlace( normal ).centreY == 251 );

    // The wide layout: both inner text slots empty, the edges and the corners may be in use.
    FaceConfig::Page wide = {};
    wide.items[FaceConfig::TopEdge] = FaceConfig::TimeText;
    wide.items[FaceConfig::BottomEdge] = FaceConfig::EmergencyText;
    for ( int i = 0; i < 4; ++i ) {
        wide.items[FaceConfig::TopLeft + i] = FaceConfig::MoonIcon;
    }
    check( "wide: both inner slots empty", FaceConfig::wide( wide ) );
    FaceConfig::Page oneInner = wide;
    oneInner.items[FaceConfig::BottomInner] = FaceConfig::ShortDate;
    check( "wide: not with one inner slot in use", !FaceConfig::wide( oneInner ) );
    oneInner = wide;
    oneInner.items[FaceConfig::TopInner] = FaceConfig::ShortDate;
    check( "wide: not with the other inner slot in use", !FaceConfig::wide( oneInner ) );

    // Full arcs: everything grows, the Sun's dot (9 px) inside the free circle.
    wide.layout = FaceConfig::FullArcs;
    const FaceConfig::ClockPlace fullWide = FaceConfig::clockPlace( wide );
    check( "wide full arcs: grown", fullWide.arcScale > 1.1f && fullWide.arcY == 251 );
    check( "wide full arcs: the Sun inside the free circle",
           150 * fullWide.arcScale + 9 <= FaceFit::freeRadius( wide, 205, 251 ) + 0.01f );
    check( "wide full arcs: the dial grows with the arcs",
           fullWide.analogRadius == static_cast<int>( std::lround( 100 * fullWide.arcScale ) ) );
    check( "wide full arcs: wide digits", fullWide.digitSet == FaceConfig::WideDigits );
    // Inside the Moon's orbit, clear of its picture (25 px) by the margin, with every corner and
    // edge in use: the seven segments' box (JetBrains Mono Light 80 is narrower, 240 x 60).
    const float wideHalf = std::hypot( SevenSegment::timeWidth( static_cast<float>( fullWide.digitHeight ) ) / 2,
                                       fullWide.digitHeight / 2.0f );
    check( "wide full arcs: digits inside the Moon's orbit", wideHalf <= 122 * fullWide.arcScale - 13 - FaceFit::Margin );
    check( "wide full arcs: digits larger than the medium ones", fullWide.digitHeight > 64 );

    // Half arcs: the paths grow, the Large digits go below the horizon, clear of the corners.
    wide.layout = FaceConfig::HalfArcs;
    const FaceConfig::ClockPlace halfWide = FaceConfig::clockPlace( wide );
    check( "wide half arcs: grown", halfWide.arcScale > 1 && halfWide.arcY == 232 );
    check( "wide half arcs: large digits", halfWide.digitSet == FaceConfig::LargeDigits && halfWide.digitHeight == 122 );
    const float halfWidth = SevenSegment::timeWidth( 122 ) / 2;
    const float digitsTop = halfWide.centreY - 61.0f;
    const float digitsBottom = halfWide.centreY + 61.0f;
    check( "wide half arcs: digits below the horizon", digitsTop >= 232 + FaceFit::Margin );
    bool cornersClear = true;
    for ( int i = 2; i < 4; ++i ) {
        // The nearest point of the digits' box to the corner item.
        const float x = std::fmax( 205 - halfWidth, std::fmin( 205 + halfWidth, static_cast<float>( FaceConfig::CornerX[i] ) ) );
        const float y = std::fmax( digitsTop, std::fmin( digitsBottom, static_cast<float>( FaceConfig::CornerY[i] ) ) );
        const float d = std::hypot( x - FaceConfig::CornerX[i], y - FaceConfig::CornerY[i] );
        cornersClear = cornersClear && d >= FaceFit::CornerRadius + FaceFit::Margin - 0.01f;
    }
    check( "wide half arcs: digits clear of the bottom corners", cornersClear );
    FaceConfig::Page halfAnalog = wide;
    halfAnalog.clock = FaceConfig::AnalogClock;
    const FaceConfig::ClockPlace dial = FaceConfig::clockPlace( halfAnalog );
    check( "wide half arcs: analog dial below the horizon",
           dial.analogRadius > 70 && dial.centreY - dial.analogRadius >= 232 + FaceFit::Margin );

    // Large: the analog dial grows to the free circle, the digits stay.
    wide.layout = FaceConfig::Large;
    const FaceConfig::ClockPlace largeWide = FaceConfig::clockPlace( wide );
    check( "wide large: analog dial", largeWide.analogRadius >= 180 );
    printf( "Wide places: full arcs scale %.3f dial %d; half arcs scale %.3f digits y %d, dial y %d r %d; large dial %d\n",
            fullWide.arcScale, fullWide.analogRadius, halfWide.arcScale, halfWide.centreY, dial.centreY, dial.analogRadius,
            largeWide.analogRadius );
    // Two lines: HH above MM, 140 px digits, also with every slot in use; the analog clock as on
    // Large. JetBrains Mono Light 189 (140 px digits) takes 227 px for two, the seven segments less.
    FaceConfig::Page twoPage = wide;
    twoPage.layout = FaceConfig::TwoLines;
    twoPage.items[FaceConfig::TopInner] = FaceConfig::ShortDate;
    twoPage.items[FaceConfig::BottomInner] = FaceConfig::NextPrayer;
    const FaceConfig::ClockPlace two = FaceConfig::clockPlace( twoPage );
    check( "two lines: its digits", two.digitSet == FaceConfig::TwoLineDigits && two.digitHeight == 140 && two.centreY == 251 );
    const float twoHalfWidth = std::fmax( 227.0f, SevenSegment::lineWidth( 140 ) ) / 2;
    const float twoHalfHeight = ( 2 * 140 + FaceConfig::TwoLineGap ) / 2.0f;
    check( "two lines: fits with every slot in use", FaceFit::boxFits( twoPage, 205, 251, twoHalfWidth, twoHalfHeight ) );
    FaceConfig::Page twoAnalog = twoPage;
    twoAnalog.clock = FaceConfig::AnalogClock;
    check( "two lines: analog as on Large", FaceConfig::clockPlace( twoAnalog ).analogRadius ==
                                             static_cast<int>( FaceFit::freeRadius( twoAnalog, 205, 251 ) ) );
    check( "wide large: digits unchanged", largeWide.digitHeight == 122 && largeWide.digitSet == FaceConfig::LargeDigits );

    // Slot widths: the edges between the gauges' ends; an inner slot narrows when a corner of its
    // row is in use (the corners share its row).
    check( "width: top edge", FaceConfig::textWidth( pages.pages[15], FaceConfig::TopEdge ) == 176 );
    check( "width: bottom edge", FaceConfig::textWidth( pages.pages[15], FaceConfig::BottomEdge ) == 176 );
    FaceConfig::Page plain = {};
    check( "width: inner without corners", FaceConfig::textWidth( plain, FaceConfig::TopInner ) == 320 );
    plain.items[FaceConfig::TopRight] = FaceConfig::DayOfMonth;
    check( "width: inner beside a corner", FaceConfig::textWidth( plain, FaceConfig::TopInner ) == 208 );
    check( "width: other row unchanged", FaceConfig::textWidth( plain, FaceConfig::BottomInner ) == 320 );
    check( "width: not a text slot", FaceConfig::textWidth( plain, FaceConfig::TopLeft ) == 0 );

    // The corner gauges (global): today's four by default; encoded after the pages.
    const uint8_t todays[4] = { FaceConfig::DayNightGauge, FaceConfig::BatteryGauge, FaceConfig::MoonPassGauge,
                                FaceConfig::TimeoutGauge };
    check( "gauges: today's four", memcmp( pages.gauges, todays, 4 ) == 0 );
    {
        FaceConfig::Pages withGauges = pages;
        withGauges.gauges[0] = FaceConfig::DayCounterGauge;
        withGauges.gaugeParameters[0] = 2 | ( 1 << 2 );  // counter 3, yearly
        withGauges.gauges[3] = FaceConfig::HourGauge;
        withGauges.gaugeParameters[3] = 1;  // 12 hours
        char encoded[FaceConfig::EncodedSize];
        check( "gauges: encode", FaceConfig::encode( withGauges, encoded, sizeof( encoded ) ) > 0 &&
                                     strchr( encoded, '/' ) != nullptr );
        FaceConfig::Pages back = {};
        check( "gauges: decode", FaceConfig::decode( encoded, back ) &&
                                     memcmp( &back, &withGauges, sizeof( back ) ) == 0 );
        FaceConfig::Pages old = {};
        check( "gauges: an older string without them",
               FaceConfig::decode( "0,0,1,0,0,2,5,0,9,2,8,1,4,0,0,0,0,0,0,0,0,209,0,1,0,0,3,2,1,1,1,4,0,0", old ) &&
                   memcmp( old.gauges, todays, 4 ) == 0 );
        FaceConfig::Pages odd = {};
        check( "gauges: unknown items and parameters clamped",
               FaceConfig::decode( "0,0,1,0,0,2,5,0,9,2,8,1,4,0,0,0,0,0,0,0,0,209,0,1,0,0,3,2,1,1,1,4,0,0/99,16,2,3,7,200,0,9", odd ) &&
                   odd.gauges[0] == FaceConfig::NoGauge && odd.gauges[1] == FaceConfig::HourGauge &&
                   odd.gaugeParameters[1] == 0 && odd.gaugeParameters[2] == 0 && odd.gaugeParameters[3] == 0 );
        check( "gauges: a broken gauge part refused", !FaceConfig::decode( "0,0,1,0,0,2,5,0,9,2,8,1,4,0,0,0,0,0,0,0,0,209,0,1,0,0,3,2,1,1,1,4,0,0/1,2", odd ) );
    }

    char text[FaceConfig::EncodedSize];
    const int length = FaceConfig::encode( pages, text, sizeof( text ) );
    check( "encode: fits", length > 0 );
    check( "defaults: their text is encode()'s", strcmp( text, FaceConfig::defaultText() ) == 0 );
    for ( int i = 0; i < pages.count; ++i ) {
        for ( int j = i + 1; j < pages.count; ++j ) {
            check( "defaults: no page twice", memcmp( &pages.pages[i], &pages.pages[j], sizeof( FaceConfig::Page ) ) != 0 );
        }
    }
    FaceConfig::Pages decoded = {};
    check( "decode: encoded text", FaceConfig::decode( text, decoded ) );
    check( "decode: same pages", memcmp( &decoded, &pages, sizeof( pages ) ) == 0 );
    check( "encode: too small a buffer", FaceConfig::encode( pages, text, 8 ) == -1 );

    FaceConfig::Pages clamped = {};
    check( "decode: out of range", FaceConfig::decode( "0,0,9,0,0,1,2,3,4,5,6,7,8,0,0,0,0,0,0,0,0,255,0,1,0,0,3,2,1,1,1,4,0,0", clamped ) );
    check( "decode: one page", clamped.count == 1 );
    FaceConfig::Pages numerals = {};
    check( "decode: numerals of the first dial builds become the hour marks",
           FaceConfig::decode( "1,1,0,3,1,0,0,0,20,0,0,0,0,0,0,0,0,0,0,0,0,8,3,0,1,0,3,2,1,1,1,4,0,0", numerals ) &&
               numerals.pages[0].marks == FaceConfig::LatinMarks && numerals.pages[0].outerRing == FaceConfig::NoOuterRing );
    check( "decode: digital style clamped", clamped.pages[0].digital == 0 );
    check( "decode: text slot kept", clamped.pages[0].items[FaceConfig::TopEdge] == 1 );
    check( "decode: corner kept", clamped.pages[0].items[FaceConfig::TopLeft] == 5 );
    check( "decode: clamped pages valid", FaceConfig::valid( clamped ) );

    FaceConfig::Pages untouched = pages;
    check( "decode: garbage refused", !FaceConfig::decode( "garbage", untouched ) );
    check( "decode: empty refused", !FaceConfig::decode( "", untouched ) );
    check( "decode: truncated page refused", !FaceConfig::decode( "0,0,1,0,0,1,2,3", untouched ) );
    check( "decode: a page of 22 numbers refused",
           !FaceConfig::decode( "0,0,1,0,0,2,5,0,9,2,8,1,4,0,0,0,0,0,0,0,0,209", untouched ) );
    check( "decode: refused leaves no pages", untouched.count == 0 );

    FaceConfig::Pages hidden = pages;
    for ( int i = 0; i < hidden.count; ++i ) {
        hidden.pages[i].flags |= FaceConfig::HiddenFlag;
    }
    check( "shown: all hidden leaves one", FaceConfig::shown( hidden, list ) == 1 );
    check( "shown: the first", list[0] == 0 );
    hidden.pages[1].flags &= static_cast<uint8_t>( ~FaceConfig::HiddenFlag );
    check( "shown: one visible", FaceConfig::shown( hidden, list ) == 1 && list[0] == 1 );

    FaceConfig::Page slots = pages.pages[0];
    slots.items[FaceConfig::TopEdge] = FaceConfig::Seconds;
    slots.items[FaceConfig::TopInner] = FaceConfig::LongDate;
    slots.items[FaceConfig::TopRight] = FaceConfig::SecondCorner;
    slots.alwaysOn = 0xFF;
    check( "always-on: never the seconds", !FaceConfig::alwaysOnSlot( slots, FaceConfig::TopEdge ) );
    check( "always-on: never the second corner", !FaceConfig::alwaysOnSlot( slots, FaceConfig::TopRight ) );
    check( "always-on: a date when marked", FaceConfig::alwaysOnSlot( slots, FaceConfig::TopInner ) );
    slots.alwaysOn = 0;
    check( "always-on: not when unmarked", !FaceConfig::alwaysOnSlot( slots, FaceConfig::TopInner ) );

    // The analog dial's settings: every value kept through the text, all pages with the longest
    // numbers fit the buffers, and a value out of range becomes the part's first or default one.
    FaceConfig::Pages dials = pages;
    dials.count = FaceConfig::MaxPages;
    for ( int i = 0; i < dials.count; ++i ) {
        FaceConfig::Page &page = dials.pages[i];
        page = pages.pages[0];
        page.layout = FaceConfig::Large;
        page.clock = FaceConfig::ClockTypeCount - 1;
        page.outerRing = FaceConfig::OuterRingCount - 1;
        for ( int slot = 0; slot < FaceConfig::SlotCount; ++slot ) {
            page.items[slot] = slot < FaceConfig::TextSlotCount ? FaceConfig::TextItemCount - 1 : FaceConfig::CornerItemCount - 1;
        }
        page.hands = FaceConfig::HandsCount - 1;
        page.ring = FaceConfig::RingCount - 1;
        page.marks = FaceConfig::MarksCount - 1;
        page.positions = FaceConfig::PositionsCount - 1;
        page.flags = 0xFF;
        page.alwaysOn = 0xFF;
        for ( int part = 0; part < FaceConfig::ColourPartCount; ++part ) {
            page.colours[part] = FaceConfig::PaletteCount - 1;
        }
    }
    {
        FaceConfig::Pages none = pages;
        none.count = 1;
        none.pages[0].digital = FaceConfig::NoDigits;
        none.pages[0].clock = FaceConfig::DigitalClock;
        check( "digits: a digital clock always has them", !FaceConfig::valid( none ) );
        FaceConfig::Pages sun = none;
        FaceConfig::clamp( none );
        check( "digits: none becomes the first style", none.pages[0].digital == FaceConfig::MonoDigits );
        sun.pages[0].clock = FaceConfig::SunDayFace;
        FaceConfig::clamp( sun );
        check( "digits: the Sun's day may go without", sun.pages[0].digital == FaceConfig::NoDigits && FaceConfig::valid( sun ) );
        sun.pages[0].digital = FaceConfig::EarthPicture;
        check( "digits: the Earth in their place", FaceConfig::valid( sun ) && !FaceConfig::digits( sun.pages[0] ) );
    }
    check( "dial: the largest values are valid", FaceConfig::valid( dials ) );
    {
        char encoded[FaceConfig::EncodedSize];
        FaceConfig::Pages back = {};
        check( "dial: encode and decode", FaceConfig::encode( dials, encoded, sizeof( encoded ) ) > 0 &&
                                              FaceConfig::decode( encoded, back ) && memcmp( &back, &dials, sizeof( back ) ) == 0 );
    }
    uint8_t FaceConfig::Page::*const settings[5] = { &FaceConfig::Page::hands, &FaceConfig::Page::ring, &FaceConfig::Page::marks,
                                                     &FaceConfig::Page::outerRing, &FaceConfig::Page::positions };
    for ( int i = 0; i < 5; ++i ) {
        FaceConfig::Pages wrong = dials;
        wrong.pages[0].*settings[i] = 200;
        check( "dial: a setting out of range is not valid", !FaceConfig::valid( wrong ) );
        FaceConfig::clamp( wrong );
        check( "dial: a setting out of range clamped", wrong.pages[0].*settings[i] == 0 && FaceConfig::valid( wrong ) );
    }
    const uint8_t wrongColours[4][3] = {
        // part, value, after clamp()
        { FaceConfig::HourColour, FaceConfig::NoColour, FaceConfig::White },  // it would be invisible
        { FaceConfig::SecondColour, 200, FaceConfig::Amber },
        { FaceConfig::PageBackground, FaceConfig::Grey, FaceConfig::NoColour },  // a grey area shimmers
        { FaceConfig::DialBackground, FaceConfig::LightGrey, FaceConfig::NoColour },
    };
    for ( int i = 0; i < 4; ++i ) {
        FaceConfig::Pages wrong = dials;
        wrong.pages[0].colours[wrongColours[i][0]] = wrongColours[i][1];
        check( "dial: a wrong colour is not valid", !FaceConfig::valid( wrong ) );
        FaceConfig::clamp( wrong );
        check( "dial: a wrong colour clamped", wrong.pages[0].colours[wrongColours[i][0]] == wrongColours[i][2] );
    }
    FaceConfig::Pages blue = dials;
    blue.pages[0].colours[FaceConfig::PageBackground] = FaceConfig::Blue;
    FaceConfig::clamp( blue );
    check( "dial: a coloured background kept", blue.pages[0].colours[FaceConfig::PageBackground] == FaceConfig::Blue );
    check( "palette", FaceConfig::rgb( FaceConfig::White ) == 0xFFFFFF && FaceConfig::rgb( FaceConfig::NoColour ) == 0 &&
                          FaceConfig::rgb( FaceConfig::Grey ) == 0x707070 && FaceConfig::rgb( 200 ) == 0 && FaceConfig::rgb( -1 ) == 0 );

    // The Moon's orbit as the hour and minute scale: Full arcs around an analog clock without any
    // scale of its own.
    FaceConfig::Page scale = pages.pages[0];
    scale.marks = FaceConfig::NoMarks;
    check( "orbit scale: without marks", FaceConfig::moonOrbitScale( scale ) );
    for ( int i = 1; i < 3; ++i ) {
        FaceConfig::Page marked = scale;
        marked.*settings[i] = 1;
        check( "orbit scale: not with a ring or marks", !FaceConfig::moonOrbitScale( marked ) );
    }
    FaceConfig::Page other = scale;
    other.clock = FaceConfig::DigitalClock;
    check( "orbit scale: not with a digital clock", !FaceConfig::moonOrbitScale( other ) );
    other = scale;
    other.layout = FaceConfig::Large;
    check( "orbit scale: only on Full arcs", !FaceConfig::moonOrbitScale( other ) );

    FaceConfig::Pages bad = pages;
    bad.count = 0;
    check( "valid: no pages", !FaceConfig::valid( bad ) );
    bad = pages;
    bad.pages[0].items[FaceConfig::TopLeft] = 200;
    check( "valid: corner out of range", !FaceConfig::valid( bad ) );
    FaceConfig::Pages twoLines = pages;
    twoLines.pages[0].layout = FaceConfig::TwoLines;
    check( "valid: the Two lines template", FaceConfig::valid( twoLines ) );
    twoLines.pages[0].layout = FaceConfig::TwoLines + 1;
    check( "valid: no template after Two lines", !FaceConfig::valid( twoLines ) );
    FaceConfig::clamp( bad );
    check( "clamp: corner to none", bad.pages[0].items[FaceConfig::TopLeft] == FaceConfig::NoCorner );

    // The alarm corner icons: the alarm days take the alarm (0-3) as their parameter.
    FaceConfig::Pages alarmPages = pages;
    alarmPages.pages[2].items[FaceConfig::TopLeft] = FaceConfig::AlarmDays;
    alarmPages.pages[2].parameters[FaceConfig::TopLeft] = 3;
    alarmPages.pages[2].items[FaceConfig::TopRight] = FaceConfig::TimeIcon;
    alarmPages.pages[2].items[FaceConfig::BottomLeft] = FaceConfig::TimerGlass;
    check( "alarm icons valid", FaceConfig::valid( alarmPages ) );
    // The alarm days and the hourglass of their own, saved before the merges, are the time icon
    // and keep their numbers.
    check( "time icon: three numbers", FaceConfig::isTimeIcon( 13 ) && FaceConfig::isTimeIcon( 14 ) &&
                                           FaceConfig::isTimeIcon( 15 ) && !FaceConfig::isTimeIcon( FaceConfig::TimeCorner ) );
    char saved[FaceConfig::EncodedSize] = {};
    FaceConfig::encode( alarmPages, saved, sizeof( saved ) );
    FaceConfig::Pages reread = {};
    check( "time icon: decode keeps the old number", FaceConfig::decode( saved, reread ) &&
                                                          reread.pages[2].items[FaceConfig::BottomLeft] == FaceConfig::TimerGlass );
    alarmPages.pages[2].parameters[FaceConfig::TopLeft] = 4;
    check( "alarm days: alarm 5 invalid", !FaceConfig::valid( alarmPages ) );

    // The portal preview's fake watch (argv[1]: tools/portal_preview.py) sends the defaults as
    // the watch encodes them, so that the published portal pictures show the watch's boxes.
    if ( argc > 1 ) {
        char encoded[FaceConfig::EncodedSize] = {};
        FaceConfig::Pages defaults = {};
        FaceConfig::defaults( defaults );
        FaceConfig::encode( defaults, encoded, sizeof( encoded ) );
        char wanted[FaceConfig::EncodedSize + 32] = {};
        snprintf( wanted, sizeof( wanted ), "'faceDefaults': '%s'", encoded );
        static char preview[65536] = {};
        FILE *file = fopen( argv[1], "r" );
        const size_t length = file != nullptr ? fread( preview, 1, sizeof( preview ) - 1, file ) : 0;
        if ( file != nullptr ) {
            fclose( file );
        }
        preview[length] = 0;
        check( "portal preview: faceDefaults as encode() writes them", strstr( preview, wanted ) != nullptr );
    }

    printf( "Face config: %d checks, %d failures\n", s_checks, s_failures );
    return s_failures == 0 ? 0 : 1;
}
