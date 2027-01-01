#include "AlwaysOn.h"
#include "StarSymbol.h"
#include "Weather.h"
#include "WeatherSymbol.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/time.h>

#include "AlarmIcons.h"
#include "Constellations.h"
#include "CornerTable.h"
#include "Earth.h"
#include "MilkyWay.h"
#include "Dates.h"
#include "FaceText.h"
#include "KpSymbol.h"
#include "Language.h"
#include "Panel.h"
#include "Planets.h"
#include "TimeFaces.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

static const char *const TAG = "alwaysOn";

#if CONFIG_WATCH_AOD_IDLE_MODE
static const bool s_idleMode = true;
#else
static const bool s_idleMode = false;
#endif

// AlwaysOn::Colour in RGB565 with the bytes swapped, as the panel takes them (Panel::buffer()).
// Idle mode shows each channel on or off, so only full colours are used.
static const uint16_t s_colours[8] = { 0xFFFF, 0xE0FF, 0x00F8, 0xE007, 0x1F00, 0xFFFF, 0xFF07, 0x1FF8 };
// The red night mode (NightRed): idle mode has only full colours, so every lit pixel is full red.
static const uint16_t s_red = 0x00F8;
// Whether the face being drawn is red, and whether the one on the panel is (a change redraws the
// corners too).
static bool s_drawRed = false;
RTC_DATA_ATTR static bool s_drawnRed;

static uint16_t colourOf( int colour )
{
    return s_drawRed ? s_red : s_colours[colour];
}

static const int s_moonRadius = 18;  // the corner moon, as large as the active face's
static const int s_moonSize = 2 * s_moonRadius + 1;
// The weekday icon's notches: chords of the active face's ring (radius 20, 4 px wide), with
// wider gaps than its 8 degrees, which the lines' square ends would close.
static const float s_notchRadius = 18;
static const float s_notchGap = 18;  // degrees between two notches
// Burn-in: the face moves within +-s_shift pixels, one step per minute; its box keeps that far
// from the screen's edges.
static const int s_shift = 8;
// The arc templates, as on the active face (FacePage.cpp).
static const int s_orbitY = FaceConfig::ClockY;
static const float s_orbitRadius[2] = { 150, 122 };  // the Sun, the Moon
static const int s_horizonY = FaceConfig::HorizonY;
static const float s_pathRadius[2] = { 150, 105 };
static const float s_planetOrbitRadius = 136;  // the planets, between the Sun and the Moon
static const float s_planetPathRadius = 127;
static const int s_bandClip = 160;
static const int s_bandWidth = 16;
static const int s_skyMoonRadius = 10;

// The face of the last layout() (too large for the main task's stack).
static AlwaysOn::Face s_face;

// Kept in RTC memory: cleared on power-on and reset.
RTC_DATA_ATTR static bool s_active;
RTC_DATA_ATTR static bool s_screenCleared;
RTC_DATA_ATTR static int s_failedMinutes;
RTC_DATA_ATTR static int s_minutes;
RTC_DATA_ATTR static int s_lastMinute;  // minute of the day counted last in s_minutes
RTC_DATA_ATTR static bool s_panelAsleep;
RTC_DATA_ATTR static AlwaysOn::Look s_look;
// The rectangle drawn last, cleared with the next drawing.
RTC_DATA_ATTR static int s_drawnX;
RTC_DATA_ATTR static int s_drawnY;
RTC_DATA_ATTR static int s_drawnWidth;
RTC_DATA_ATTR static int s_drawnHeight;
// The corner gauges drawn last: start and end in pixels along the gauge, kind (-1 before the
// first drawing) and charging.
RTC_DATA_ATTR static int s_drawnGauges[Corners::CornerCount][4];

// Corner gauges (Corners::AlwaysOnWidth): a corner is redrawn as an even-sized box when its gauge
// changed by a pixel (the quarter circle is about 184 px long).
static const int s_gaugePixels = 184;
static const int s_cornerBox = 122;

static const uint64_t s_retryUs = 60ULL * 1000 * 1000;
// A lasting RTC fault ends the face, so that it cannot keep the watch out of off mode.
static const int s_maxFailedMinutes = 30;

static uint8_t s_moonBits[( s_moonSize * s_moonSize + 7 ) / 8];
static AodGlyph s_moon;
static const int s_starSize = 2 * StarSymbol::CornerRadius + 1;
static uint8_t s_starBits[( s_starSize * s_starSize + 7 ) / 8];
static AodGlyph s_star;
static uint8_t s_skyMoonBits[( ( 2 * s_skyMoonRadius + 1 ) * ( 2 * s_skyMoonRadius + 1 ) + 7 ) / 8];
static AodGlyph s_skyMoon;

// The alarm corner icons as bitmaps (AlarmIcons), one buffer each; the hourglass's sand only
// while a timer runs (its own buffer).
static uint8_t s_iconBits[AlarmIcons::IconCount + 1][( 28 * 28 + 7 ) / 8];
static AodGlyph s_iconGlyphs[AlarmIcons::IconCount + 1];

static const AodGlyph *iconGlyph( AlarmIcons::Icon icon, bool sand )
{
    const int index = sand ? AlarmIcons::IconCount : icon;
    const int width = AlarmIcons::width( icon );
    const int height = AlarmIcons::height( icon );
    uint8_t *bits = s_iconBits[index];
    memset( bits, 0, sizeof( s_iconBits[index] ) );
    for ( int y = 0; y < height; ++y ) {
        for ( int x = 0; x < width; ++x ) {
            const AlarmIcons::Pixel p = AlarmIcons::pixel( icon, x, y );
            if ( p == AlarmIcons::Lit || ( p == AlarmIcons::Sand && sand ) ) {
                const int bit = y * width + x;
                bits[bit / 8] |= static_cast<uint8_t>( 0x80 >> ( bit % 8 ) );
            }
        }
    }
    s_iconGlyphs[index] = { static_cast<int16_t>( width ), static_cast<int16_t>( height ), bits };
    return &s_iconGlyphs[index];
}

static void addSprite( AlwaysOn::Face &face, int x, int y, const AodGlyph *glyph, AlwaysOn::Colour colour )
{
    if ( face.count < AlwaysOn::MaxSprites && glyph->width > 0 ) {
        face.sprites[face.count++] = { static_cast<int16_t>( x ), static_cast<int16_t>( y ), glyph, colour };
    }
}

static void addShape( AlwaysOn::Face &face, AlwaysOn::ShapeKind kind, AlwaysOn::Colour colour, int x0, int y0,
                      int radius = 0, int width = 0, int x1 = 0, int y1 = 0 )
{
    if ( face.shapeCount < AlwaysOn::MaxShapes ) {
        face.shapes[face.shapeCount++] = { static_cast<uint8_t>( kind ), static_cast<uint8_t>( colour ),
                                           static_cast<uint8_t>( radius ), static_cast<uint8_t>( width ),
                                           static_cast<int16_t>( x0 ), static_cast<int16_t>( y0 ),
                                           static_cast<int16_t>( x1 ), static_cast<int16_t>( y1 ) };
    }
}

// The lit part of the Moon and its rim, from the illuminated fraction: the terminator is half an
// ellipse, on the right while the Moon waxes (as seen from the northern hemisphere). Into `bits`
// (room for a side of 2 radius + 1) and `glyph`.
static const AodGlyph *moonGlyph( int radius, int percent, bool waxing, uint8_t *bits, AodGlyph &glyph )
{
    const int size = 2 * radius + 1;
    memset( bits, 0, ( size * size + 7 ) / 8 );
    const double lit = percent / 100.0;
    for ( int y = 0; y < size; ++y ) {
        const double dy = y - radius;
        const double half = std::sqrt( std::fmax( 0.0, radius * radius - dy * dy ) );
        const double terminator = half * ( 1 - 2 * lit );
        for ( int x = 0; x < size; ++x ) {
            const double dx = x - radius;
            const double distance = std::sqrt( dx * dx + dy * dy );
            if ( distance > radius + 0.5 ) {
                continue;
            }
            const bool rim = distance > radius - 1.5;
            const bool litSide = waxing ? dx >= terminator : -dx >= terminator;
            if ( rim || litSide ) {
                const int bit = y * size + x;
                bits[bit / 8] |= static_cast<uint8_t>( 0x80 >> ( bit % 8 ) );
            }
        }
    }
    glyph = { static_cast<int16_t>( size ), static_cast<int16_t>( size ), bits };
    return &glyph;
}

// The small glyph of a code point; null when there is none.
static const AodGlyph *smallGlyph( uint32_t code )
{
    for ( int i = 0; i < AOD_SMALL_COUNT; ++i ) {
        if ( aodSmallCodes[i] == code ) {
            return &aodSmall[i];
        }
    }
    return nullptr;
}

static bool dateValid( const Rtc::DateTime &time )
{
    return time.month >= 1 && time.month <= 12 && time.day >= 1 && time.day <= 31;
}

// The code point at `text[*index]` (UTF-8, up to three bytes: the Turkish letters), moving the
// index past it.
static uint32_t nextCodePoint( const char *text, int *index )
{
    const uint8_t first = static_cast<uint8_t>( text[( *index )++] );
    if ( first < 0x80 ) {
        return first;
    }
    const int extra = first >= 0xE0 ? 2 : 1;
    uint32_t code = first & ( extra == 2 ? 0x0F : 0x1F );
    for ( int i = 0; i < extra && text[*index] != '\0'; ++i ) {
        code = ( code << 6 ) | ( static_cast<uint8_t>( text[( *index )++] ) & 0x3F );
    }
    return code;
}

// `text` in the small glyphs, centred on (centreX, centreY).
static void addSmallText( AlwaysOn::Face &face, const char *text, int centreX, int centreY, AlwaysOn::Colour colour )
{
    int letters = 0;
    for ( int i = 0; text[i] != '\0'; ) {
        nextCodePoint( text, &i );
        ++letters;
    }
    int x = centreX - letters * aodSmallAdvance / 2;
    const int y = centreY - aodSmallHeight / 2;
    for ( int i = 0; text[i] != '\0'; ) {
        const AodGlyph *glyph = smallGlyph( nextCodePoint( text, &i ) );
        if ( glyph != nullptr ) {
            addSprite( face, x, y, glyph, colour );
        }
        x += aodSmallAdvance;
    }
}

// HH:MM of the page's digit style, centred on the template's clock line `centreY`; "--:--" when
// the clock was never set.
static void addClock( AlwaysOn::Face &face, const AodStyle &style, int centreY, const Rtc::DateTime &time, bool timeSet )
{
    // Even, so that the dots of the seven segments fall on the same grid in every minute.
    const int left = ( FaceConfig::CentreX - style.width / 2 ) & ~1;
    const int top = ( centreY - style.height / 2 ) & ~1;
    int digits[4] = { time.hour / 10, time.hour % 10, time.minute / 10, time.minute % 10 };
    const int places[4] = { 0, 1, 3, 4 };
    for ( int i = 0; i < 4; ++i ) {
        if ( !timeSet ) {
            digits[i] = AOD_DASH;
        }
        addSprite( face, left + style.x[places[i]], top + style.y[places[i]], &style.digits[digits[i]],
                   AlwaysOn::White );
    }
    addSprite( face, left + style.x[2], top + style.y[2], &style.colon, AlwaysOn::White );
}

// The cycle icon, always neutral here (the page's lock is never open in always-on): the passed
// days as short white strokes around the ring, the day's number inside.
static void addCycleIcon( AlwaysOn::Face &face, const FaceTable &table, int today, int cx, int cy )
{
    if ( table.cycleStart <= 0 ) {
        return;
    }
    const int length = table.cycleLength > 0 ? table.cycleLength : 28;
    const int day = today - table.cycleStart + 1;
    const float step = 360.0f / length;
    // As the active face's icon: a smaller gap for long cycles.
    const float gap = step >= 8 ? 2 : step / 4;
    for ( int d = 1; d <= day && d <= length; ++d ) {
        const float a0 = ( 270 + ( d - 1 ) * step + gap ) * static_cast<float>( M_PI ) / 180.0f;
        const float a1 = ( 270 + d * step - gap ) * static_cast<float>( M_PI ) / 180.0f;
        addShape( face, AlwaysOn::LineShape, AlwaysOn::White, static_cast<int>( lroundf( cx + 20 * cosf( a0 ) ) ),
                  static_cast<int>( lroundf( cy + 20 * sinf( a0 ) ) ), 0, 2,
                  static_cast<int>( lroundf( cx + 20 * cosf( a1 ) ) ), static_cast<int>( lroundf( cy + 20 * sinf( a1 ) ) ) );
    }
    char number[12];
    snprintf( number, sizeof( number ), "%d", day );
    addSmallText( face, number, cx, cy, AlwaysOn::White );
}

// The tide's wave (Tide::waveHeight) in its round window, as on the active face: the ring and the
// surface line inside it, white (the always-on face's shapes are 1-bit lines).
static void addTideIcon( AlwaysOn::Face &face, const Tide::State &tide, int cx, int cy )
{
    if ( !tide.valid ) {
        return;
    }
    const int radius = 20;
    const int inner = radius - 3;
    addShape( face, AlwaysOn::RingShape, AlwaysOn::White, cx, cy, radius, 2 );
    const int steps = 10;
    int lastX = 0;
    int lastY = 0;
    bool lastInside = false;
    for ( int i = 0; i <= steps; ++i ) {
        const float x = static_cast<float>( i ) / steps;
        const int dx = static_cast<int>( lroundf( ( x - 0.5f ) * 2 * inner ) );
        const int px = cx + dx;
        const int py = cy - inner + static_cast<int>( lroundf( 2 * inner * ( 1.0f - Tide::waveHeight( tide.level, x ) ) ) );
        const int half = static_cast<int>( sqrtf( static_cast<float>( inner * inner - dx * dx ) ) );
        const bool inside = py >= cy - half;
        if ( inside && lastInside ) {
            addShape( face, AlwaysOn::LineShape, AlwaysOn::White, lastX, lastY, 0, 2, px, py );
        }
        lastX = px;
        lastY = py;
        lastInside = inside;
    }
}

// The parts of a symbol around (cx, cy), in the idle mode's colours or all in one.
static void addParts( AlwaysOn::Face &face, const WeatherSymbol::Part *parts, int count, int cx, int cy, int colour = -1 )
{
    // By WeatherSymbol::Colour.
    static const AlwaysOn::Colour s_colourOf[] = { AlwaysOn::Yellow, AlwaysOn::White, AlwaysOn::White, AlwaysOn::White,
                                                   AlwaysOn::Cyan,   AlwaysOn::White, AlwaysOn::Yellow, AlwaysOn::Black };
    for ( int i = 0; i < count; ++i ) {
        const WeatherSymbol::Part &p = parts[i];
        const AlwaysOn::ShapeKind kind = p.shape == WeatherSymbol::Disc ? AlwaysOn::DiscShape
                                         : p.shape == WeatherSymbol::Box ? AlwaysOn::BoxShape : AlwaysOn::LineShape;
        const int size = static_cast<int>( lroundf( p.size ) );
        addShape( face, kind, colour < 0 ? s_colourOf[p.colour] : static_cast<AlwaysOn::Colour>( colour ),
                  cx + static_cast<int>( lroundf( p.x0 ) ), cy + static_cast<int>( lroundf( p.y0 ) ),
                  p.shape == WeatherSymbol::Disc ? size : 0, p.shape == WeatherSymbol::Line ? size : 0,
                  cx + static_cast<int>( lroundf( p.x1 ) ), cy + static_cast<int>( lroundf( p.y1 ) ) );
    }
}

// The weather icon as on the active face: this hour's symbol in the idle mode's colours, the temperature under it.
static void addWeatherIcon( AlwaysOn::Face &face, const Weather *weather, int64_t now, int cx, int cy )
{
    const int index = weather != nullptr ? weather->hourAt( now ) : -1;
    if ( index < 0 ) {
        return;
    }
    const Weather::Hour &hour = weather->hours[index];
    WeatherSymbol::Part parts[WeatherSymbol::MaxParts];
    const int count = WeatherSymbol::parts( hour.kind, hour.night, WeatherSymbol::CornerSize, parts );
    const int y = cy + WeatherSymbol::CornerSymbolY;
    addParts( face, parts, count, cx, y );
    char text[8];
    snprintf( text, sizeof( text ), "%d°", Weather::wholeDegrees( hour.temperature ) );
    addSmallText( face, text, cx, cy + WeatherSymbol::CornerTextY, AlwaysOn::White );
}

// The observing star as on the active face: yellow, full or its left half; only a white outline on a bad night.
static void addTonightIcon( AlwaysOn::Face &face, Tonight::Verdict verdict, int cx, int cy )
{
    if ( verdict == Tonight::NoVerdict ) {
        return;
    }
    const AlwaysOn::Colour colour = verdict == Tonight::Unsuitable ? AlwaysOn::White : AlwaysOn::Yellow;
    const int radius = StarSymbol::CornerRadius;
    if ( verdict != Tonight::Unsuitable ) {
        memset( s_starBits, 0, sizeof( s_starBits ) );
        for ( int y = 0; y < s_starSize; ++y ) {
            float from[2];
            float to[2];
            const int count = StarSymbol::row( radius, static_cast<float>( y - radius ), verdict == Tonight::Partly, from, to );
            for ( int i = 0; i < count; ++i ) {
                for ( int x = static_cast<int>( lroundf( from[i] ) ); x <= static_cast<int>( lroundf( to[i] ) ); ++x ) {
                    const int bit = y * s_starSize + x + radius;
                    s_starBits[bit / 8] |= static_cast<uint8_t>( 0x80 >> ( bit % 8 ) );
                }
            }
        }
        s_star = { static_cast<int16_t>( s_starSize ), static_cast<int16_t>( s_starSize ), s_starBits };
        addSprite( face, cx - radius, cy - radius, &s_star, colour );
    }
    float px[StarSymbol::PointCount];
    float py[StarSymbol::PointCount];
    StarSymbol::points( radius, px, py );
    for ( int i = 0; i < StarSymbol::PointCount; ++i ) {
        const int next = ( i + 1 ) % StarSymbol::PointCount;
        addShape( face, AlwaysOn::LineShape, colour, cx + static_cast<int>( lroundf( px[i] ) ), cy + static_cast<int>( lroundf( py[i] ) ), 0, 2,
                  cx + static_cast<int>( lroundf( px[next] ) ), cy + static_cast<int>( lroundf( py[next] ) ) );
    }
}

static int kpOf( const AlwaysOn::Look &look, int64_t now )
{
    return look.news.magnetic != nullptr ? look.news.magnetic->kpAt( now ) : static_cast<int>( SpaceWeather::Unknown );
}

static void addLargeText( AlwaysOn::Face &face, const char *text, const AodText &set, int x, int y, AlwaysOn::Colour colour );

// The air quality, the next station pass or the next meteor shower, as on the active face.
static void addCornerNote( AlwaysOn::Face &face, int item, const AlwaysOn::Look &look, int64_t now, int offsetMinutes, int cx, int cy )
{
    CornerNews::Note note = {};
    if ( !CornerNews::note( item, look.news, look.table, now, offsetMinutes, note ) ) {
        return;
    }
    // -1: the symbol's own colours.
    const int colour = note.band >= 0 ? AlwaysOn::gaugeColour( static_cast<Corners::Kind>( Corners::AirGood + note.band ) ) : -1;
    WeatherSymbol::Part parts[WeatherSymbol::MaxParts];
    addParts( face, parts, CornerNews::symbol( item, note.lit, parts ), cx, cy, colour );
    if ( note.band >= 0 ) {
        addSmallText( face, note.text, cx, cy + CornerNews::AirTextY, colour >= 0 ? static_cast<AlwaysOn::Colour>( colour ) : AlwaysOn::White );
    } else {
        addLargeText( face, note.text, aodTexts[AOD_TEXT_NOTE], cx, cy + CornerNews::TextY, AlwaysOn::White );
    }
}

// The Kp icon as on the active face; there is no orange here, the number tells a storm from an active field.
static void addKpIcon( AlwaysOn::Face &face, int kp, int cx, int cy )
{
    if ( kp == SpaceWeather::Unknown ) {
        return;
    }
    static const AlwaysOn::Colour s_colours[] = { AlwaysOn::Green, AlwaysOn::Yellow, AlwaysOn::Yellow, AlwaysOn::Red };
    const AlwaysOn::Colour colour = s_colours[SpaceWeather::levelOf( kp )];
    for ( int i = 0; i < KpSymbol::ArcCount; ++i ) {
        float x[KpSymbol::PointCount];
        float y[KpSymbol::PointCount];
        KpSymbol::cornerArc( i, x, y );
        for ( int k = 1; k < KpSymbol::PointCount; ++k ) {
            addShape( face, AlwaysOn::LineShape, colour, cx + static_cast<int>( lroundf( x[k - 1] ) ), cy + static_cast<int>( lroundf( y[k - 1] ) ), 0, 2,
                      cx + static_cast<int>( lroundf( x[k] ) ), cy + static_cast<int>( lroundf( y[k] ) ) );
        }
    }
    char text[4];
    snprintf( text, sizeof( text ), "%d", kp % 10 );
    addSmallText( face, text, cx, cy, colour );
}

// A sign of the tray (Tray); no orange here, as for Kp.
static void addSign( AlwaysOn::Face &face, Tray::Sign sign, int index, int count, int letters )
{
    static const AlwaysOn::Colour s_colours[Tray::SignCount] = { AlwaysOn::Yellow, AlwaysOn::Yellow, AlwaysOn::Yellow, AlwaysOn::Cyan, AlwaysOn::Red };
    int cx = 0;
    int cy = 0;
    Tray::place( index, count, letters, cx, cy );
    int8_t x[Tray::MaxPoints];
    int8_t y[Tray::MaxPoints];
    int points = 0;
    for ( int line = 0; ( points = Tray::points( sign, line, x, y ) ) > 0; ++line ) {
        for ( int k = 1; k < points; ++k ) {
            addShape( face, AlwaysOn::LineShape, s_colours[sign], cx + x[k - 1], cy + y[k - 1], 0, 2, cx + x[k], cy + y[k] );
        }
    }
}

// The weekday icon: the lit notches (the first n on the n-th day of the week, Monday one) as
// chords of the ring, and the day's first letter.
static void addWeekday( AlwaysOn::Face &face, int cx, int cy, int weekday )
{
    const float step = 360.0f / 7;
    for ( int i = 0; i <= weekday; ++i ) {
        // Clockwise from 12 o'clock.
        const float a0 = ( 270 + i * step + s_notchGap / 2 ) * static_cast<float>( M_PI ) / 180.0f;
        const float a1 = ( 270 + ( i + 1 ) * step - s_notchGap / 2 ) * static_cast<float>( M_PI ) / 180.0f;
        addShape( face, AlwaysOn::LineShape, AlwaysOn::White, static_cast<int>( lroundf( cx + s_notchRadius * cosf( a0 ) ) ),
                  static_cast<int>( lroundf( cy + s_notchRadius * sinf( a0 ) ) ), 0, 3,
                  static_cast<int>( lroundf( cx + s_notchRadius * cosf( a1 ) ) ),
                  static_cast<int>( lroundf( cy + s_notchRadius * sinf( a1 ) ) ) );
    }
    const char *name = Language::shortDay( weekday );
    char letter[8];
    snprintf( letter, sizeof( letter ), "%.*s", FaceText::fit( name, 1, 1 ), name );
    addSmallText( face, letter, cx, cy, AlwaysOn::White );
}

// The time icon in idle-mode yellow while lit, grey (every second pixel) while dim: the hourglass
// with its sand while a timer runs; else while an alarm is on the small bell inside the lit
// notches of the next due alarm's days (only those, as the weekday ring); else the bell.
static void addTimeIcon( AlwaysOn::Face &face, const FaceText::AlarmIconState &alarms, int cx, int cy )
{
    AlarmIcons::Icon icon = AlarmIcons::Bell;
    bool lit = alarms.anyOn;
    bool sand = false;
    if ( alarms.timerRunning ) {
        icon = AlarmIcons::Hourglass;
        lit = true;
        sand = true;
    } else if ( alarms.anyOn && alarms.next >= 0 && alarms.next < 4 ) {
        icon = AlarmIcons::SmallBell;
        const float step = 360.0f / 7;
        for ( int i = 0; i < 7; ++i ) {
            if ( ( alarms.days[alarms.next] & ( 1 << i ) ) == 0 ) {
                continue;
            }
            const float a0 = ( 270 + i * step + s_notchGap / 2 ) * static_cast<float>( M_PI ) / 180.0f;
            const float a1 = ( 270 + ( i + 1 ) * step - s_notchGap / 2 ) * static_cast<float>( M_PI ) / 180.0f;
            addShape( face, AlwaysOn::LineShape, AlwaysOn::Yellow, static_cast<int>( lroundf( cx + s_notchRadius * cosf( a0 ) ) ),
                      static_cast<int>( lroundf( cy + s_notchRadius * sinf( a0 ) ) ), 0, 3,
                      static_cast<int>( lroundf( cx + s_notchRadius * cosf( a1 ) ) ),
                      static_cast<int>( lroundf( cy + s_notchRadius * sinf( a1 ) ) ) );
        }
    }
    addSprite( face, cx - AlarmIcons::width( icon ) / 2, cy - AlarmIcons::height( icon ) / 2, iconGlyph( icon, sand ),
               lit ? AlwaysOn::Yellow : AlwaysOn::Grey );
}

// By FaceConfig::Palette, the nearest colour of the idle mode. Light grey is white: the thin marks
// would look broken on every second pixel.
static const AlwaysOn::Colour s_dialColours[FaceConfig::PaletteCount] = {
    AlwaysOn::White,   AlwaysOn::White, AlwaysOn::White,   AlwaysOn::Grey,    AlwaysOn::Yellow, AlwaysOn::Yellow,
    AlwaysOn::Yellow,  AlwaysOn::Red,   AlwaysOn::White,   AlwaysOn::Magenta, AlwaysOn::Magenta, AlwaysOn::Blue,
    AlwaysOn::Cyan,    AlwaysOn::Cyan,  AlwaysOn::Green,   AlwaysOn::Green };

namespace
{
// Where AnalogClock::draw()'s parts go.
struct DialTarget
{
    AlwaysOn::Face &face;
    const FaceConfig::Page &page;
    int cx;
    int cy;
};
}

// A bitmap centred on (x, y).
static void addCentred( AlwaysOn::Face &face, const AodGlyph &glyph, int x, int y, AlwaysOn::Colour colour )
{
    addSprite( face, x - glyph.width / 2, y - glyph.height / 2, &glyph, colour );
}

// `text` of digits and colons in one of the sets of aodDigits, centred on (x, y).
static void addDigits( AlwaysOn::Face &face, const char *text, int set, int x, int y, AlwaysOn::Colour colour )
{
    const int advance = aodDigitAdvance[set];
    x -= static_cast<int>( strlen( text ) ) * advance / 2;
    for ( int i = 0; text[i] != '\0'; ++i ) {
        if ( text[i] >= '0' && text[i] <= ':' ) {
            const AodGlyph &glyph = aodDigits[set][text[i] - '0'];
            addSprite( face, x, y - glyph.height / 2, &glyph, colour );
        }
        x += advance;
    }
}

// `text` in the words' or the base 16 digits' bitmaps, centred on (x, y).
static void addLargeText( AlwaysOn::Face &face, const char *text, const AodText &set, int x, int y, AlwaysOn::Colour colour )
{
    int letters = 0;
    for ( int i = 0; text[i] != '\0'; ++letters ) {
        nextCodePoint( text, &i );
    }
    x -= letters * set.advance / 2;
    for ( int i = 0; text[i] != '\0'; ) {
        const uint32_t code = nextCodePoint( text, &i );
        for ( int k = 0; k < set.count; ++k ) {
            if ( set.codes[k] == code ) {
                addSprite( face, x + set.left, y - set.middle, &set.glyphs[k], colour );
            }
        }
        x += set.advance;
    }
}

// AnalogClock::DrawPart.
static void addDialPart( void *context, const AnalogClock::Part &part )
{
    const DialTarget &target = *static_cast<const DialTarget *>( context );
    AlwaysOn::Face &face = target.face;
    AlwaysOn::Colour colour = s_dialColours[FaceConfig::paletteOf( target.page, part.colour )];
    if ( FaceConfig::isTimeFace( target.page ) ) {
        // The nearly faded parts go; the passed areas and the fading ones on every second pixel, the
        // former to save current. Not the narrow boxes: they would look like outlines.
        const bool area = ( part.kind == AnalogClock::Box && part.x1 - part.x0 > 8 ) || part.kind == AnalogClock::Sector || part.kind == AnalogClock::Polygon ||
                          ( part.kind == AnalogClock::Disc && part.radius > 6 );
        if ( part.fade == 255 && part.kind == AnalogClock::Text ) {
            colour = AlwaysOn::Black;
        } else if ( part.fade > 190 ) {
            return;
        }
        if ( colour == AlwaysOn::White && ( part.fade > 90 || ( area && part.width == 0 && part.colour == FaceConfig::MarkColour ) ) ) {
            colour = AlwaysOn::Grey;
        }
    }
    const int x = target.cx + part.x0;
    const int y = target.cy + part.y0;
    switch ( part.kind ) {
    case AnalogClock::Line:
        addShape( face, AlwaysOn::LineShape, colour, x, y, 0, part.width, target.cx + part.x1, target.cy + part.y1 );
        break;
    case AnalogClock::Disc:
        // The dots of the ring as the orbits' dots.
        addShape( face, part.radius > 1 ? AlwaysOn::DiscShape : AlwaysOn::DotShape, colour, x, y, part.radius );
        break;
    case AnalogClock::Circle:
        addShape( face, AlwaysOn::RingShape, colour, x, y, part.radius, part.width );
        break;
    case AnalogClock::Polygon:
        if ( face.pointCount + part.pointCount <= AlwaysOn::MaxPoints ) {
            addShape( face, AlwaysOn::PolygonShape, colour, target.cx, target.cy, part.pattern, part.width, face.pointCount,
                      part.pointCount );
            memcpy( face.points[face.pointCount], part.points, part.pointCount * sizeof( part.points[0] ) );
            face.pointCount += part.pointCount;
        }
        break;
    case AnalogClock::Numeral:
        addCentred( face, aodNumerals[target.page.marks - FaceConfig::LatinMarks][part.size][part.value - 1], x, y, colour );
        break;
    case AnalogClock::Sign:
        addCentred( face, aodSigns[part.value], x, y, colour );
        break;
    case AnalogClock::Figure:
        addShape( face, AlwaysOn::FigureShape, colour, x, y, part.radius, part.value );
        break;
    case AnalogClock::Box:
        addShape( face, AlwaysOn::BoxShape, colour, x, y, 0, part.width, target.cx + part.x1, target.cy + part.y1 );
        break;
    case AnalogClock::Sector:
        addShape( face, AlwaysOn::SectorShape, colour, target.cx, target.cy, part.radius, part.thickness, part.from, part.span | part.width << 9 );
        break;
    case AnalogClock::Text:
        if ( part.size == AnalogClock::NormalText ) {
            addSmallText( face, part.text, x, y, colour );
        } else if ( part.size >= AnalogClock::WordText ) {
            addLargeText( face, part.text, aodTexts[part.size - AnalogClock::WordText], x, y, colour );
        } else {
            addDigits( face, part.text, part.size == AnalogClock::SmallText ? 0 : 1, x, y, colour );
        }
        break;
    case AnalogClock::Animal:
        addCentred( face, aodAnimals[part.value], x, y, colour );
        break;
    case AnalogClock::Globe:
        addShape( face, AlwaysOn::GlobeShape, AlwaysOn::Green, x, y, part.radius, part.span / 2 + 128, part.thickness, part.from );
        break;
    case AnalogClock::Petal:
        addShape( face, AlwaysOn::PetalShape, colour, x, y, part.from, part.value, target.cx + part.x1, target.cy + part.y1 );
        break;
    case AnalogClock::Seeds:
        addShape( face, AlwaysOn::SeedsShape, colour, x, y, part.radius );
        break;
    }
}

// The page's analog dial without the seconds hand and the background; "--:--" for the hands when
// the clock was never set.
static void addAnalog( AlwaysOn::Face &face, const FaceConfig::Page &page, const FaceConfig::ClockPlace &place, const Rtc::DateTime &time,
                       bool timeSet )
{
    DialTarget target = { face, page, FaceConfig::CentreX, place.centreY };
    AnalogClock::draw( page, place.analogRadius, timeSet, time.hour, time.minute, 0, false, addDialPart, &target );
    if ( !timeSet ) {
        addSmallText( face, "--:--", target.cx, target.cy, AlwaysOn::White );
    }
}

// A text of one or two lines in the clock's place.
static void addNote( AlwaysOn::Face &face, const char *text, int centreX, int centreY )
{
    const char *second = strchr( text, '\n' );
    if ( second == nullptr ) {
        addSmallText( face, text, centreX, centreY, AlwaysOn::White );
        return;
    }
    char first[48];
    snprintf( first, sizeof( first ), "%.*s", static_cast<int>( second - text ), text );
    addSmallText( face, first, centreX, centreY - 17, AlwaysOn::White );
    addSmallText( face, second + 1, centreX, centreY + 17, AlwaysOn::White );
}

// The page's time face without its seconds; `dialText`: FaceConfig::DialTime.
static void addTimeFace( AlwaysOn::Face &face, const AlwaysOn::Look &look, const FaceConfig::ClockPlace &place, const Rtc::DateTime &time,
                         int64_t utcNow, bool timeSet, char *dialText, int dialTextSize )
{
    TimeFaces::Input input = {};
    input.timeValid = timeSet && dateValid( time );
    input.year = time.year;
    input.month = time.month;
    input.day = time.day;
    input.hour = time.hour;
    input.minute = time.minute;
    input.second = time.second;
    input.fieldLines = SpaceWeather::disturbed( kpOf( look, utcNow ) );
    if ( look.skyValid ) {
        TimeFaces::setSky( input, look.corners, look.observer.latitude, look.observer.longitude, look.equationOfTime, utcNow );
        TimeFaces::setHijri( input, look.table, utcNow );
        if ( FaceConfig::earth( look.page ) ) {
            TimeFaces::setStations( input.stations, look.news.stations, utcNow );
            input.brightComet = TimeFaces::cometAt( look.comet, utcNow, look.observer.longitude );
        }
    }
    DialTarget target = { face, look.page, FaceConfig::CentreX, place.centreY };
    TimeFaces::draw( look.page, place.analogRadius, input, addDialPart, &target );
    if ( !input.timeValid && !FaceConfig::digits( look.page ) ) {
        addNote( face, "--:--", target.cx, target.cy );
    } else if ( !TimeFaces::ready( look.page, input ) ) {
        addNote( face, Language::text( Language::SetLocation ), target.cx, target.cy );
    }
    TimeFaces::dialTime( look.page, input, dialText, dialTextSize );
}

// Whether (x, y) is farther than 14 px from the bodies.
static bool clearOf( float x, float y, const float keepOut[2][2], int keepOutCount )
{
    for ( int i = 0; i < keepOutCount; ++i ) {
        const float dx = x - keepOut[i][0];
        const float dy = y - keepOut[i][1];
        if ( dx * dx + dy * dy <= 14 * 14 ) {
            return false;
        }
    }
    return true;
}

// Dots every `step` pixels along the circle of `radius` around (cx, cy) from angle a0 to a1
// (degrees, clockwise from 3 o'clock), leaving out those within 14 px of `keepOut` (a body).
static void addDottedArc( AlwaysOn::Face &face, AlwaysOn::Colour colour, float cx, float cy, float radius, float a0,
                          float a1, float step, const float keepOut[2][2], int keepOutCount )
{
    const float length = static_cast<float>( M_PI ) / 180.0f * ( a1 - a0 ) * radius;
    const int count = static_cast<int>( length / step );
    for ( int k = 0; k <= count; ++k ) {
        const float angle = ( a0 + ( a1 - a0 ) * k / ( count > 0 ? count : 1 ) ) * static_cast<float>( M_PI ) / 180.0f;
        const float x = cx + radius * cosf( angle );
        const float y = cy + radius * sinf( angle );
        if ( clearOf( x, y, keepOut, keepOutCount ) ) {
            addShape( face, AlwaysOn::DotShape, colour, static_cast<int>( lroundf( x ) ), static_cast<int>( lroundf( y ) ) );
        }
    }
}

// The Moon's orbit as the hour and minute scale (FaceConfig::moonOrbitScale): the hours larger, below
// the horizon on every second pixel.
static void addOrbitScale( AlwaysOn::Face &face, const Corners::ArcPlace &place, AlwaysOn::Colour colour, float cx, float cy, float radius,
                           const float keepOut[2][2], int keepOutCount )
{
    for ( int minute = 0; minute < 60; ++minute ) {
        const float degrees = minute * 6.0f - 90;
        const float a = degrees * static_cast<float>( M_PI ) / 180.0f;
        const float x = cx + radius * cosf( a );
        const float y = cy + radius * sinf( a );
        if ( !clearOf( x, y, keepOut, keepOutCount ) ) {
            continue;
        }
        const bool up = Corners::overHorizon( place, degrees );
        if ( minute % 5 == 0 ) {
            addShape( face, AlwaysOn::DiscShape, colour, static_cast<int>( lroundf( x ) ), static_cast<int>( lroundf( y ) ), 3, up ? 0 : 1 );
        } else {
            addShape( face, AlwaysOn::DotShape, up ? colour : AlwaysOn::Grey, static_cast<int>( lroundf( x ) ), static_cast<int>( lroundf( y ) ) );
        }
    }
}

#if CONFIG_WATCH_DEV_LOGGING
static bool s_skyOverride = false;
static double s_overrideSky[3] = {};

void AlwaysOn::overrideSky( double altitude, double azimuth, double sunAltitude )
{
    s_skyOverride = true;
    s_overrideSky[0] = altitude;
    s_overrideSky[1] = azimuth;
    s_overrideSky[2] = sunAltitude;
}
#endif

// The arc templates: the orbits (Full arcs: dense dots above the horizon, sparse below, marks at
// rise and set) or the paths over the horizon (Half arcs, with the Milky Way), the Sun as a disc
// (a ring below the horizon on the orbits) and the Moon's picture, or a ring below the horizon.
static void addArcs( AlwaysOn::Face &face, const AlwaysOn::Look &look, int64_t utcNow )
{
    const bool orbits = look.page.layout == FaceConfig::FullArcs;
    // The orbits of a wide page grow (FaceConfig::clockPlace), as on the active face.
    const FaceConfig::ClockPlace clock = FaceConfig::clockPlace( look.page );
    const float scale = clock.arcScale;
    const float cx = FaceConfig::CentreX;
    const float cy = clock.arcY;
    const bool south = look.observer.latitude < 0;
    Corners::ArcPlace places[2] = {};
    const Corners::Events *events[2] = { &look.corners.sun, &look.corners.moon };
    float bodies[2][2] = {};
    for ( int i = 0; i < 2; ++i ) {
        if ( look.skyValid && look.corners.valid ) {
            places[i] = Corners::arcPlace( *events[i], utcNow, orbits, south );
        }
        const float r = ( orbits ? s_orbitRadius[i] : s_pathRadius[i] ) * scale;
        const float a = places[i].angle * static_cast<float>( M_PI ) / 180.0f;
        bodies[i][0] = cx + r * cosf( a );
        bodies[i][1] = cy + r * sinf( a );
    }
    if ( !orbits && look.skyValid && ( look.page.flags & FaceConfig::MilkyWayFlag ) != 0 ) {
        Astronomy::Position centre =
            Astronomy::starPosition( MilkyWay::CentreRaHours, MilkyWay::CentreDecDegrees, utcNow, look.observer );
        double sunAltitude = Astronomy::sunPosition( utcNow, look.observer ).altitude;
#if CONFIG_WATCH_DEV_LOGGING
        if ( s_skyOverride ) {
            centre.altitude = s_overrideSky[0];
            centre.azimuth = s_overrideSky[1];
            sunAltitude = s_overrideSky[2];
        }
#endif
        const MilkyWay::Band band = MilkyWay::band( centre.altitude, centre.azimuth, sunAltitude, south, cx, cy );
        if ( band.shown ) {
            addShape( face, AlwaysOn::BandShape, AlwaysOn::Blue, static_cast<int>( lroundf( band.cx ) ),
                      static_cast<int>( lroundf( band.cy ) ), static_cast<int>( s_bandClip * scale ), static_cast<int>( lroundf( band.hand - 180 ) ),
                      static_cast<int>( band.radius ), band.bright ? 1 : 0 );
        }
    }
    if ( orbits && look.skyValid && ( look.page.flags & FaceConfig::MilkyWayFlag ) != 0 ) {
        double centreAltitude =
            Astronomy::starPosition( MilkyWay::CentreRaHours, MilkyWay::CentreDecDegrees, utcNow, look.observer ).altitude;
        double sunAltitude = Astronomy::sunPosition( utcNow, look.observer ).altitude;
#if CONFIG_WATCH_DEV_LOGGING
        if ( s_skyOverride ) {
            centreAltitude = s_overrideSky[0];
            sunAltitude = s_overrideSky[2];
        }
#endif
        const float angle = MilkyWay::dialAngle( MilkyWay::hourAngle( utcNow, look.observer.longitude ) );
        const MilkyWay::DialBand band = MilkyWay::dialBand( centreAltitude, sunAltitude, angle, cx, cy );
        if ( band.shown ) {
            addShape( face, AlwaysOn::DialBandShape, AlwaysOn::Blue, static_cast<int>( lroundf( band.cx ) ),
                      static_cast<int>( lroundf( band.cy ) ), static_cast<int>( lroundf( band.strength * 255 ) ),
                      static_cast<int>( angle / 2 ), static_cast<int>( lroundf( scale * 1000 ) ), band.centreUp ? 1 : 0 );
        }
    }
    const AlwaysOn::Colour colours[2] = { AlwaysOn::Yellow, AlwaysOn::White };
    for ( int i = 0; i < 2; ++i ) {
        const Corners::ArcPlace &place = places[i];
        const float r = ( orbits ? s_orbitRadius[i] : s_pathRadius[i] ) * scale;
        const bool drawn = place.known && ( orbits || place.up );
        const int keepOut = drawn ? 1 : 0;
        const float keep[2][2] = { { bodies[i][0], bodies[i][1] }, { 0, 0 } };
        if ( !orbits ) {
            addDottedArc( face, colours[i], cx, cy, r, 180, 360, 6 * scale, keep, keepOut );
        } else if ( i == 1 && FaceConfig::moonOrbitScale( look.page ) ) {
            addOrbitScale( face, place, colours[i], cx, cy, r, keep, keepOut );
        } else if ( place.known ) {
            // As many dots on a wide page as on a normal one (MaxShapes), a little farther apart.
            addDottedArc( face, colours[i], cx, cy, r, place.rise, place.set, 5 * scale, keep, keepOut );
            addDottedArc( face, colours[i], cx, cy, r, place.set, place.rise + 360, 15 * scale, keep, keepOut );
        } else {
            // No rise or set near now: the whole orbit, dense in the polar day.
            addDottedArc( face, colours[i], cx, cy, r, 0, 360, ( place.alwaysUp ? 5 : 15 ) * scale, keep, 0 );
        }
        if ( orbits && place.known ) {
            const float edges[2] = { place.rise, place.set };
            for ( int k = 0; k < 2; ++k ) {
                const float a = edges[k] * static_cast<float>( M_PI ) / 180.0f;
                addShape( face, AlwaysOn::LineShape, colours[i], static_cast<int>( lroundf( cx + ( r - 6 ) * cosf( a ) ) ),
                          static_cast<int>( lroundf( cy + ( r - 6 ) * sinf( a ) ) ), 0, 2,
                          static_cast<int>( lroundf( cx + ( r + 6 ) * cosf( a ) ) ),
                          static_cast<int>( lroundf( cy + ( r + 6 ) * sinf( a ) ) ) );
            }
        }
        if ( !drawn ) {
            continue;
        }
        const int x = static_cast<int>( lroundf( bodies[i][0] ) );
        const int y = static_cast<int>( lroundf( bodies[i][1] ) );
        if ( i == 0 ) {
            addShape( face, place.up ? AlwaysOn::DiscShape : AlwaysOn::RingShape, AlwaysOn::Yellow, x, y, 9, 2 );
        } else if ( place.up ) {
            addSprite( face, x - s_skyMoonRadius, y - s_skyMoonRadius,
                       moonGlyph( s_skyMoonRadius, look.moonPercent, look.waxing, s_skyMoonBits, s_skyMoon ), AlwaysOn::White );
        } else {
            addShape( face, AlwaysOn::RingShape, AlwaysOn::White, x, y, s_skyMoonRadius, 2 );
        }
    }
    // The planets between the arcs, the largest first (FacePage's s_planetDots in idle-mode
    // colours); below the horizon (Full arcs) every second pixel, Saturn without its ring there.
    struct PlanetDot
    {
        Planets::Body body;
        AlwaysOn::Colour colour;
        int radius;
    };
    static const PlanetDot planets[] = {
        { Planets::Jupiter, AlwaysOn::Yellow, 5 }, { Planets::Venus, AlwaysOn::Yellow, 4 }, { Planets::Saturn, AlwaysOn::Yellow, 4 },
        { Planets::Mercury, AlwaysOn::White, 3 },  { Planets::Mars, AlwaysOn::Red, 3 },     { Planets::Uranus, AlwaysOn::Cyan, 2 },
        { Planets::Neptune, AlwaysOn::Blue, 2 },
    };
    if ( look.skyValid && ( look.page.flags & FaceConfig::PlanetsFlag ) != 0 ) {
        const float r = ( orbits ? s_planetOrbitRadius : s_planetPathRadius ) * scale;
        for ( int i = 0; i < static_cast<int>( sizeof( planets ) / sizeof( planets[0] ) ); ++i ) {
            const Planets::ArcPlace place = Planets::arcPlace( planets[i].body, utcNow, look.observer, orbits );
            if ( !place.known || ( !place.up && !orbits ) ) {
                continue;
            }
            const float a = place.angle * static_cast<float>( M_PI ) / 180.0f;
            const int x = static_cast<int>( lroundf( cx + r * cosf( a ) ) );
            const int y = static_cast<int>( lroundf( cy + r * sinf( a ) ) );
            if ( planets[i].body == Planets::Saturn && place.up ) {
                addShape( face, AlwaysOn::LineShape, planets[i].colour, x - planets[i].radius - 4, y, 0, 1,
                          x + planets[i].radius + 4, y );
            }
            addShape( face, AlwaysOn::DiscShape, planets[i].colour, x, y, planets[i].radius, place.up ? 0 : 1 );
        }
    }
    if ( !orbits ) {
        // The horizon, as long as the paths are wide (40 to 370 on a normal page).
        const int half = static_cast<int>( lroundf( 165 * scale ) );
        for ( int x = FaceConfig::CentreX - half; x <= FaceConfig::CentreX + half; x += 6 ) {
            addShape( face, AlwaysOn::DotShape, AlwaysOn::White, x, s_horizonY );
        }
    }
}

static bool usesItem( const FaceConfig::Page &page, int textItem, int cornerItem )
{
    for ( int slot = 0; slot < FaceConfig::SlotCount; ++slot ) {
        const int wanted = slot < FaceConfig::TextSlotCount ? textItem : cornerItem;
        if ( FaceConfig::alwaysOnSlot( page, slot ) && page.items[slot] == wanted ) {
            return true;
        }
    }
    return false;
}

const AlwaysOn::Face &AlwaysOn::layout( const Look &look, const Rtc::DateTime &time, int64_t utcNow, int batteryPercent,
                                        bool timeSet )
{
    Language::set( look.language );
    Face &face = s_face;
    face.count = 0;
    face.shapeCount = 0;
    face.pointCount = 0;
    face.left = s_shift;
    face.top = s_shift;
    face.width = Panel::WIDTH - 2 * s_shift;
    face.height = Panel::HEIGHT - 2 * s_shift;
    const FaceConfig::Page &page = look.page;
    const FaceConfig::ClockPlace place = FaceConfig::clockPlace( page );
    // The arcs' shapes are drawn after every sprite (render()); they stay clear of the slots.
    if ( page.layout == FaceConfig::FullArcs || page.layout == FaceConfig::HalfArcs ) {
        addArcs( face, look, utcNow );
    }
    char dialText[24] = "";
    // FaceConfig::DigitSet follows AOD_SIZE_*.
    const int size = place.digitSet <= AOD_SIZE_TWO_LINES ? static_cast<int>( place.digitSet ) : static_cast<int>( AOD_SIZE_LARGE );
    if ( FaceConfig::digits( page ) ) {
        addClock( face, aodStyles[size * 2 + page.digital], place.centreY, time, timeSet );
    }
    if ( page.clock == FaceConfig::AnalogClock ) {
        addAnalog( face, page, place, time, timeSet );
    } else if ( FaceConfig::isTimeFace( page ) ) {
        addTimeFace( face, look, place, time, utcNow, timeSet, dialText, sizeof( dialText ) );
    }

    FaceText::Inputs in = {};
    in.timeValid = timeSet && dateValid( time );
    in.year = time.year;
    in.month = time.month;
    in.day = time.day;
    in.hour = time.hour;
    in.minute = time.minute;
    in.second = time.second;
    in.weekday = in.timeValid ? Dates::weekday( Dates::dayNumber( time.year, time.month, time.day ) ) : 0;
    in.skyValid = look.skyValid;
    in.now = utcNow;
    in.table = &look.table;
    in.batteryPercent = batteryPercent;
    in.altitudesValid = look.skyValid;
    in.dialText = dialText;
    in.corners = &look.corners;
    // The altitudes cost a few milliseconds each: only for a slot that shows them.
    if ( look.skyValid && usesItem( page, FaceConfig::SunAltitude, FaceConfig::SunAltitudeCorner ) ) {
        in.sunAltitude = Astronomy::sunPosition( utcNow, look.observer ).altitude;
    }
    if ( look.skyValid && usesItem( page, FaceConfig::MoonAltitude, FaceConfig::MoonAltitudeCorner ) ) {
        in.moonAltitude = Astronomy::moonPosition( utcNow, look.observer ).altitude;
    }

    Tray::Input tray = look.tray;
    tray.timerRunning = look.alarms.timerRunning;
    Tray::Sign signs[Tray::MaxSigns] = {};
    int signCount = Tray::list( tray, page, utcNow, signs );
    int letters = 0;

    char text[64];
    for ( int slot = 0; slot < FaceConfig::TextSlotCount; ++slot ) {
        if ( !FaceConfig::alwaysOnSlot( page, slot ) ) {
            continue;
        }
        const int width = FaceConfig::textWidth( page, slot );
        const bool top = slot == FaceConfig::TopEdge;
        FaceText::text( static_cast<FaceConfig::TextItem>( page.items[slot] ), page.parameters[slot], in, text,
                        sizeof( text ), top && signCount > 0 ? Tray::MostLetters : width / aodSmallAdvance );
        if ( top ) {
            signCount = Tray::fit( text, sizeof( text ), signCount, letters );
        }
        // Cut as on the active face; a space left at the end would move the text aside.
        int bytes = FaceText::fit( text, aodSmallAdvance, width );
        while ( bytes > 0 && text[bytes - 1] == ' ' ) {
            --bytes;
        }
        text[bytes] = '\0';
        addSmallText( face, text, FaceConfig::CentreX, FaceConfig::TextY[slot],
                      page.items[slot] == FaceConfig::EmergencyText ? Red : White );
    }
    for ( int i = 0; i < signCount; ++i ) {
        addSign( face, signs[i], i, signCount, letters );
    }
    for ( int i = 0; i < 4; ++i ) {
        const int slot = FaceConfig::TopLeft + i;
        if ( !FaceConfig::alwaysOnSlot( page, slot ) ) {
            continue;
        }
        const int x = FaceConfig::CornerX[i];
        const int y = FaceConfig::CornerY[i];
        const int item = page.items[slot];
        if ( item == FaceConfig::MoonIcon ) {
            if ( look.skyValid ) {
                // White: yellow read as the Sun's state.
                addSprite( face, x - s_moonRadius, y - s_moonRadius, moonGlyph( s_moonRadius, look.moonPercent, look.waxing, s_moonBits, s_moon ), White );
            }
        } else if ( item == FaceConfig::WeekdayIcon ) {
            if ( in.timeValid ) {
                addWeekday( face, x, y, in.weekday );
            }
        } else if ( FaceConfig::isTimeIcon( item ) ) {
            addTimeIcon( face, look.alarms, x, y );
        } else if ( item == FaceConfig::WifiIcon ) {
            // Nothing: an update of a few seconds is over before a look at the face.
        } else if ( item == FaceConfig::TideIcon ) {
            addTideIcon( face, look.table.tide( in.now, look.tide ), x, y );
        } else if ( item == FaceConfig::WeatherIcon ) {
            addWeatherIcon( face, look.weather, in.now, x, y );
        } else if ( item == FaceConfig::ObservingIcon ) {
            if ( look.tonight != nullptr ) {
                addTonightIcon( face, Tonight::judge( *look.tonight, look.weather, in.now ).verdict, x, y );
            }
        } else if ( item == FaceConfig::KpIcon ) {
            addKpIcon( face, kpOf( look, in.now ), x, y );
        } else if ( CornerNews::isNote( item ) ) {
            if ( in.timeValid ) {
                addCornerNote( face, item, look, in.now, FaceText::offsetMinutes( in ), x, y );
            }
        } else if ( item == FaceConfig::CycleIcon ) {
            if ( in.timeValid ) {
                addCycleIcon( face, look.table, Dates::dayNumber( in.year, in.month, in.day ), x, y );
            }
        } else {
            FaceText::corner( static_cast<FaceConfig::CornerItem>( item ), in, text, sizeof( text ) );
            addSmallText( face, text, x, y, item == FaceConfig::SunAltitudeCorner ? Yellow : White );
        }
    }
    return face;
}

int AlwaysOn::gaugeColour( Corners::Kind kind )
{
    // By Corners::Kind; orange and the Moon's dark grey have no idle-mode colour.
    static const int colours[] = { -1,     Yellow, Blue,  Green, Yellow, Red,   White, White, White,
                                   Yellow, White,  Yellow, White, Green,  Blue,  Yellow, White, White, Red, Yellow, White,
                                   Cyan,   Blue,   Magenta, Red,
                                   Green,  Green,  Yellow, Yellow, Red, Magenta,
                                   Green,  Yellow, Yellow, Red,   White };
    static_assert( sizeof( colours ) / sizeof( colours[0] ) == Corners::KindCount, "an idle colour per kind" );
    return colours[kind];
}

// The colour of pixel (x, y) on a corner gauge, white on a notch (2 x 2 pixels at both ends and
// in the middle), 0 where nothing is lit; the ring's pixels come from main/CornerTable.c. The Moon
// below the horizon is dotted.
static uint16_t ringPixel( const Corners::Gauge *gauges, int x, int y )
{
    int corner = 0;
    int along = 0;
    const CornerPixel *pixel = cornerTablePixel( Panel::WIDTH, Panel::HEIGHT, x, y, &corner, &along );
    if ( pixel == nullptr ) {
        return 0;
    }
    if ( pixel->flags & CORNER_AOD_NOTCH ) {
        return colourOf( AlwaysOn::White );
    }
    const Corners::Gauge &gauge = gauges[corner];
    const int colour = AlwaysOn::gaugeColour( gauge.kind );
    if ( !( pixel->flags & CORNER_AOD_RING ) || colour < 0 ) {
        return 0;
    }
    if ( along >= gauge.start * CORNER_ALONG_SCALE && along <= gauge.end * CORNER_ALONG_SCALE ) {
        return ( gauge.kind == Corners::MoonDown && ( ( x + y ) & 3 ) != 0 ) ? 0 : colourOf( colour );
    }
    // While the battery charges, the part above its value is white (CornerView animates it).
    return ( gauge.charging && along > gauge.end * CORNER_ALONG_SCALE ) ? colourOf( AlwaysOn::White ) : 0;
}

// Draws the part of `glyph` (top-left corner at x, y on the screen) that falls into the band;
// `halftone` lights only every second pixel (AlwaysOn::Grey).
static void drawGlyph( uint16_t *pixels, int bandTop, int rows, int left, int width, const AodGlyph &glyph, int x,
                       int y, uint16_t colour, bool halftone = false )
{
    const int firstRow = y > bandTop ? y : bandTop;
    const int endRow = ( y + glyph.height < bandTop + rows ) ? y + glyph.height : bandTop + rows;
    for ( int row = firstRow; row < endRow; ++row ) {
        const int firstBit = ( row - y ) * glyph.width;
        uint16_t *line = pixels + ( row - bandTop ) * width;
        for ( int column = 0; column < glyph.width; ++column ) {
            const int bit = firstBit + column;
            const int screenX = x + column;
            if ( halftone && ( screenX + row ) % 2 != 0 ) {
                continue;
            }
            if ( ( glyph.bits[bit / 8] & ( 0x80 >> ( bit % 8 ) ) ) && screenX >= left && screenX < left + width ) {
                line[screenX - left] = colour;
            }
        }
    }
}

// Sets pixel (x, y) of the band when it lies in the drawn rectangle.
static inline void putPixel( uint16_t *pixels, int bandTop, int rows, int left, int width, int x, int y, uint16_t colour )
{
    if ( x >= left && x < left + width && y >= bandTop && y < bandTop + rows ) {
        pixels[( y - bandTop ) * width + ( x - left )] = colour;
    }
}

// Whether a grey pixel is lit. On a line one pixel wide every second one along it (`steep`: more down
// than across): the chequered pattern of wider parts would leave out or fill a diagonal.
static inline bool greyPixel( int x, int y, bool thin, bool steep )
{
    return ( ( thin ? ( steep ? y : x ) : x + y ) & 1 ) == 0;
}

// A line `lineWidth` wide, the part of it in the band; `halftone`: every second pixel.
static void drawLine( uint16_t *pixels, int bandTop, int rows, int left, int width, int x0, int y0, int x1, int y1, int lineWidth,
                      bool halftone, uint16_t colour )
{
    const int half = lineWidth / 2;
    const int top = ( y0 < y1 ? y0 : y1 ) - half;
    const int bottom = ( y0 > y1 ? y0 : y1 ) + half + 1;
    if ( bottom < bandTop || top >= bandTop + rows ) {
        return;
    }
    // Squares of the line's width stamped every half pixel along it.
    const bool steep = std::abs( y1 - y0 ) > std::abs( x1 - x0 );
    const int steps = 2 * ( std::abs( x1 - x0 ) > std::abs( y1 - y0 ) ? std::abs( x1 - x0 ) : std::abs( y1 - y0 ) ) + 1;
    for ( int k = 0; k <= steps; ++k ) {
        const int x = x0 + ( x1 - x0 ) * k / steps - half;
        const int y = y0 + ( y1 - y0 ) * k / steps - half;
        if ( y >= bandTop + rows || y + lineWidth <= bandTop ) {
            continue;
        }
        for ( int dy = 0; dy < lineWidth; ++dy ) {
            for ( int dx = 0; dx < lineWidth; ++dx ) {
                if ( !halftone || greyPixel( x + dx, y + dy, lineWidth == 1, steep ) ) {
                    putPixel( pixels, bandTop, rows, left, width, x + dx, y + dy, colour );
                }
            }
        }
    }
}

// The part of a ring's piece around (cx, cy) in the band (AlwaysOn::SectorShape).
static void drawSector( uint16_t *pixels, int bandTop, int rows, int left, int width, const AlwaysOn::Shape &shape, int cx, int cy,
                        bool halftone, uint16_t colour )
{
    const int outer = shape.radius;
    const int inner = outer - shape.width;
    const int span = shape.y1 & 511;
    const int line = shape.y1 >> 9;
    const float toRadians = static_cast<float>( M_PI ) / 180;
    // The directions of its two sides, and the box around it: its corners and where it crosses an axis.
    const float ax = sinf( shape.x1 * toRadians );
    const float ay = -cosf( shape.x1 * toRadians );
    const float bx = sinf( ( shape.x1 + span ) * toRadians );
    const float by = -cosf( ( shape.x1 + span ) * toRadians );
    float x0 = std::fmin( std::fmin( ax * inner, ax * outer ), std::fmin( bx * inner, bx * outer ) );
    float x1 = std::fmax( std::fmax( ax * inner, ax * outer ), std::fmax( bx * inner, bx * outer ) );
    float y0 = std::fmin( std::fmin( ay * inner, ay * outer ), std::fmin( by * inner, by * outer ) );
    float y1 = std::fmax( std::fmax( ay * inner, ay * outer ), std::fmax( by * inner, by * outer ) );
    for ( int axis = 0; axis < 720; axis += 90 ) {
        if ( axis >= shape.x1 && axis <= shape.x1 + span ) {
            const int side = axis / 90 % 4;
            y0 = side == 0 ? -outer : y0;
            x1 = side == 1 ? outer : x1;
            y1 = side == 2 ? outer : y1;
            x0 = side == 3 ? -outer : x0;
        }
    }
    const int first = std::max( bandTop, cy + static_cast<int>( floorf( y0 ) ) );
    const int last = std::min( bandTop + rows - 1, cy + static_cast<int>( ceilf( y1 ) ) );
    for ( int y = first; y <= last; ++y ) {
        // The row's part inside the outer circle, over the empty middle at once.
        const int dy = y - cy;
        const int reach = outer > std::abs( dy ) ? static_cast<int>( sqrtf( static_cast<float>( outer * outer - dy * dy ) ) ) : 0;
        const int gap = inner > std::abs( dy ) ? static_cast<int>( sqrtf( static_cast<float>( inner * inner - dy * dy ) ) ) : 0;
        const int end = std::min( reach, static_cast<int>( ceilf( x1 ) ) );
        for ( int dx = std::max( -reach, static_cast<int>( floorf( x0 ) ) ); dx <= end; ++dx ) {
            if ( dx > -gap && dx < gap ) {
                dx = gap;
            }
            const int x = cx + dx;
            const int d = dx * dx + dy * dy;
            if ( d > outer * outer || d < inner * inner ) {
                continue;
            }
            // How far inside the piece, from its first and its second side.
            const float fromA = ax * dy - ay * dx;
            const float fromB = dx * by - dy * bx;
            const bool in = span >= 360 || ( span <= 180 ? fromA >= 0 && fromB >= 0 : fromA >= 0 || fromB >= 0 );
            if ( !in ) {
                continue;
            }
            if ( line > 0 && d <= ( outer - line ) * ( outer - line ) && d >= ( inner + line ) * ( inner + line ) && fromA >= line && fromB >= line ) {
                continue;
            }
            if ( !halftone || greyPixel( x, y, false, false ) ) {
                putPixel( pixels, bandTop, rows, left, width, x, y, colour );
            }
        }
    }
}

// Draws the part of a shape (moved by shiftX, shiftY) that falls into the band.
static void drawShape( uint16_t *pixels, int bandTop, int rows, int left, int width, const AlwaysOn::Face &face,
                       const AlwaysOn::Shape &shape, int shiftX, int shiftY )
{
    const bool grey = shape.colour == AlwaysOn::Grey;
    // Black takes away what lies under it, also in the night red.
    const uint16_t colour = shape.colour == AlwaysOn::Black ? 0 : colourOf( shape.colour );
    const int x0 = shiftX + shape.x0;
    const int y0 = shiftY + shape.y0;
    switch ( shape.kind ) {
    case AlwaysOn::DotShape:
        for ( int dy = 0; dy < 2; ++dy ) {
            for ( int dx = 0; dx < 2; ++dx ) {
                if ( !grey || dx == dy ) {
                    putPixel( pixels, bandTop, rows, left, width, x0 + dx, y0 + dy, colour );
                }
            }
        }
        break;
    case AlwaysOn::DiscShape:
    case AlwaysOn::RingShape: {
        const int r = shape.radius;
        if ( y0 + r < bandTop || y0 - r >= bandTop + rows ) {
            break;
        }
        const int inner = shape.kind == AlwaysOn::RingShape ? r - shape.width : -1;
        const bool thin = shape.kind == AlwaysOn::RingShape && shape.width == 1;
        const bool halftone = grey || ( shape.kind == AlwaysOn::DiscShape && shape.width == 1 );
        for ( int y = y0 - r; y <= y0 + r; ++y ) {
            if ( y < bandTop || y >= bandTop + rows ) {
                continue;
            }
            // A ring's row: over its empty middle at once.
            const int dy = y - y0;
            const int gap = inner * inner > dy * dy && inner > 0 ? static_cast<int>( sqrtf( static_cast<float>( inner * inner - dy * dy ) ) ) : -1;
            for ( int x = x0 - r; x <= x0 + r; ++x ) {
                if ( x == x0 - gap + 1 && gap > 1 ) {
                    x = x0 + gap - 1;
                    continue;
                }
                const int d = ( x - x0 ) * ( x - x0 ) + ( y - y0 ) * ( y - y0 );
                if ( d <= r * r && ( inner < 0 || d > inner * inner ) && ( !halftone || greyPixel( x, y, thin, std::abs( x - x0 ) > std::abs( y - y0 ) ) ) ) {
                    putPixel( pixels, bandTop, rows, left, width, x, y, colour );
                }
            }
        }
        break;
    }
    case AlwaysOn::LineShape:
        drawLine( pixels, bandTop, rows, left, width, x0, y0, shiftX + shape.x1, shiftY + shape.y1, shape.width, grey, colour );
        break;
    case AlwaysOn::PolygonShape: {
        const int16_t( *points )[2] = face.points + shape.x1;
        for ( int i = 0; i < shape.y1 && shape.width > 0; ++i ) {
            const int16_t *a = points[i];
            const int16_t *b = points[( i + 1 ) % shape.y1];
            drawLine( pixels, bandTop, rows, left, width, x0 + a[0], y0 + a[1], x0 + b[0], y0 + b[1], shape.width, grey, colour );
        }
        int first = Panel::HEIGHT;
        int end = -Panel::HEIGHT;
        for ( int i = 0; i < shape.y1; ++i ) {
            first = points[i][1] < first ? points[i][1] : first;
            end = points[i][1] >= end ? points[i][1] + 1 : end;
        }
        first = y0 + first > bandTop ? y0 + first : bandTop;
        end = y0 + end < bandTop + rows ? y0 + end : bandTop + rows;
        for ( int y = first; y < end && shape.width == 0; ++y ) {
            float from = 0;
            float to = 0;
            if ( !AnalogClock::polygonRow( points, shape.y1, static_cast<float>( y - y0 ), from, to ) ) {
                continue;
            }
            const int last = x0 + static_cast<int>( lroundf( to ) );
            for ( int x = x0 + static_cast<int>( lroundf( from ) ); x <= last; ++x ) {
                // In place on the screen.
                const bool lit = shape.radius == AnalogClock::Sand ? x % 3 != 2 && y % 3 != 2
                                 : shape.radius == AnalogClock::Tiles ? x % 2 == 0 && y % 2 == 0
                                                                      : !grey || greyPixel( x, y, false, false );
                if ( lit ) {
                    putPixel( pixels, bandTop, rows, left, width, x, y, colour );
                }
            }
        }
        break;
    }
    case AlwaysOn::BoxShape: {
        const int x1 = shiftX + shape.x1;
        const int y1 = shiftY + shape.y1;
        for ( int y = y0 > bandTop ? y0 : bandTop; y <= y1 && y < bandTop + rows; ++y ) {
            const bool edge = shape.width == 0 || y < y0 + shape.width || y > y1 - shape.width;
            for ( int x = x0; x <= x1; ++x ) {
                if ( !edge && x == x0 + shape.width ) {
                    x = x1 - shape.width + 1;
                }
                if ( !grey || greyPixel( x, y, false, false ) ) {
                    putPixel( pixels, bandTop, rows, left, width, x, y, colour );
                }
            }
        }
        break;
    }
    case AlwaysOn::SectorShape:
        drawSector( pixels, bandTop, rows, left, width, shape, x0, y0, grey, colour );
        break;
    case AlwaysOn::GlobeShape: {
        // The land alone: one pixel in four by day, one in sixteen by night.
        const int r = shape.radius;
        const int first = std::max( bandTop, y0 - r );
        const int last = std::min( bandTop + rows - 1, y0 + r );
        if ( first > last ) {
            break;
        }
        static Earth earth;  // not on the main task's stack
        earth.set( r, shape.x1 / 10.0f, shape.y1 / 360.0f, ( shape.width - 128 ) / 5.0f );
        for ( int y = first + ( first & 1 ); y <= last; y += 2 ) {
            for ( int x = ( x0 - r + 1 ) & ~1; x <= x0 + r; x += 2 ) {
                const Earth::Surface surface = earth.at( x - x0, y - y0 );
                if ( surface == Earth::DayLand || ( surface == Earth::NightLand && x % 4 == 0 && y % 4 == 0 ) ) {
                    putPixel( pixels, bandTop, rows, left, width, x, y, colour );
                }
            }
        }
        break;
    }
    case AlwaysOn::PetalShape: {
        const int x1 = shiftX + shape.x1;
        const int y1 = shiftY + shape.y1;
        // A petal is nowhere wider than a third of its length.
        const int room = ( std::abs( x1 - x0 ) + std::abs( y1 - y0 ) ) / 4 + 2;
        if ( std::max( y0, y1 ) + room < bandTop || std::min( y0, y1 ) - room >= bandTop + rows ) {
            break;
        }
        float lines[TimeFaces::MaxPetalLines][4];
        const int count = TimeFaces::petalLines( x1 - x0, y1 - y0, shape.radius, shape.width, lines );
        for ( int i = 0; i < count; ++i ) {
            drawLine( pixels, bandTop, rows, left, width, x0 + static_cast<int>( lroundf( lines[i][0] ) ), y0 + static_cast<int>( lroundf( lines[i][1] ) ),
                      x0 + static_cast<int>( lroundf( lines[i][2] ) ), y0 + static_cast<int>( lroundf( lines[i][3] ) ), 1, grey, colour );
        }
        break;
    }
    case AlwaysOn::SeedsShape: {
        TimeFaces::Seed seed = {};
        while ( TimeFaces::nextSeed( seed, shape.radius ) ) {
            putPixel( pixels, bandTop, rows, left, width, x0 + static_cast<int>( lroundf( seed.x ) ), y0 + static_cast<int>( lroundf( seed.y ) ), colour );
        }
        break;
    }
    case AlwaysOn::FigureShape: {
        const int r = shape.radius;
        if ( y0 + r + 4 < bandTop || y0 - r - 4 >= bandTop + rows ) {
            break;
        }
        const Constellation &figure = constellations[shape.width];
        for ( int i = 0; i < figure.lineCount; ++i ) {
            // The lines on every second pixel, half as strong as the stars.
            const ConstellationStar &a = figure.stars[figure.lines[i][0]];
            const ConstellationStar &b = figure.stars[figure.lines[i][1]];
            drawLine( pixels, bandTop, rows, left, width, x0 + a.x * r / 100, y0 + a.y * r / 100, x0 + b.x * r / 100, y0 + b.y * r / 100, 1,
                      true, colour );
        }
        for ( int i = 0; i < figure.starCount; ++i ) {
            const ConstellationStar &star = figure.stars[i];
            for ( int dy = -star.radius; dy <= star.radius; ++dy ) {
                for ( int dx = -star.radius; dx <= star.radius; ++dx ) {
                    // A radius of 1 is a whole 3 x 3 square, as on the active face.
                    if ( star.radius == 1 || dx * dx + dy * dy <= star.radius * star.radius ) {
                        putPixel( pixels, bandTop, rows, left, width, x0 + star.x * r / 100 + dx, y0 + star.y * r / 100 + dy, colour );
                    }
                }
            }
        }
        break;
    }
    case AlwaysOn::BandShape: {
        // The ring's pixels inside the half disc over the horizon, on the dot grid of the
        // screen (not of the shifted face, so that the dots stay still).
        const int clipX = shiftX + FaceConfig::CentreX;
        const int clipY = shiftY + s_horizonY;
        const int r = shape.radius;
        MilkyWay::Band band = {};
        band.cx = static_cast<float>( x0 );
        band.cy = static_cast<float>( y0 );
        band.radius = static_cast<float>( shape.x1 );
        band.hand = static_cast<float>( shape.width + 180 );
        const int inner = ( shape.x1 - s_bandWidth / 2 ) * ( shape.x1 - s_bandWidth / 2 );
        const int outer = ( shape.x1 + s_bandWidth / 2 ) * ( shape.x1 + s_bandWidth / 2 );
        const int grid = shape.y1 != 0 ? 2 : 4;
        const int firstRow = ( clipY - r > bandTop ? clipY - r : bandTop );
        const int endRow = ( clipY < bandTop + rows ? clipY : bandTop + rows );
        for ( int y = firstRow; y < endRow; ++y ) {
            if ( y % grid != 0 ) {
                continue;
            }
            // The screen's grid (x a multiple of `grid`), so that the dots stay still.
            for ( int x = ( clipX - r ) / grid * grid; x <= clipX + r; x += grid ) {
                const int d = ( x - x0 ) * ( x - x0 ) + ( y - y0 ) * ( y - y0 );
                if ( d >= inner && d <= outer && MilkyWay::drawn( band, static_cast<float>( x ), static_cast<float>( y ),
                                                                  static_cast<float>( clipX ), static_cast<float>( clipY ),
                                                                  static_cast<float>( r ) ) ) {
                    putPixel( pixels, bandTop, rows, left, width, x, y, colour );
                }
            }
        }
        break;
    }
    case AlwaysOn::DialBandShape: {
        const int dialX = shiftX + FaceConfig::CentreX;
        const int dialY = shiftY + s_orbitY;
        MilkyWay::DialBand band = {};
        band.cx = static_cast<float>( x0 );
        band.cy = static_cast<float>( y0 );
        band.radius = MilkyWay::DialRadius;
        band.angle = shape.width * 2.0f;
        band.strength = shape.radius / 255.0f;
        band.centreUp = shape.y1 != 0;
        band.shown = true;
        // x1: the arcs' scale of a wide page in thousandths (MilkyWay::dialFade).
        const float scale = shape.x1 / 1000.0f;
        const int reach = static_cast<int>( 147 * scale );
        const int firstRow = ( dialY - reach > bandTop ? dialY - reach : bandTop );
        const int endRow = ( dialY + reach + 1 < bandTop + rows ? dialY + reach + 1 : bandTop + rows );
        // On the screen's even grid: every even pixel where the band is strong, every fourth in
        // each direction where it fades, none near the clock.
        for ( int y = firstRow + ( firstRow & 1 ); y < endRow; y += 2 ) {
            for ( int x = ( dialX - reach ) & ~1; x <= dialX + reach; x += 2 ) {
                const float fade = MilkyWay::dialFade( band, static_cast<float>( x ), static_cast<float>( y ),
                                                       static_cast<float>( dialX ), static_cast<float>( dialY ), scale );
                if ( fade >= 0.66f || ( fade >= 0.3f && x % 4 == 0 && y % 4 == 0 ) ) {
                    putPixel( pixels, bandTop, rows, left, width, x, y, colour );
                }
            }
        }
        break;
    }
    default:
        break;
    }
}

// Draws the rectangle (even position and size) band by band: black, with the face's bitmaps and
// shapes moved by (shiftX, shiftY) and the corner gauges where they fall into it.
static void render( Panel &panel, const AlwaysOn::Face &face, int shiftX, int shiftY, int left, int top, int width,
                    int height, const Corners::Gauge *gauges )
{
    uint16_t *pixels = Panel::buffer();
    const int bandRows = ( Panel::BufferPixels / width ) & ~1;
    for ( int bandTop = top; bandTop < top + height; bandTop += bandRows ) {
        const int rows = ( top + height - bandTop < bandRows ) ? top + height - bandTop : bandRows;
        memset( pixels, 0, sizeof( uint16_t ) * rows * width );
        for ( int i = 0; i < face.count; ++i ) {
            const AlwaysOn::Sprite &sprite = face.sprites[i];
            if ( sprite.colour != AlwaysOn::Black ) {
                drawGlyph( pixels, bandTop, rows, left, width, *sprite.glyph, shiftX + sprite.x, shiftY + sprite.y,
                           colourOf( sprite.colour ), sprite.colour == AlwaysOn::Grey );
            }
        }
        for ( int i = 0; i < face.shapeCount; ++i ) {
            drawShape( pixels, bandTop, rows, left, width, face, face.shapes[i], shiftX, shiftY );
        }
        for ( int i = 0; i < face.count; ++i ) {
            const AlwaysOn::Sprite &sprite = face.sprites[i];
            if ( sprite.colour == AlwaysOn::Black ) {
                drawGlyph( pixels, bandTop, rows, left, width, *sprite.glyph, shiftX + sprite.x, shiftY + sprite.y, 0 );
            }
        }
        for ( int row = bandTop; row < bandTop + rows; ++row ) {
            if ( row >= s_cornerBox && row < Panel::HEIGHT - s_cornerBox ) {
                continue;
            }
            uint16_t *line = pixels + ( row - bandTop ) * width;
            for ( int x = left; x < left + width; ++x ) {
                if ( x >= s_cornerBox && x < Panel::WIDTH - s_cornerBox ) {
                    continue;
                }
                const uint16_t colour = ringPixel( gauges, x, row );
                if ( colour != 0 ) {
                    line[x - left] = colour;
                }
            }
        }
        panel.draw( left, bandTop, width, rows, pixels );
    }
}

// The corner box of gauge `corner` on the screen.
static void cornerBox( int corner, int &x, int &y )
{
    x = ( corner == Corners::TopLeft || corner == Corners::BottomLeft ) ? 0 : Panel::WIDTH - s_cornerBox;
    y = ( corner == Corners::TopLeft || corner == Corners::TopRight ) ? 0 : Panel::HEIGHT - s_cornerBox;
}

#if CONFIG_WATCH_AOD_CYCLE_MIN > 0
int AlwaysOn::cycleStyle( uint32_t seconds )
{
    // Blank for an hour, then the face and the blank face in turn. Run V's result (no visible cost
    // of lit pixels) does not depend on what the face shows.
    const uint32_t settleS = 3600;
    if ( seconds < settleS ) {
        return -1;
    }
    return ( ( seconds - settleS ) / ( CONFIG_WATCH_AOD_CYCLE_MIN * 60 ) ) % 2 == 0 ? 0 : -1;
}
#endif

// The chosen corner gauges at `utcNow` (local time `offsetMinutes` ahead); the second gauge stays
// empty on this face.
static void computeGauges( const AlwaysOn::Look &look, int64_t utcNow, int offsetMinutes, int batteryPercent,
                           bool charging, int offLeft, Corners::Gauge gauges[Corners::CornerCount] )
{
    Corners::Context context = {};
    const int64_t local = utcNow + static_cast<int64_t>( offsetMinutes ) * 60;
    const int today = Dates::dayOf( local );
    context.timeoutLeft = offLeft;
    context.tide = look.table.tide( utcNow, look.tide );
    if ( look.table.cycleStart > 0 ) {
        context.cycleDay = today - look.table.cycleStart + 1;
        context.cycleLength = look.table.cycleLength;
    }
    context.now = utcNow;
    context.utcOffsetMinutes = offsetMinutes;
    context.batteryPercent = batteryPercent;
    context.charging = charging;
    context.alwaysOn = true;
    Hijri::Date hijri = {};
    if ( look.skyValid && look.table.hijri( today, utcNow, hijri, context.hijriSecond ) ) {
        context.hijriDay = hijri.day;
    }
    for ( int i = 0; i < Corners::CornerCount; ++i ) {
        if ( look.gauges[i] == FaceConfig::SunAltitudeGauge && look.skyValid && !context.sunAltitudeValid ) {
            context.sunAltitude = Astronomy::sunPosition( utcNow, look.observer ).altitude;
            context.sunAltitudeValid = true;
        }
        context.counterDays[i] = look.table.counterDays[i];
        context.counterSavedDays[i] = look.table.counterSavedDays[i];
        context.counterValid[i] = look.table.counterNames[i][0] != '\0';
    }
    CornerNews::fill( look.news, utcNow, context );
    Corners::compute( look.corners, context, look.gauges, look.gaugeParameters, gauges );
}

#if CONFIG_WATCH_DEV_LOGGING
void AlwaysOn::capture( const Look &look, int page, bool timeSet, int minuteOfDay, bool printed )
{
    const Rtc::DateTime time = { 2026, 6, 21, static_cast<uint8_t>( minuteOfDay / 60 ), static_cast<uint8_t>( minuteOfDay % 60 ), 0 };
    const int64_t utcNow = static_cast<int64_t>( Dates::dayNumber( 2026, 6, 21 ) ) * 86400 + ( minuteOfDay - 180 ) * 60;
    const int64_t start = esp_timer_get_time();
    const Face &face = layout( look, time, utcNow, 92, timeSet );
    const int64_t placed = esp_timer_get_time();
    // The chosen gauges at the scene's moment, the battery at 92 %.
    Corners::Gauge gauges[Corners::CornerCount] = {};
    computeGauges( look, utcNow, 180, 92, false, 1000, gauges );
    // The scene is in daylight: red only when forced ("I 1").
    s_drawRed = look.nightMode == NightForced;
    // What a minute wake computes, without the panel (not opened, it draws nothing), and how full
    // the lists are: a part past their end is not drawn.
    const int64_t drawn = esp_timer_get_time();
    Panel closed;
    render( closed, face, 0, 0, face.left, face.top, face.width, face.height, gauges );
    printf( "Always-on face: %d of %d sprites, %d of %d shapes, %d of %d points, placed in %d us, drawn in %d us\n", face.count,
            MaxSprites, face.shapeCount, MaxShapes, face.pointCount, MaxPoints, static_cast<int>( placed - start ),
            static_cast<int>( esp_timer_get_time() - drawn ) );
    if ( !printed ) {
        return;
    }
    Panel panel;
    panel.record();
    printf( "SHOT BEGIN -1 %d %d always-on-%d\n", Panel::WIDTH, Panel::HEIGHT, page );
    panel.clear();
    render( panel, face, 0, 0, face.left, face.top, face.width, face.height, gauges );
    for ( int i = 0; i < Corners::CornerCount; ++i ) {
        int x = 0;
        int y = 0;
        cornerBox( i, x, y );
        render( panel, face, 0, 0, x, y, s_cornerBox, s_cornerBox, gauges );
    }
    printf( "SHOT END\n" );
    fflush( stdout );
}
#endif

// The next update() draws the whole face again.
static void forgetDrawing()
{
    s_screenCleared = false;
    s_drawnWidth = 0;
    s_drawnHeight = 0;
    for ( int i = 0; i < Corners::CornerCount; ++i ) {
        s_drawnGauges[i][2] = -1;
    }
}

void AlwaysOn::begin( const Look &look )
{
    s_active = true;
    s_panelAsleep = false;
    s_failedMinutes = 0;
    s_minutes = 0;
    s_lastMinute = -1;
    s_look = look;
    forgetDrawing();
}

void AlwaysOn::panelSlept()
{
    s_panelAsleep = true;
    forgetDrawing();
}

void AlwaysOn::end()
{
    s_active = false;
}

bool AlwaysOn::isActive() const
{
    return s_active;
}

int AlwaysOn::minutes() const
{
    return s_minutes;
}

uint64_t AlwaysOn::update( const Rtc::DateTime &time, int64_t utcNow, bool timeRead, bool timeSet, int batteryPercent,
                           bool charging, int offLeft, int lookBrightness )
{
    // A failed or corrupt read must not turn into a long sleep: try again in a minute.
    if ( !timeRead || time.hour > 23 || time.minute > 59 || time.second > 59 || !dateValid( time ) ) {
        if ( ++s_failedMinutes >= s_maxFailedMinutes ) {
            s_active = false;
            return 0;
        }
        return s_retryUs;
    }
    s_failedMinutes = 0;

    // A wake up to 2 s early (RC timer drift) already shows the coming minute, with its date
    // (just before midnight, the next day's).
    Rtc::DateTime shown = time;
    int64_t shownUtc = utcNow;
    int secondsToNext = 60 - time.second;
    if ( time.second >= 58 ) {
        shown = Rtc::addMinutes( time, 1 );
        shown.second = 0;
        shownUtc = utcNow + secondsToNext;
        secondsToNext += 60;
    }
    const int minuteOfDay = shown.hour * 60 + shown.minute;

    Panel panel;
    if ( !( s_panelAsleep ? panel.openFromStandby() : panel.open() ) ) {
        s_active = false;
        return 0;
    }
    s_panelAsleep = false;
    // A new local day (always-on past midnight): the slots' events of today and tomorrow, and the Sun's and
    // the Moon's for the gauges, the arcs and the time faces, without the whole sky day.
    if ( s_look.skyValid ) {
        const int day = Dates::dayNumber( shown.year, shown.month, shown.day );
        const int64_t localSeconds = static_cast<int64_t>( day ) * 86400 + shown.hour * 3600 + shown.minute * 60;
        const int offsetMinutes = static_cast<int>( ( localSeconds - shownUtc ) / 60 );
        if ( s_look.table.follow( day, offsetMinutes, s_look.observer, s_look.ishaAngle ) ) {
            const int64_t start = esp_timer_get_time();
            const Sky::Day sky = Sky::computeBodies( day, offsetMinutes, s_look.observer, s_look.ishaAngle );
            s_look.corners = Corners::fromSky( sky );
            s_look.moonPercent = s_look.corners.moonPercent;
            s_look.waxing = s_look.corners.waxing;
            s_look.equationOfTime = sky.equationOfTime;
            const int ms = static_cast<int>( ( esp_timer_get_time() - start ) / 1000 );
            ESP_LOGI( TAG, "New day: the Sun and the Moon computed in %d ms, main stack %u bytes never used", ms,
                      static_cast<unsigned>( uxTaskGetStackHighWaterMark( nullptr ) ) );
        }
    }
    if ( s_look.tonight != nullptr && s_look.weather != nullptr ) {
        Tonight::follow( s_look.tonight->night, shownUtc, s_look.observer );
    }
    const Look &look = s_look;
    Corners::Gauge gauges[Corners::CornerCount] = {};
    const int shownDay = Dates::dayNumber( shown.year, shown.month, shown.day );
    const int64_t shownLocal = static_cast<int64_t>( shownDay ) * 86400 + shown.hour * 3600 + shown.minute * 60;
    computeGauges( look, shownUtc, static_cast<int>( ( shownLocal - shownUtc ) / 60 ), batteryPercent, charging, offLeft, gauges );
    // The day level from sunrise to sunset, else the night level (whatever the corners show).
    const int faceBrightness = Corners::night( look.corners, shownUtc ) ? look.nightBrightness : look.dayBrightness;
    const int brightness = lookBrightness > 0 ? lookBrightness : faceBrightness;
    s_drawRed = look.nightMode == NightForced ||
                ( look.nightMode != 0 && look.skyValid && Corners::dark( look.corners, shownUtc ) );
    if ( s_drawRed != s_drawnRed ) {
        for ( int i = 0; i < Corners::CornerCount; ++i ) {
            s_drawnGauges[i][2] = -1;
        }
        s_drawnRed = s_drawRed;
    }
    if ( !s_screenCleared ) {
        // Dim first: the panel still runs at the active-mode brightness.
        panel.setBrightness( brightness );
        if ( s_idleMode ) {
            panel.setIdleMode();
        }
        panel.clear();
        s_screenCleared = true;
    } else if ( lookBrightness > 0 ) {
        // Before the drawing, so that a look is answered at once.
        panel.setBrightness( brightness );
    }

    const Face &face = layout( look, shown, shownUtc, batteryPercent, timeSet );
#if CONFIG_WATCH_AOD_CYCLE_MIN > 0
    // System time runs from power-on through deep sleep, as in the battery samples.
    timeval now = {};
    gettimeofday( &now, nullptr );
    if ( cycleStyle( static_cast<uint32_t>( now.tv_sec ) ) < 0 ) {
        // Battery run V: cleared like any other face, with nothing drawn.
        Face &cleared = const_cast<Face &>( face );
        cleared.count = 0;
        cleared.shapeCount = 0;
    }
#endif
    // Burn-in: the face moves within +-s_shift pixels, one step per minute.
    const int shiftX = ( minuteOfDay % 5 - 2 ) * s_shift / 2;
    const int shiftY = ( ( minuteOfDay / 5 ) % 5 - 2 ) * s_shift / 2;
    const int faceX = face.left + shiftX;
    const int faceY = face.top + shiftY;
    // One rectangle covers the old face and the new one, so that the old one is cleared too.
    int left = faceX;
    int top = faceY;
    int right = faceX + face.width;
    int bottom = faceY + face.height;
    if ( s_drawnWidth > 0 ) {
        left = s_drawnX < left ? s_drawnX : left;
        top = s_drawnY < top ? s_drawnY : top;
        right = s_drawnX + s_drawnWidth > right ? s_drawnX + s_drawnWidth : right;
        bottom = s_drawnY + s_drawnHeight > bottom ? s_drawnY + s_drawnHeight : bottom;
    }
    render( panel, face, shiftX, shiftY, left, top, right - left, bottom - top, gauges );
    s_drawnX = faceX;
    s_drawnY = faceY;
    s_drawnWidth = face.width;
    s_drawnHeight = face.height;
    // The corners stay in place (no burn-in shift: they lie against the edge); one is drawn again
    // when its gauge changed by a pixel.
    for ( int i = 0; i < Corners::CornerCount; ++i ) {
        const int drawn[4] = { gauges[i].start * s_gaugePixels / 1000, gauges[i].end * s_gaugePixels / 1000,
                               gauges[i].kind, gauges[i].charging ? 1 : 0 };
        if ( drawn[0] == s_drawnGauges[i][0] && drawn[1] == s_drawnGauges[i][1] && drawn[2] == s_drawnGauges[i][2] &&
             drawn[3] == s_drawnGauges[i][3] ) {
            continue;
        }
        int x = 0;
        int y = 0;
        cornerBox( i, x, y );
        render( panel, face, shiftX, shiftY, x, y, s_cornerBox, s_cornerBox, gauges );
        for ( int k = 0; k < 4; ++k ) {
            s_drawnGauges[i][k] = drawn[k];
        }
    }
    // A look draws the minute again.
    s_minutes += minuteOfDay != s_lastMinute ? 1 : 0;
    s_lastMinute = minuteOfDay;
    // The brightness command is sent after the drawing has finished.
    panel.setBrightness( brightness );
    Panel::holdPins();

    // Land just after the minute changes; the RTC read on the next wake corrects any drift.
    return static_cast<uint64_t>( secondsToNext ) * 1000 * 1000 + 100 * 1000;
}
