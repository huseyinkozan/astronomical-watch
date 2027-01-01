#include "FacePage.h"
#include "KpSymbol.h"
#include "PageDraw.h"
#include "SkyNewsPages.h"
#include "StarSymbol.h"
#include "WeatherPages.h"
#include "WeatherSymbol.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "Styles.h"
#include "Dates.h"
#include "FaceTable.h"
#include "Fonts.h"
#include "Language.h"
#include "AlarmIcons.h"
#include "AnalogClock.h"
#include "Constellations.h"
#include "Earth.h"
#include "MilkyWay.h"
#include "Panel.h"
#include "SevenSegment.h"

static const lv_color_t s_grey = LV_COLOR_MAKE( 0xA0, 0xA0, 0xA0 );
static const lv_color_t s_amber = LV_COLOR_MAKE( 0xFF, 0xB0, 0x40 );
static const lv_color_t s_notchOff = LV_COLOR_MAKE( 0x40, 0x40, 0x40 );
static const lv_color_t s_wifiOn = LV_COLOR_MAKE( 0xA0, 0xC8, 0xFF );
static const lv_color_t s_wifiWaiting = LV_COLOR_MAKE( 0x38, 0x58, 0x90 );
static const lv_color_t s_red = LV_COLOR_MAKE( 0xFF, 0x40, 0x30 );
static const lv_color_t s_moonDark = LV_COLOR_MAKE( 0x30, 0x30, 0x38 );
static const int s_weatherSize = 72;  // the weather icon with its text
static const lv_color_t s_moonLit = LV_COLOR_MAKE( 0xE6, 0xE8, 0xF0 );
static const uint32_t s_slideMs = 250;

// The Earth's picture (drawEarth).
static uint8_t *s_earth = nullptr;

static void freeEarth()
{
    free( s_earth );
    s_earth = nullptr;
}


// The arc templates (the mock-up's places, docs/superpowers/plans/2026-11-18-face-templates-phase3.md):
// the orbits around the centre, the paths over the horizon.
static const float s_orbitRadius[2] = { 150, 122 };  // the Sun, the Moon
static const int s_horizonY = FaceConfig::HorizonY;
static const int s_horizonLeft = 40;
static const float s_pathRadius[2] = { 150, 105 };
static const float s_bandClip = 160;  // the band shows inside this half disc
static const int s_bandWidth = 16;
static const lv_color_t s_band = LV_COLOR_MAKE( 0x96, 0xAA, 0xFF );
static const lv_color_t s_sunDim = LV_COLOR_MAKE( 0x60, 0x44, 0x1A );
static const lv_color_t s_moonDim = LV_COLOR_MAKE( 0x50, 0x54, 0x60 );
static const lv_color_t s_horizon = LV_COLOR_MAKE( 0x60, 0x60, 0x60 );
static const int s_skyMoonSize = 25;

// The planets between the Sun's and the Moon's arcs, drawn in this order, the largest first, so
// that a small one stays visible on a large one; colours as the planets page, radii only to tell
// them apart (docs/superpowers/specs/2026-11-19-planets-design.md).
struct PlanetDot
{
    Planets::Body body;
    uint32_t colour;
    int radius;
};
static const PlanetDot s_planetDots[] = {
    { Planets::Jupiter, 0xE1BE8C, 5 }, { Planets::Venus, 0xF0E1AA, 4 },  { Planets::Saturn, 0xDCBE6E, 4 },
    { Planets::Mercury, 0xAAAAAA, 3 }, { Planets::Mars, 0xE65A3C, 3 },   { Planets::Uranus, 0x96D7E1, 2 },
    { Planets::Neptune, 0x8C78FF, 2 },
};
static const float s_planetOrbitRadius = 136;  // between the Sun's 150 and the Moon's 122
static const float s_planetPathRadius = 127;   // between 150 and 105

static const int s_moonSize = 37;
static const int s_dialMargin = 8;  // around the analog dial, for the marks' and hands' ends and its background
// The page's background: a rounded rectangle inside the corner gauges.
static const int s_backgroundInset = 14;
static const int s_backgroundCorner = 108;
static const int s_weekdayRadius = 20;
static const int s_weekdayWidth = 4;
static const float s_notchGap = 8;  // degrees between two notches

static void centreAt( lv_obj_t *object, int x, int y )
{
    lv_obj_align( object, LV_ALIGN_CENTER, x - Panel::WIDTH / 2, y - Panel::HEIGHT / 2 );
}

static lv_obj_t *createLabel( lv_obj_t *parent, const lv_font_t *font, lv_color_t colour )
{
    lv_obj_t *label = lv_label_create( parent );
    Styles::text( label, font, colour );
    Styles::centred( label );
    lv_label_set_text( label, "" );
    return label;
}

static lv_obj_t *createBox( lv_obj_t *parent, int width, int height )
{
    lv_obj_t *box = lv_obj_create( parent );
    lv_obj_remove_style_all( box );
    lv_obj_set_size( box, width, height );
    lv_obj_set_clickable( box, false );
    lv_obj_set_scrollable( box, false );
    return box;
}

static void boxCentre( lv_obj_t *box, int32_t &cx, int32_t &cy )
{
    lv_area_t area;
    lv_obj_get_coords( box, &area );
    cx = ( area.x1 + area.x2 + 1 ) / 2;
    cy = ( area.y1 + area.y2 + 1 ) / 2;
}

// A Moon picture's pixels: transparent outside the disc, over a page background.
static void setMoonBuffer( lv_obj_t *canvas, int size )
{
    lv_draw_buf_t *buffer = lv_draw_buf_create( size, size, LV_COLOR_FORMAT_RGB565A8, 0 );
    if ( buffer != nullptr ) {
        lv_draw_buf_clear( buffer, nullptr );
        lv_canvas_set_draw_buf( canvas, buffer );
    }
}

// A step of about 2 px at the edge of the screen; at 200 ms the owner saw it stutter.
static const uint32_t s_cometPeriodMs = 100;

// The strip of the tray's signs at the top.
static const int s_trayWidth = 240;
static const int s_trayHeight = 50;

void FacePage::build( lv_obj_t *tile )
{
    lv_timer_create( onCometTimer, s_cometPeriodMs, this );
    // Not clickable: presses and swipes go to the tile, which takes the vertical swipe.
    m_root = createBox( tile, Panel::WIDTH, Panel::HEIGHT );
    lv_obj_add_event_cb( m_root, onDrawBackground, LV_EVENT_DRAW_MAIN, this );

    // Under the clock: the arcs, and the Moon on them.
    m_arcs = createBox( m_root, Panel::WIDTH, Panel::HEIGHT );
    lv_obj_add_event_cb( m_arcs, onDrawArcs, LV_EVENT_DRAW_MAIN, this );
    m_skyMoon = lv_canvas_create( m_root );
    setMoonBuffer( m_skyMoon, s_skyMoonSize );
    lv_obj_set_hidden( m_skyMoon, true );

    // The clock objects get their size and place from the template (apply()).
    m_mono = createLabel( m_root, &jetbrains_mono_light_110, lv_color_white() );
    m_segments = createBox( m_root, 1, 1 );
    lv_obj_add_event_cb( m_segments, onDrawSegments, LV_EVENT_DRAW_MAIN, this );
    m_analog = createBox( m_root, 1, 1 );
    lv_obj_add_event_cb( m_analog, onDrawAnalog, LV_EVENT_DRAW_MAIN, this );
    m_noTime = createLabel( m_root, &jetbrains_mono_26, lv_color_white() );
    lv_obj_set_style_text_align( m_noTime, LV_TEXT_ALIGN_CENTER, 0 );
    lv_obj_set_hidden( m_noTime, true );

    for ( int i = 0; i < FaceConfig::TextSlotCount; ++i ) {
        m_texts[i] = createLabel( m_root, &jetbrains_mono_26, i == FaceConfig::TopEdge || i == FaceConfig::BottomEdge
                                                                  ? lv_color_white()
                                                                  : s_grey );
        centreAt( m_texts[i], FaceConfig::CentreX, FaceConfig::TextY[i] );
    }
    for ( int i = 0; i < 4; ++i ) {
        m_cornerTexts[i] = createLabel( m_root, &jetbrains_mono_26, lv_color_white() );
        centreAt( m_cornerTexts[i], FaceConfig::CornerX[i], FaceConfig::CornerY[i] );
    }

    m_moon = lv_canvas_create( m_root );
    setMoonBuffer( m_moon, s_moonSize );
    const int weekdaySize = 2 * s_weekdayRadius + 2;
    m_weekday = createBox( m_root, weekdaySize, weekdaySize );
    lv_obj_add_event_cb( m_weekday, onDrawWeekday, LV_EVENT_DRAW_MAIN, this );
    m_weekdayLetter = createLabel( m_weekday, &jetbrains_mono_26, lv_color_white() );
    lv_obj_center( m_weekdayLetter );
    // The ring's size: the bell and the hourglass fit inside it.
    m_timeIcon = createBox( m_root, weekdaySize, weekdaySize );
    lv_obj_add_event_cb( m_timeIcon, onDrawTimeIcon, LV_EVENT_DRAW_MAIN, this );
    m_wifiIcon = createBox( m_root, weekdaySize, weekdaySize );
    lv_obj_add_event_cb( m_wifiIcon, onDrawWifiIcon, LV_EVENT_DRAW_MAIN, this );
    m_tideIcon = createBox( m_root, weekdaySize, weekdaySize );
    lv_obj_add_event_cb( m_tideIcon, onDrawTideIcon, LV_EVENT_DRAW_MAIN, this );
    m_weatherIcon = createBox( m_root, s_weatherSize, s_weatherSize );
    lv_obj_add_event_cb( m_weatherIcon, onDrawWeatherIcon, LV_EVENT_DRAW_MAIN, this );
    m_weatherText = createLabel( m_weatherIcon, &jetbrains_mono_26, lv_color_white() );
    lv_obj_align( m_weatherText, LV_ALIGN_CENTER, 0, WeatherSymbol::CornerTextY );
    m_tonightIcon = createBox( m_root, 2 * StarSymbol::CornerRadius + 6, 2 * StarSymbol::CornerRadius + 6 );
    lv_obj_add_event_cb( m_tonightIcon, onDrawTonightIcon, LV_EVENT_DRAW_MAIN, this );
    m_kpIcon = createBox( m_root, 2 * KpSymbol::CornerRadius, 2 * KpSymbol::CornerRadius );
    lv_obj_add_event_cb( m_kpIcon, onDrawKpIcon, LV_EVENT_DRAW_MAIN, this );
    m_kpText = createLabel( m_kpIcon, &jetbrains_mono_26, lv_color_white() );
    lv_obj_center( m_kpText );
    for ( int i = 0; i < NoteCount; ++i ) {
        m_notes[i] = createBox( m_root, 2 * CornerNews::HalfSize, 2 * CornerNews::HalfSize );
        lv_obj_add_event_cb( m_notes[i], onDrawNote, LV_EVENT_DRAW_MAIN, this );
        const bool air = FaceConfig::AirIcon + i == FaceConfig::AirIcon;
        m_noteTexts[i] = createLabel( m_notes[i], air ? &jetbrains_mono_26 : &jetbrains_mono_18, lv_color_white() );
        lv_obj_align( m_noteTexts[i], LV_ALIGN_CENTER, 0, air ? CornerNews::AirTextY : CornerNews::TextY );
        m_shownNotes[i] = {};
    }
    m_tray = createBox( m_root, s_trayWidth, s_trayHeight );
    lv_obj_set_pos( m_tray, FaceConfig::CentreX - s_trayWidth / 2, 0 );
    lv_obj_add_event_cb( m_tray, onDrawTray, LV_EVENT_DRAW_MAIN, this );
    // Larger than the ring: today's mark sits outside it.
    m_cycleIcon = createBox( m_root, weekdaySize + 22, weekdaySize + 22 );
    lv_obj_add_event_cb( m_cycleIcon, onDrawCycleIcon, LV_EVENT_DRAW_MAIN, this );
    apply();
}

static void setTranslateY( void *object, int32_t y )
{
    lv_obj_set_style_translate_y( static_cast<lv_obj_t *>( object ), y, 0 );
}

void FacePage::show( const FaceConfig::Page &page, int direction )
{
    m_page = page;
    apply();
    // The new page slides in over the place of the old one, which goes at once.
    lv_anim_delete( m_root, setTranslateY );
    lv_obj_set_style_translate_y( m_root, 0, 0 );
    if ( direction != 0 ) {
        lv_anim_t animation;
        lv_anim_init( &animation );
        lv_anim_set_var( &animation, m_root );
        lv_anim_set_exec_cb( &animation, setTranslateY );
        lv_anim_set_values( &animation, direction * Panel::HEIGHT, 0 );
        lv_anim_set_duration( &animation, s_slideMs );
        lv_anim_set_path_cb( &animation, lv_anim_path_ease_out );
        lv_anim_start( &animation );
    }
}

// What the page shows apart from the texts: which clock, which corner icons where.
void FacePage::apply()
{
    if ( m_root == nullptr ) {
        return;
    }
    const FaceConfig::ClockPlace place = FaceConfig::clockPlace( m_page );
    m_place = place;
    // By FaceConfig::DigitSet.
    const lv_font_t *fonts[4] = { &jetbrains_mono_light_110, &jetbrains_mono_light_64, &jetbrains_mono_light_80,
                                  &jetbrains_mono_light_189 };
    const lv_font_t *font = fonts[place.digitSet < 4 ? place.digitSet : 0];
    lv_obj_set_style_text_font( m_mono, font, 0 );
    // Two lines: the font's line holds just the digits, so the space between the lines is the gap.
    const bool twoLines = place.digitSet == FaceConfig::TwoLineDigits;
    lv_obj_set_style_text_line_space( m_mono, twoLines ? place.digitHeight + FaceConfig::TwoLineGap - font->line_height : 0, 0 );
    lv_obj_set_style_text_align( m_mono, LV_TEXT_ALIGN_CENTER, 0 );
    centreAt( m_mono, FaceConfig::CentreX, place.centreY );
    const float digitHeight = static_cast<float>( place.digitHeight );
    if ( twoLines ) {
        lv_obj_set_size( m_segments, static_cast<int32_t>( std::ceil( SevenSegment::lineWidth( digitHeight ) ) ),
                         2 * place.digitHeight + FaceConfig::TwoLineGap );
    } else {
        lv_obj_set_size( m_segments, static_cast<int32_t>( std::ceil( SevenSegment::timeWidth( digitHeight ) ) ), place.digitHeight );
    }
    centreAt( m_segments, FaceConfig::CentreX, place.centreY );
    if ( !FaceConfig::earth( m_page ) ) {
        freeEarth();
    }
    // A time face may take the whole screen; its box has the same centre.
    const bool timeFace = FaceConfig::isTimeFace( m_page );
    const int dialSize = 2 * ( place.analogRadius + s_dialMargin );
    lv_obj_set_size( m_analog, timeFace ? Panel::WIDTH : dialSize, timeFace ? Panel::HEIGHT : dialSize );
    centreAt( m_analog, FaceConfig::CentreX, place.centreY );
    centreAt( m_noTime, FaceConfig::CentreX, place.centreY );
    lv_obj_set_hidden( m_arcs, m_page.layout != FaceConfig::FullArcs && m_page.layout != FaceConfig::HalfArcs );
    m_skyMinute = -1;
    placeSky();
    const bool digital = FaceConfig::digits( m_page );
    lv_obj_set_hidden( m_mono, !( digital && m_page.digital == FaceConfig::MonoDigits ) );
    lv_obj_set_hidden( m_segments, !( digital && m_page.digital == FaceConfig::SevenSegment ) );
    lv_obj_set_hidden( m_analog, m_page.clock != FaceConfig::AnalogClock && !timeFace );
    bool moon = false;
    bool weekday = false;
    bool timeIcon = false;
    bool wifiIcon = false;
    bool cycleIcon = false;
    bool tideIcon = false;
    bool weatherIcon = false;
    bool tonightIcon = false;
    bool kpIcon = false;
    bool notes[NoteCount] = {};
    for ( int i = 0; i < 4; ++i ) {
        const int item = m_page.items[FaceConfig::TopLeft + i];
        // One icon of each kind: the first corner that asks for it.
        if ( item == FaceConfig::MoonIcon && !moon ) {
            moon = true;
            centreAt( m_moon, FaceConfig::CornerX[i], FaceConfig::CornerY[i] );
        }
        if ( item == FaceConfig::WeekdayIcon && !weekday ) {
            weekday = true;
            centreAt( m_weekday, FaceConfig::CornerX[i], FaceConfig::CornerY[i] );
        }
        if ( FaceConfig::isTimeIcon( item ) && !timeIcon ) {
            timeIcon = true;
            centreAt( m_timeIcon, FaceConfig::CornerX[i], FaceConfig::CornerY[i] );
        }
        if ( item == FaceConfig::WifiIcon && !wifiIcon ) {
            wifiIcon = true;
            centreAt( m_wifiIcon, FaceConfig::CornerX[i], FaceConfig::CornerY[i] );
        }
        if ( item == FaceConfig::TideIcon && !tideIcon ) {
            tideIcon = true;
            centreAt( m_tideIcon, FaceConfig::CornerX[i], FaceConfig::CornerY[i] );
        }
        if ( item == FaceConfig::ObservingIcon && !tonightIcon ) {
            tonightIcon = true;
            centreAt( m_tonightIcon, FaceConfig::CornerX[i], FaceConfig::CornerY[i] );
        }
        if ( item == FaceConfig::KpIcon && !kpIcon ) {
            kpIcon = true;
            centreAt( m_kpIcon, FaceConfig::CornerX[i], FaceConfig::CornerY[i] );
        }
        const int note = item - FaceConfig::AirIcon;
        if ( note >= 0 && note < NoteCount && !notes[note] ) {
            notes[note] = true;
            centreAt( m_notes[note], FaceConfig::CornerX[i], FaceConfig::CornerY[i] );
        }
        if ( item == FaceConfig::WeatherIcon && !weatherIcon ) {
            weatherIcon = true;
            centreAt( m_weatherIcon, FaceConfig::CornerX[i], FaceConfig::CornerY[i] );
        }
        if ( item == FaceConfig::CycleIcon && !cycleIcon ) {
            cycleIcon = true;
            centreAt( m_cycleIcon, FaceConfig::CornerX[i], FaceConfig::CornerY[i] );
        }
        // The altitudes in the colour of their body (the font has no sun or moon sign).
        lv_color_t colour = lv_color_white();
        if ( item == FaceConfig::SunAltitudeCorner ) {
            colour = s_amber;
        } else if ( item == FaceConfig::MoonAltitudeCorner ) {
            colour = s_moonLit;
        }
        lv_obj_set_style_text_color( m_cornerTexts[i], colour, 0 );
    }
    // The emergency card in red, as its part's title; the other texts in their slot's colour.
    for ( int i = 0; i < FaceConfig::TextSlotCount; ++i ) {
        const bool edge = i == FaceConfig::TopEdge || i == FaceConfig::BottomEdge;
        const lv_color_t colour = m_page.items[i] == FaceConfig::EmergencyText ? s_red : ( edge ? lv_color_white() : s_grey );
        lv_obj_set_style_text_color( m_texts[i], colour, 0 );
    }
    lv_obj_set_hidden( m_moon, !moon );
    lv_obj_set_hidden( m_weekday, !weekday );
    lv_obj_set_hidden( m_timeIcon, !timeIcon );
    lv_obj_set_hidden( m_wifiIcon, !wifiIcon );
    lv_obj_set_hidden( m_cycleIcon, !cycleIcon );
    lv_obj_set_hidden( m_tideIcon, !tideIcon );
    lv_obj_set_hidden( m_weatherIcon, !weatherIcon );
    lv_obj_set_hidden( m_tonightIcon, !tonightIcon );
    lv_obj_set_hidden( m_kpIcon, !kpIcon );
    for ( int i = 0; i < NoteCount; ++i ) {
        lv_obj_set_hidden( m_notes[i], !notes[i] );
    }
    // The clock and the texts again for the new page.
    m_hour = -1;
    update( m_inputs );
}

// Draws a part of the dial again: left, top, right, bottom around its centre.
void FacePage::invalidateDial( const int box[4] )
{
    int32_t cx = 0;
    int32_t cy = 0;
    boxCentre( m_analog, cx, cy );
    const lv_area_t area = { cx + box[0], cy + box[1], cx + box[2], cy + box[3] };
    lv_obj_invalidate_area( m_analog, &area );
}

// update() brings whole seconds, up to one late: the comet runs on LVGL's clock and is put back between
// this second and the next when it leaves them.
void FacePage::followSecond( int second )
{
    const uint32_t tick = lv_tick_get();
    int32_t ahead = static_cast<int32_t>( ( tick - m_minuteTick ) % 60000 ) - second * 1000;
    ahead += ahead < -30000 ? 60000 : ( ahead >= 30000 ? -60000 : 0 );
    if ( ahead < 0 ) {
        m_minuteTick = tick - second * 1000;
    } else if ( ahead > 999 ) {
        m_minuteTick = tick - second * 1000 - 999;
    }
}

float FacePage::cometSecond() const
{
    return static_cast<float>( ( lv_tick_get() - m_minuteTick ) % 60000 ) / 1000;
}

// Moves the comet of the Spiral and the Tower while the face is on the screen.
void FacePage::onCometTimer( lv_timer_t *timer )
{
    FacePage *face = static_cast<FacePage *>( lv_timer_get_user_data( timer ) );
    int box[4] = {};
    if ( face->m_hour < 0 || !face->secondsHand() || !lv_obj_is_visible( face->m_analog ) ||
         !TimeFaces::cometBox( face->m_page, face->m_place.analogRadius, face->cometSecond(), box ) ) {
        return;
    }
    face->invalidateDial( box );
}

void FacePage::update( const FaceText::Inputs &inputs )
{
    const bool alarmsChanged = memcmp( &inputs.alarms, &m_inputs.alarms, sizeof( inputs.alarms ) ) != 0;
    const bool wifiChanged = inputs.wifiOn != m_inputs.wifiOn || inputs.internetSet != m_inputs.internetSet ||
                             inputs.internetProblem != m_inputs.internetProblem;
    m_inputs = inputs;
    if ( alarmsChanged && m_root != nullptr ) {
        lv_obj_invalidate( m_timeIcon );
    }
    if ( wifiChanged && m_root != nullptr ) {
        lv_obj_invalidate( m_wifiIcon );
    }
    if ( m_root != nullptr && inputs.table != nullptr ) {
        // Every value the icon draws: an edited period changes its days, not only its start.
        const FaceTable &t = *inputs.table;
        int64_t key = static_cast<int64_t>( t.cycleStart ) * 32 + inputs.day;
        key = ( key * 512 + t.cycleLength ) * 64 + t.cyclePeriod;
        key = ( ( key * 128 + t.fertileFirst ) * 128 + t.fertileLast ) * 2 + ( inputs.cycleColour ? 1 : 0 );
        if ( key != m_cycleKey ) {
            m_cycleKey = key;
            lv_obj_invalidate( m_cycleIcon );
        }
        const Tide::State tide = inputs.table->tide( inputs.now, inputs.tide );
        const int tideKey = tide.valid ? tide.level / 10 : -1;
        if ( tideKey != m_tideKey ) {
            m_tideKey = tideKey;
            lv_obj_invalidate( m_tideIcon );
        }
    }
    if ( m_root == nullptr ) {
        return;
    }
    const int weatherHour = inputs.weather != nullptr ? inputs.weather->hourAt( inputs.now ) : -1;
    char degrees[8] = "";
    int weatherKey = -1;
    if ( weatherHour >= 0 ) {
        const Weather::Hour &hour = inputs.weather->hours[weatherHour];
        weatherKey = hour.kind * 2 + ( hour.night ? 1 : 0 );
        snprintf( degrees, sizeof( degrees ), "%d°", Weather::wholeDegrees( hour.temperature ) );
    }
    if ( weatherKey != m_weatherKey ) {
        m_weatherKey = weatherKey;
        lv_obj_invalidate( m_weatherIcon );
    }
    if ( inputs.tonight != m_tonight ) {
        m_tonight = inputs.tonight;
        lv_obj_invalidate( m_tonightIcon );
    }
    if ( inputs.kp != m_kp ) {
        m_kp = inputs.kp;
        const bool known = m_kp != SpaceWeather::Unknown;
        lv_label_set_text_fmt( m_kpText, known ? "%d" : "", m_kp );
        lv_obj_set_style_text_color( m_kpText, lv_color_hex( SkyNewsPages::kpColour( m_kp ) ), 0 );
        lv_obj_invalidate( m_kpIcon );
    }
    if ( strcmp( lv_label_get_text( m_weatherText ), degrees ) != 0 ) {
        lv_label_set_text( m_weatherText, degrees );
    }
    updateNotes();
    const bool timeValid = inputs.timeValid;
    followSecond( inputs.second );
    // Without a valid time (the clock never set, as after the battery was unplugged) the clock
    // shows dashes, so that the face does not look stuck.
    if ( !timeValid || inputs.hour != m_hour || inputs.minute != m_minute ) {
        setMonoText( timeValid ? inputs.hour : -1, inputs.minute );
    }
    if ( timeValid != ( m_hour >= 0 ) || inputs.hour != m_hour || inputs.minute != m_minute ) {
        lv_obj_invalidate( m_segments );
        lv_obj_invalidate( m_analog );
    } else if ( secondsHand() && inputs.second != m_second ) {
        int box[4] = {};
        // The box covers a step of one second: after a jump (the clock set) all is drawn again. The comet moves in
        // onCometTimer().
        if ( !FaceConfig::isTimeFace( m_page ) || inputs.second != m_second + 1 ) {
            lv_obj_invalidate( m_analog );
        } else if ( TimeFaces::secondsBox( m_page, m_place.analogRadius, inputs.second, box ) ) {
            invalidateDial( box );
        }
    }
    m_hour = timeValid ? inputs.hour : -1;
    m_minute = timeValid ? inputs.minute : -1;
    m_second = timeValid ? inputs.second : -1;
    if ( inputs.now / 60 != m_stationMinute || memcmp( inputs.news.stations, m_stationOrbits, sizeof( m_stationOrbits ) ) != 0 || inputs.comet != m_cometShown ) {
        m_stationMinute = inputs.now / 60;
        memcpy( m_stationOrbits, inputs.news.stations, sizeof( m_stationOrbits ) );
        TimeFaces::setStations( m_stations, inputs.news.stations, inputs.now );
        m_cometShown = inputs.comet;
        m_brightComet = TimeFaces::cometAt( inputs.comet, inputs.now, m_observer.longitude );
    }
    const TimeFaces::Input dial = dialInput();
    const bool timeFace = FaceConfig::isTimeFace( m_page );
    const bool dialShown = timeValid && ( !timeFace || TimeFaces::ready( m_page, dial ) );
    const char *note = timeValid ? Language::text( Language::SetLocation ) : "--:--";
    if ( strcmp( lv_label_get_text( m_noTime ), note ) != 0 ) {
        lv_label_set_text( m_noTime, note );
    }
    lv_obj_set_hidden( m_noTime, dialShown || FaceConfig::digits( m_page ) || m_page.clock == FaceConfig::NoClock );
    char dialText[24];
    TimeFaces::dialTime( m_page, dial, dialText, sizeof( dialText ) );
    FaceText::Inputs shown = inputs;
    shown.dialText = dialText;
    shown.corners = &m_corners;

    Tray::Sign signs[Tray::MaxSigns] = {};
    int signCount = Tray::list( inputs.tray, m_page, inputs.now, signs );
    int letters = 0;

    char text[64];
    const int advance = lv_font_get_glyph_width( &jetbrains_mono_26, 'M', 0 );
    for ( int i = 0; i < FaceConfig::TextSlotCount; ++i ) {
        const int width = FaceConfig::textWidth( m_page, i );
        FaceText::text( static_cast<FaceConfig::TextItem>( m_page.items[i] ), m_page.parameters[i], shown, text,
                        sizeof( text ), i == FaceConfig::TopEdge && signCount > 0 ? Tray::MostLetters : width / advance );
        if ( i == FaceConfig::TopEdge ) {
            signCount = Tray::fit( text, sizeof( text ), signCount, letters );
        }
        // Cut to whole characters: a slot text never runs into the corner gauges. A space left
        // at the end would move the centred text aside.
        int bytes = FaceText::fit( text, advance, width );
        while ( bytes > 0 && text[bytes - 1] == ' ' ) {
            --bytes;
        }
        text[bytes] = '\0';
        if ( strcmp( lv_label_get_text( m_texts[i] ), text ) != 0 ) {
            lv_label_set_text( m_texts[i], text );
        }
    }
    if ( signCount != m_signCount || letters != m_signLetters || memcmp( signs, m_signs, sizeof( signs ) ) != 0 ) {
        memcpy( m_signs, signs, sizeof( signs ) );
        m_signCount = signCount;
        m_signLetters = letters;
        lv_obj_invalidate( m_tray );
    }
    for ( int i = 0; i < 4; ++i ) {
        FaceText::corner( static_cast<FaceConfig::CornerItem>( m_page.items[FaceConfig::TopLeft + i] ), inputs, text,
                          sizeof( text ) );
        if ( strcmp( lv_label_get_text( m_cornerTexts[i] ), text ) != 0 ) {
            lv_label_set_text( m_cornerTexts[i], text );
        }
    }
    const int weekday = timeValid ? inputs.weekday : -1;
    if ( weekday != m_weekdayShown ) {
        m_weekdayShown = weekday;
        if ( weekday < 0 ) {
            lv_label_set_text( m_weekdayLetter, "" );
        } else {
            // The first letter of the short name ("Ç" of "Çar" is two bytes).
            const char *name = Language::shortDay( weekday );
            const int bytes = FaceText::fit( name, 1, 1 );
            snprintf( text, sizeof( text ), "%.*s", bytes, name );
            lv_label_set_text( m_weekdayLetter, text );
        }
        lv_obj_invalidate( m_weekday );
    }
}

void FacePage::setMoon( int percent, bool waxing )
{
    if ( m_moonPainted && percent == m_moonPercent && waxing == m_waxing ) {
        return;
    }
    m_moonPercent = percent;
    m_waxing = waxing;
    paintMoon();
}

// A moon of `size` pixels into `canvas`: the lit part in pale white, the dark part dim, the
// terminator half an ellipse; 4 x 4 samples per pixel smooth the edges.
static void paintMoonCanvas( lv_obj_t *canvas, int size, int percent, bool waxing )
{
    lv_draw_buf_t *buffer = lv_canvas_get_draw_buf( canvas );
    if ( buffer == nullptr ) {
        return;
    }
    // LVGL's RGB565A8: the colours of all rows, then a byte of opacity per pixel (lv_canvas_set_px
    // does not know it).
    const int stride = buffer->header.stride;
    uint8_t *opacity = buffer->data + stride * size;
    const double radius = size / 2.0 - 1;
    const double centre = size / 2.0;
    const double fraction = percent / 100.0;
    for ( int y = 0; y < size; ++y ) {
        for ( int x = 0; x < size; ++x ) {
            int litSamples = 0;
            int darkSamples = 0;
            for ( int sy = 0; sy < 4; ++sy ) {
                for ( int sx = 0; sx < 4; ++sx ) {
                    const double dx = x + ( sx + 0.5 ) / 4 - centre;
                    const double dy = y + ( sy + 0.5 ) / 4 - centre;
                    if ( dx * dx + dy * dy > radius * radius ) {
                        continue;
                    }
                    const double half = std::sqrt( radius * radius - dy * dy );
                    const double terminator = half * ( 1 - 2 * fraction );
                    if ( waxing ? dx >= terminator : -dx >= terminator ) {
                        ++litSamples;
                    } else {
                        ++darkSamples;
                    }
                }
            }
            const int samples = litSamples + darkSamples;
            const lv_color_t colour = samples > 0 ? lv_color_mix( s_moonLit, s_moonDark, static_cast<uint8_t>( litSamples * 255 / samples ) ) : s_moonDark;
            reinterpret_cast<uint16_t *>( buffer->data + y * stride )[x] = lv_color_to_u16( colour );
            opacity[y * stride / 2 + x] = static_cast<uint8_t>( samples * 255 / 16 );
        }
    }
    lv_obj_invalidate( canvas );
}

void FacePage::paintMoon()
{
    if ( m_moon == nullptr || m_moonPercent < 0 ) {
        return;
    }
    m_moonPainted = true;
    paintMoonCanvas( m_moon, s_moonSize, m_moonPercent, m_waxing );
    paintMoonCanvas( m_skyMoon, s_skyMoonSize, m_moonPercent, m_waxing );
}

void FacePage::setSky( const Corners::Input &corners, const Sky::Now &now, const Astronomy::Observer &observer,
                       bool located )
{
    m_corners = corners;
    m_sky = now;
    const bool moved = observer.latitude != m_observer.latitude || observer.longitude != m_observer.longitude;
    m_observer = observer;
    if ( located != m_located || moved || now.time / 60 != m_skyMinute ) {
        m_located = located;
        m_skyMinute = now.time / 60;
        placeSky();
        if ( FaceConfig::isTimeFace( m_page ) ) {
            lv_obj_invalidate( m_analog );
        }
    }
}

bool FacePage::bodyPoint( int body, int &x, int &y ) const
{
    const bool orbits = m_page.layout == FaceConfig::FullArcs;
    const bool paths = m_page.layout == FaceConfig::HalfArcs;
    const Corners::ArcPlace &place = m_bodies[body == 0 ? 0 : 1];
    // As drawn: on the orbits also below the horizon (dim), on the paths only above it.
    if ( !( orbits || paths ) || !place.known || ( paths && !place.up ) ) {
        return false;
    }
    const float radius = ( orbits ? s_orbitRadius[body == 0 ? 0 : 1] : s_pathRadius[body == 0 ? 0 : 1] ) * m_place.arcScale;
    const float a = place.angle * static_cast<float>( M_PI ) / 180.0f;
    x = static_cast<int>( lroundf( FaceConfig::CentreX + radius * cosf( a ) ) );
    y = static_cast<int>( lroundf( ( orbits ? m_place.arcY : s_horizonY ) + radius * sinf( a ) ) );
    return true;
}

// The bodies' places (the old Dial and Sky arcs) and the band, once a minute; the Moon's object
// moves here, outside the drawing.
void FacePage::placeSky()
{
    if ( m_root == nullptr ) {
        return;
    }
    const bool orbits = m_page.layout == FaceConfig::FullArcs;
    const bool paths = m_page.layout == FaceConfig::HalfArcs;
    const Corners::Events *events[2] = { &m_corners.sun, &m_corners.moon };
    for ( int i = 0; i < 2; ++i ) {
        m_bodies[i] = {};
        if ( m_located && m_corners.valid ) {
            m_bodies[i] = Corners::arcPlace( *events[i], m_sky.time, orbits, m_sky.south );
        }
    }
    const bool planets = ( orbits || paths ) && m_located && ( m_page.flags & FaceConfig::PlanetsFlag ) != 0;
    static_assert( sizeof( s_planetDots ) / sizeof( s_planetDots[0] ) == PlanetCount, "one place per planet" );
    for ( int i = 0; i < PlanetCount; ++i ) {
        m_planets[i] = {};
        if ( planets ) {
            m_planets[i] = Planets::arcPlace( s_planetDots[i].body, m_sky.time, m_observer, orbits );
        }
    }
    // The Moon's picture on its orbit or path while it is up.
    const Corners::ArcPlace &moon = m_bodies[1];
    const bool moonShown = ( orbits || paths ) && moon.known && moon.up;
    lv_obj_set_hidden( m_skyMoon, !moonShown );
    if ( moonShown ) {
        const float radius = ( orbits ? s_orbitRadius[1] : s_pathRadius[1] ) * m_place.arcScale;
        const int centreY = orbits ? m_place.arcY : s_horizonY;
        const float a = moon.angle * static_cast<float>( M_PI ) / 180.0f;
        lv_obj_set_pos( m_skyMoon, static_cast<int32_t>( lroundf( FaceConfig::CentreX + radius * cosf( a ) ) ) - s_skyMoonSize / 2,
                        static_cast<int32_t>( lroundf( centreY + radius * sinf( a ) ) ) - s_skyMoonSize / 2 );
    }
    const bool milkyWay = paths && m_located && ( m_page.flags & FaceConfig::MilkyWayFlag ) != 0;
    const MilkyWay::Band band = MilkyWay::band( m_sky.galacticCentre.altitude, m_sky.galacticCentre.azimuth,
                                                m_sky.sun.altitude, m_sky.south, FaceConfig::CentreX, s_horizonY );
    m_bandShown = milkyWay && band.shown;
    m_bandBright = band.bright;
    m_band = band;
    m_dialBand = MilkyWay::dialBand( m_sky.galacticCentre.altitude, m_sky.sun.altitude,
                                     MilkyWay::dialAngle( m_sky.galacticHourAngle ), FaceConfig::CentreX, m_place.arcY );
    m_dialBand.shown = m_dialBand.shown && orbits && m_located && ( m_page.flags & FaceConfig::MilkyWayFlag ) != 0;
    lv_obj_invalidate( m_arcs );
}

// A segment without seams: the box between its four shoulder points as a rectangle, the two
// pointed ends as triangles whose bases reach a pixel into it (the anti-aliased edges of
// triangles that only touch left a dark line). Points 0 and 3 are the tips.
static void drawSegment( lv_layer_t *layer, const SevenSegment::Hexagon &hexagon, float x, float y )
{
    lv_point_t p[6];
    for ( int i = 0; i < 6; ++i ) {
        p[i].x = static_cast<int32_t>( lroundf( x + hexagon.p[i].x ) );
        p[i].y = static_cast<int32_t>( lroundf( y + hexagon.p[i].y ) );
    }
    const bool horizontal = p[0].y == p[3].y;
    lv_draw_rect_dsc_t box;
    lv_draw_rect_dsc_init( &box );
    box.bg_color = lv_color_white();
    box.bg_opa = LV_OPA_COVER;
    lv_area_t area;
    if ( horizontal ) {
        area.x1 = p[1].x;
        area.x2 = p[2].x - 1;
        area.y1 = p[1].y;
        area.y2 = p[5].y - 1;
    } else {
        area.x1 = p[5].x;
        area.x2 = p[1].x - 1;
        area.y1 = p[1].y;
        area.y2 = p[2].y - 1;
    }
    lv_draw_rect( layer, &box, &area );
    const int dx = horizontal ? 1 : 0;
    const int dy = horizontal ? 0 : 1;
    lv_draw_triangle_dsc_t end;
    lv_draw_triangle_dsc_init( &end );
    end.color = lv_color_white();
    end.opa = LV_OPA_COVER;
    const int ends[2][3] = { { 5, 0, 1 }, { 2, 3, 4 } };
    for ( int e = 0; e < 2; ++e ) {
        const int inward = e == 0 ? 1 : -1;
        for ( int c = 0; c < 3; ++c ) {
            const int index = ends[e][c];
            const bool base = c != 1;
            end.p[c].x = p[index].x + ( base ? inward * dx : 0 );
            end.p[c].y = p[index].y + ( base ? inward * dy : 0 );
        }
        lv_draw_triangle( layer, &end );
    }
}

bool FacePage::secondsHand() const
{
    return ( m_page.clock == FaceConfig::AnalogClock || FaceConfig::isTimeFace( m_page ) ) && ( m_page.flags & FaceConfig::SecondsHandFlag ) != 0;
}

// The time face's input from the last update().
TimeFaces::Input FacePage::dialInput() const
{
    TimeFaces::Input input = {};
    input.timeValid = m_inputs.timeValid;
    input.year = m_inputs.year;
    input.month = m_inputs.month;
    input.day = m_inputs.day;
    input.hour = m_inputs.hour;
    input.minute = m_inputs.minute;
    input.second = m_inputs.second;
    input.seconds = secondsHand();
    input.cometSecond = cometSecond();
    input.fieldLines = SpaceWeather::disturbed( m_inputs.kp );
    if ( m_located && FaceConfig::isTimeFace( m_page ) ) {
        TimeFaces::setSky( input, m_corners, m_observer.latitude, m_observer.longitude, m_sky.equationOfTime, m_inputs.now );
        if ( m_inputs.table != nullptr ) {
            TimeFaces::setHijri( input, *m_inputs.table, m_inputs.now );
        }
        memcpy( input.stations, m_stations, sizeof( input.stations ) );
        input.brightComet = m_brightComet;
    }
    return input;
}

// Whether `box` meets the part of the screen being drawn: LVGL draws the arcs object band by band,
// and every rectangle it is given costs a draw task, also outside the band.
static bool inClip( const lv_layer_t *layer, const lv_area_t &box )
{
    const lv_area_t &clip = layer->_clip_area;
    return box.x2 >= clip.x1 && box.x1 <= clip.x2 && box.y2 >= clip.y1 && box.y1 <= clip.y2;
}

static void drawDot( lv_layer_t *layer, float x, float y, lv_color_t colour, int radius = 1 )
{
    const int32_t cx = static_cast<int32_t>( lroundf( x ) );
    const int32_t cy = static_cast<int32_t>( lroundf( y ) );
    const lv_area_t box = { cx - radius, cy - radius, cx + radius, cy + radius };
    if ( !inClip( layer, box ) ) {
        return;
    }
    lv_draw_rect_dsc_t dot;
    lv_draw_rect_dsc_init( &dot );
    dot.bg_color = colour;
    // A 3 x 3 dot needs no round mask (each one costs a mask in LVGL's software renderer).
    dot.radius = radius > 1 ? LV_RADIUS_CIRCLE : 0;
    lv_draw_rect( layer, &dot, &box );
}

namespace
{
// Where AnalogClock::draw()'s parts go.
struct DialTarget
{
    lv_layer_t *layer;
    const FaceConfig::Page *page;
    int cx;
    int cy;
};
}

static void drawSolidLine( lv_layer_t *layer, int x0, int y0, int x1, int y1, int width, bool round, lv_color_t colour )
{
    const lv_area_t box = { LV_MIN( x0, x1 ) - width, LV_MIN( y0, y1 ) - width, LV_MAX( x0, x1 ) + width, LV_MAX( y0, y1 ) + width };
    if ( !inClip( layer, box ) ) {
        return;
    }
    lv_draw_line_dsc_t line;
    lv_draw_line_dsc_init( &line );
    line.color = colour;
    line.width = width;
    line.round_start = round ? 1 : 0;
    line.round_end = round ? 1 : 0;
    line.p1.x = x0;
    line.p1.y = y0;
    line.p2.x = x1;
    line.p2.y = y1;
    lv_draw_line( layer, &line );
}

// Row `row` lit `dash` pixels and dark `gap`, except every `every`-th row of the screen, which is dark. LVGL
// counts a level line's dashes from the screen's left edge, so the pattern stays in every partial redraw.
static void drawDashes( lv_layer_t *layer, const lv_area_t &row, int dash, int gap, int every, lv_color_t colour )
{
    if ( row.y1 % every == every - 1 || row.x1 > row.x2 || !inClip( layer, row ) ) {
        return;
    }
    lv_draw_line_dsc_t line;
    lv_draw_line_dsc_init( &line );
    line.color = colour;
    line.width = 1;
    line.dash_width = dash;
    line.dash_gap = gap;
    line.p1.x = row.x1;
    line.p1.y = row.y1;
    line.p2.x = row.x2;
    line.p2.y = row.y1;
    lv_draw_line( layer, &line );
}

// A convex polygon: a triangle as it is, else one rectangle per row (LVGL's triangles side by side
// show their seams), then its smooth edge as lines; or in its pattern.
static void fillPolygon( const DialTarget &target, const AnalogClock::Part &part, lv_color_t colour )
{
    if ( part.pointCount == 3 && part.pattern == AnalogClock::Solid ) {
        lv_draw_triangle_dsc_t triangle;
        lv_draw_triangle_dsc_init( &triangle );
        triangle.color = colour;
        for ( int i = 0; i < 3; ++i ) {
            triangle.p[i].x = target.cx + part.points[i][0];
            triangle.p[i].y = target.cy + part.points[i][1];
        }
        lv_draw_triangle( target.layer, &triangle );
        return;
    }
    lv_draw_rect_dsc_t fill;
    lv_draw_rect_dsc_init( &fill );
    fill.bg_color = colour;
    int top = part.points[0][1];
    int bottom = top;
    for ( int i = 1; i < part.pointCount; ++i ) {
        top = LV_MIN( top, part.points[i][1] );
        bottom = LV_MAX( bottom, part.points[i][1] );
    }
    const lv_area_t &clip = target.layer->_clip_area;
    top = LV_MAX( top, clip.y1 - target.cy );
    bottom = LV_MIN( bottom, clip.y2 - target.cy );
    for ( int y = top; y <= bottom; ++y ) {
        float left = 0;
        float right = 0;
        if ( AnalogClock::polygonRow( part.points, part.pointCount, static_cast<float>( y ), left, right ) ) {
            const lv_area_t row = { target.cx + static_cast<int32_t>( ceilf( left ) ), target.cy + y,
                                    target.cx + static_cast<int32_t>( floorf( right ) ), target.cy + y };
            if ( part.pattern == AnalogClock::Sand ) {
                drawDashes( target.layer, row, 2, 1, 3, colour );
            } else if ( part.pattern == AnalogClock::Tiles ) {
                drawDashes( target.layer, row, 1, 1, 2, colour );
            } else if ( row.x1 <= row.x2 ) {
                lv_draw_rect( target.layer, &fill, &row );
            }
        }
    }
}

// A text centred by its ink on (x, y): the fonts of the numerals and signs have different lines.
// `letter` is a character as high as the text.
static void drawInk( lv_layer_t *layer, const char *text, uint32_t letter, const lv_font_t *font, int x, int y, lv_color_t colour,
                     int halfWidth = 40 )
{
    lv_font_glyph_dsc_t glyph = {};
    if ( !lv_font_get_glyph_dsc( font, &glyph, letter, 0 ) ) {
        return;
    }
    const int middle = font->line_height - font->base_line - glyph.ofs_y - glyph.box_h / 2;
    const lv_area_t box = { x - halfWidth, y - middle, x + halfWidth, y - middle + font->line_height - 1 };
    if ( !inClip( layer, box ) ) {
        return;
    }
    lv_draw_label_dsc_t label;
    lv_draw_label_dsc_init( &label );
    label.text = text;
    label.font = font;
    label.color = colour;
    label.align = LV_TEXT_ALIGN_CENTER;
    lv_draw_label( layer, &label, &box );
}

static void drawNumeral( const DialTarget &target, const AnalogClock::Part &part, lv_color_t colour )
{
    static const char *const s_numerals[5][12] = {
        { "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12" },
        { "١", "٢", "٣", "٤", "٥", "٦", "٧", "٨", "٩", "١٠", "١١", "١٢" },
        { "I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX", "X", "XI", "XII" },
        { "1", "2", "3", "4", "5", "6", "7", "8", "9", "A", "B", "0" },
        { "1", "2", "3", "4", "5", "6", "7", "8", "9", "↊", "↋", "0" },
    };
    const int system = target.page->marks - FaceConfig::LatinMarks;
    const char *text = s_numerals[system][part.value - 1];
    const bool arabic = target.page->marks == FaceConfig::ArabicMarks;
    const bool roman = target.page->marks == FaceConfig::RomanMarks;
    const lv_font_t *font = arabic ? &dial_26 : &jetbrains_mono_26;
    if ( part.size == 0 || ( roman && strlen( text ) > 2 ) ) {
        font = &dial_22;
    } else if ( part.size == 2 && !roman ) {
        font = &dial_36;
    }
    // Base 12's ten and eleven are only in the dial's fonts.
    const bool turned = target.page->marks == FaceConfig::DozenalMarks && ( part.value == 10 || part.value == 11 );
    if ( turned && part.size == 1 ) {
        font = &dial_26;
    }
    const uint32_t letter = turned ? 0x218A + part.value - 10 : arabic ? 0x660 + ( part.value < 10 ? part.value : 1 ) : static_cast<uint32_t>( text[0] );
    drawInk( target.layer, text, letter, font, target.cx + part.x0, target.cy + part.y0, colour );
}

static void drawSign( const DialTarget &target, const AnalogClock::Part &part, lv_color_t colour )
{
    static const char *const s_signs[12] = { "♈", "♉", "♊", "♋", "♌", "♍", "♎", "♏", "♐", "♑", "♒", "♓" };
    drawInk( target.layer, s_signs[part.value], 0x2648 + part.value, &dial_26, target.cx + part.x0, target.cy + part.y0, colour );
}

// A constellation: its lines at half the strength of its stars.
static void drawFigure( const DialTarget &target, const AnalogClock::Part &part, lv_color_t colour )
{
    const Constellation &figure = constellations[part.value];
    const int x = target.cx + part.x0;
    const int y = target.cy + part.y0;
    const lv_color_t dim = lv_color_mix( colour, lv_color_black(), LV_OPA_50 );
    for ( int i = 0; i < figure.lineCount; ++i ) {
        const ConstellationStar &a = figure.stars[figure.lines[i][0]];
        const ConstellationStar &b = figure.stars[figure.lines[i][1]];
        drawSolidLine( target.layer, x + a.x * part.radius / 100, y + a.y * part.radius / 100, x + b.x * part.radius / 100,
                       y + b.y * part.radius / 100, 1, false, dim );
    }
    for ( int i = 0; i < figure.starCount; ++i ) {
        const ConstellationStar &star = figure.stars[i];
        drawDot( target.layer, x + star.x * part.radius / 100, y + star.y * part.radius / 100, colour, star.radius );
    }
}

// A piece of a ring in tiles: every second row, from pixel to pixel.
static void drawTiledSector( const DialTarget &target, const AnalogClock::Part &part, lv_color_t colour )
{
    const float outer = part.radius;
    const float inner = outer - part.thickness;
    const float a = part.from * static_cast<float>( M_PI ) / 180;
    const float b = ( part.from + part.span ) * static_cast<float>( M_PI ) / 180;
    // The box around the corners, and around the arc's middle for its bulge.
    const float middle = ( a + b ) / 2;
    const float xs[5] = { outer * sinf( a ), inner * sinf( a ), outer * sinf( b ), inner * sinf( b ), outer * sinf( middle ) };
    const float ys[5] = { -outer * cosf( a ), -inner * cosf( a ), -outer * cosf( b ), -inner * cosf( b ), -outer * cosf( middle ) };
    const lv_area_t box = { target.cx + static_cast<int32_t>( *std::min_element( xs, xs + 5 ) ) - 1,
                            target.cy + static_cast<int32_t>( *std::min_element( ys, ys + 5 ) ) - 1,
                            target.cx + static_cast<int32_t>( *std::max_element( xs, xs + 5 ) ) + 1,
                            target.cy + static_cast<int32_t>( *std::max_element( ys, ys + 5 ) ) + 1 };
    if ( !inClip( target.layer, box ) ) {
        return;
    }
    const lv_area_t &clip = target.layer->_clip_area;
    for ( int y = LV_MAX( box.y1, clip.y1 ); y <= LV_MIN( box.y2, clip.y2 ); ++y ) {
        const float dy = static_cast<float>( y - target.cy );
        lv_area_t row = { 1, y, 0, y };
        for ( int x = box.x1; x <= box.x2 + 1; ++x ) {
            const float dx = static_cast<float>( x - target.cx );
            const float d = dx * dx + dy * dy;
            // Clockwise from the first side, before the second one (pieces of less than half a turn).
            const bool in = x <= box.x2 && d <= outer * outer && d >= inner * inner && sinf( a ) * dy + cosf( a ) * dx >= 0 &&
                            sinf( b ) * dy + cosf( b ) * dx <= 0;
            if ( in && row.x1 > row.x2 ) {
                row.x1 = x;
            }
            if ( in ) {
                row.x2 = x;
            } else if ( row.x1 <= row.x2 ) {
                drawDashes( target.layer, row, 1, 1, 2, colour );
                row = { 1, y, 0, y };
            }
        }
    }
}

// A petal's lines, as fine as the marks'.
static void drawPetal( const DialTarget &target, const AnalogClock::Part &part, lv_color_t colour )
{
    const int x = target.cx + part.x0;
    const int y = target.cy + part.y0;
    const int room = ( LV_ABS( part.x1 - part.x0 ) + LV_ABS( part.y1 - part.y0 ) ) / 4 + 2;
    const lv_area_t box = { target.cx + LV_MIN( part.x0, part.x1 ) - room, target.cy + LV_MIN( part.y0, part.y1 ) - room,
                            target.cx + LV_MAX( part.x0, part.x1 ) + room, target.cy + LV_MAX( part.y0, part.y1 ) + room };
    if ( !inClip( target.layer, box ) ) {
        return;
    }
    float lines[TimeFaces::MaxPetalLines][4];
    const int count = TimeFaces::petalLines( part.x1 - part.x0, part.y1 - part.y0, part.from, part.value, lines );
    for ( int i = 0; i < count; ++i ) {
        drawSolidLine( target.layer, x + static_cast<int>( lroundf( lines[i][0] ) ), y + static_cast<int>( lroundf( lines[i][1] ) ),
                       x + static_cast<int>( lroundf( lines[i][2] ) ), y + static_cast<int>( lroundf( lines[i][3] ) ), i < TimeFaces::PetalRimLines ? part.width : 1, false,
                       colour );
    }
}

// The seeds as small rings, darker towards the middle.
static void drawSeeds( const DialTarget &target, const AnalogClock::Part &part, lv_color_t colour )
{
    lv_draw_rect_dsc_t ring;
    lv_draw_rect_dsc_init( &ring );
    ring.bg_opa = LV_OPA_TRANSP;
    ring.border_width = 1;
    ring.radius = LV_RADIUS_CIRCLE;
    TimeFaces::Seed seed = {};
    while ( TimeFaces::nextSeed( seed, part.radius ) ) {
        const int32_t x = target.cx + static_cast<int32_t>( lroundf( seed.x ) );
        const int32_t y = target.cy + static_cast<int32_t>( lroundf( seed.y ) );
        const lv_area_t box = { x - 3, y - 3, x + 3, y + 3 };
        if ( inClip( target.layer, box ) ) {
            const float out = ( seed.x * seed.x + seed.y * seed.y ) / static_cast<float>( part.radius * part.radius );
            ring.border_color = lv_color_mix( colour, lv_color_black(), static_cast<uint8_t>( 75 + 65 * out ) );
            lv_draw_rect( target.layer, &ring, &box );
        }
    }
}

// A piece of a ring, filled or its outline.
static void drawSector( const DialTarget &target, const AnalogClock::Part &part, lv_color_t colour )
{
    lv_draw_arc_dsc_t arc;
    lv_draw_arc_dsc_init( &arc );
    arc.color = colour;
    arc.center.x = target.cx;
    arc.center.y = target.cy;
    // LVGL counts from 3 o'clock.
    arc.start_angle = ( part.from + 270 ) % 360;
    arc.end_angle = arc.start_angle + part.span;
    if ( part.width == 0 ) {
        arc.radius = static_cast<uint16_t>( part.radius );
        arc.width = part.thickness;
        lv_draw_arc( target.layer, &arc );
        return;
    }
    const int inner = part.radius - part.thickness;
    arc.width = part.width;
    arc.radius = static_cast<uint16_t>( part.radius );
    lv_draw_arc( target.layer, &arc );
    arc.radius = static_cast<uint16_t>( inner + part.width );
    lv_draw_arc( target.layer, &arc );
    for ( int side = 0; side < 2; ++side ) {
        const float a = ( part.from + side * part.span ) * static_cast<float>( M_PI ) / 180;
        drawSolidLine( target.layer, target.cx + static_cast<int>( lroundf( inner * sinf( a ) ) ), target.cy - static_cast<int>( lroundf( inner * cosf( a ) ) ),
                       target.cx + static_cast<int>( lroundf( part.radius * sinf( a ) ) ),
                       target.cy - static_cast<int>( lroundf( part.radius * cosf( a ) ) ), part.width, false, colour );
    }
}

static void drawBox( const DialTarget &target, const AnalogClock::Part &part, lv_color_t colour )
{
    const lv_area_t box = { target.cx + part.x0, target.cy + part.y0, target.cx + part.x1, target.cy + part.y1 };
    if ( !inClip( target.layer, box ) ) {
        return;
    }
    lv_draw_rect_dsc_t rect;
    lv_draw_rect_dsc_init( &rect );
    rect.bg_color = colour;
    if ( part.width > 0 ) {
        rect.bg_opa = LV_OPA_TRANSP;
        rect.border_color = colour;
        rect.border_width = part.width;
    }
    lv_draw_rect( target.layer, &rect, &box );
}

// The Earth's picture: two bits a pixel, made again when the Sun has moved, in RAM only while a page
// shows it (about 12 KB).
static AnalogClock::Part s_earthDrawn = {};
static const int s_earthPalette = 16;  // bytes: four colours

static void drawEarth( const DialTarget &target, const AnalogClock::Part &part )
{
    static const lv_color32_t s_colours[4] = { { 0, 0, 0, 0 }, { 255, 140, 60, 255 }, { 110, 190, 120, 255 }, { 0, 0, 0, 255 } };
    const int size = 2 * part.radius + 1;
    const int stride = ( size + 3 ) / 4;
    const int bytes = s_earthPalette + stride * size;
    if ( s_earth != nullptr && s_earthDrawn.radius != part.radius ) {
        freeEarth();
    }
    const bool fresh = s_earth == nullptr;
    if ( fresh ) {
        s_earth = static_cast<uint8_t *>( malloc( bytes ) );
        if ( s_earth == nullptr ) {
            return;
        }
    }
    if ( fresh || s_earthDrawn.from != part.from || s_earthDrawn.span != part.span || s_earthDrawn.thickness != part.thickness ) {
        s_earthDrawn = part;
        memcpy( s_earth, s_colours, s_earthPalette );
        memset( s_earth + s_earthPalette, 0, bytes - s_earthPalette );
        static Earth earth;
        earth.set( part.radius, part.thickness / 10.0f, part.from / 360.0f, part.span / 10.0f );
        for ( int y = 0; y < size; ++y ) {
            uint8_t *row = s_earth + s_earthPalette + y * stride;
            for ( int x = 0; x < size; ++x ) {
                const Earth::Surface surface = earth.at( x - part.radius, y - part.radius );
                // The sea and the night in the pattern of AnalogClock::Tiles.
                const bool tile = x % 2 == 0 && y % 2 == 0;
                int colour = 3;
                if ( surface == Earth::Space ) {
                    colour = 0;
                } else if ( surface == Earth::DayLand || ( surface == Earth::NightLand && tile ) ) {
                    colour = 2;
                } else if ( surface == Earth::DaySea && tile ) {
                    colour = 1;
                }
                row[x / 4] |= colour << ( 6 - x % 4 * 2 );
            }
        }
    }
    static lv_image_dsc_t s_picture;
    s_picture = {};
    s_picture.header.magic = LV_IMAGE_HEADER_MAGIC;
    s_picture.header.cf = LV_COLOR_FORMAT_I2;
    s_picture.header.w = size;
    s_picture.header.h = size;
    s_picture.header.stride = stride;
    s_picture.data = s_earth;
    s_picture.data_size = bytes;
    const lv_area_t box = { target.cx - part.radius, target.cy - part.radius, target.cx + part.radius, target.cy + part.radius };
    if ( !inClip( target.layer, box ) ) {
        return;
    }
    lv_draw_image_dsc_t image;
    lv_draw_image_dsc_init( &image );
    image.src = &s_picture;
    lv_draw_image( target.layer, &image, &box );
}

// AnalogClock::DrawPart.
static void drawDialPart( void *context, const AnalogClock::Part &part )
{
    const DialTarget &target = *static_cast<const DialTarget *>( context );
    lv_color_t colour = lv_color_hex( FaceConfig::rgb( FaceConfig::paletteOf( *target.page, part.colour ) ) );
    if ( part.fade > 0 ) {
        colour = lv_color_mix( lv_color_black(), colour, part.fade );
    }
    const int x = target.cx + part.x0;
    const int y = target.cy + part.y0;
    switch ( part.kind ) {
    case AnalogClock::Line:
        drawSolidLine( target.layer, x, y, target.cx + part.x1, target.cy + part.y1, part.width, part.round, colour );
        break;
    case AnalogClock::Disc:
        drawDot( target.layer, x, y, colour, part.radius );
        break;
    case AnalogClock::Circle: {
        const lv_area_t box = { x - part.radius, y - part.radius, x + part.radius, y + part.radius };
        if ( inClip( target.layer, box ) ) {
            lv_draw_arc_dsc_t arc;
            lv_draw_arc_dsc_init( &arc );
            arc.color = colour;
            arc.width = part.width;
            arc.center.x = x;
            arc.center.y = y;
            arc.radius = static_cast<uint16_t>( part.radius );
            arc.start_angle = 0;
            arc.end_angle = 360;
            lv_draw_arc( target.layer, &arc );
        }
        break;
    }
    case AnalogClock::Polygon:
        if ( part.width == 0 ) {
            fillPolygon( target, part, colour );
        }
        for ( int i = 0; i < part.pointCount && part.pattern == AnalogClock::Solid; ++i ) {
            const int16_t *a = part.points[i];
            const int16_t *b = part.points[( i + 1 ) % part.pointCount];
            drawSolidLine( target.layer, target.cx + a[0], target.cy + a[1], target.cx + b[0], target.cy + b[1],
                           part.width == 0 ? 1 : part.width, false, colour );
        }
        break;
    case AnalogClock::Numeral:
        drawNumeral( target, part, colour );
        break;
    case AnalogClock::Sign:
        drawSign( target, part, colour );
        break;
    case AnalogClock::Figure:
        drawFigure( target, part, colour );
        break;
    case AnalogClock::Box:
        drawBox( target, part, colour );
        break;
    case AnalogClock::Sector:
        if ( part.pattern == AnalogClock::Tiles ) {
            drawTiledSector( target, part, colour );
        } else {
            drawSector( target, part, colour );
        }
        break;
    case AnalogClock::Text: {
        // By AnalogClock::TextSize.
        const lv_font_t *const fonts[5] = { &jetbrains_mono_18, &jetbrains_mono_26, &dial_36, &jetbrains_mono_48, &jetbrains_mono_light_110 };
        drawInk( target.layer, part.text, '0', fonts[part.size], x, y, colour, part.size > AnalogClock::LargeText ? 180 : 70 );
        break;
    }
    case AnalogClock::Animal: {
        static const char *const s_animals[12] = { "卯", "辰", "巳", "午", "未", "申", "酉", "戌", "亥", "子", "丑", "寅" };
        static const uint16_t s_codes[12] = { 0x536F, 0x8FB0, 0x5DF3, 0x5348, 0x672A, 0x7533, 0x9149, 0x620C, 0x4EA5, 0x5B50, 0x4E11, 0x5BC5 };
        drawInk( target.layer, s_animals[part.value], s_codes[part.value], &dial_26, x, y, colour );
        break;
    }
    case AnalogClock::Globe:
        drawEarth( target, part );
        break;
    case AnalogClock::Petal:
        drawPetal( target, part, colour );
        break;
    case AnalogClock::Seeds:
        drawSeeds( target, part, colour );
        break;
    }
}

// Row `y` of a tiled background from x0 to x1: one pixel lit, one dark, on every second row, so that
// no large area has the low brightness at which this panel shimmers.
static void drawTileRow( lv_layer_t *layer, int x0, int x1, int y, lv_color_t colour )
{
    const lv_area_t row = { x0, y, x1, y };
    drawDashes( layer, row, 1, 1, 2, colour );
}

// The page's background, inside the corner gauges.
void FacePage::onDrawBackground( lv_event_t *event )
{
    const FacePage *face = static_cast<FacePage *>( lv_event_get_user_data( event ) );
    const uint8_t palette = face->m_page.colours[FaceConfig::PageBackground];
    if ( palette == FaceConfig::NoColour ) {
        return;
    }
    lv_layer_t *layer = lv_event_get_layer( event );
    lv_area_t area;
    lv_obj_get_coords( face->m_root, &area );
    const lv_color_t colour = lv_color_hex( FaceConfig::rgb( palette ) );
    const int bottom = Panel::HEIGHT - 1 - s_backgroundInset;
    for ( int y = s_backgroundInset; y <= bottom; ++y ) {
        // How far the row reaches into the corners' quarter circles.
        const int fromEdge = LV_MIN( y - s_backgroundInset, bottom - y );
        const float into = static_cast<float>( LV_MAX( s_backgroundCorner - fromEdge, 0 ) );
        const int inset = s_backgroundInset + s_backgroundCorner -
                          static_cast<int>( sqrtf( static_cast<float>( s_backgroundCorner * s_backgroundCorner ) - into * into ) );
        drawTileRow( layer, area.x1 + inset, area.x2 - inset, area.y1 + y, colour );
    }
}

// The analog dial's background: a disc to the end of its box, black under its tiles.
static void drawDialBackground( const DialTarget &target, int radius )
{
    const uint8_t palette = target.page->colours[FaceConfig::DialBackground];
    if ( palette == FaceConfig::NoColour ) {
        return;
    }
    drawDot( target.layer, target.cx, target.cy, lv_color_black(), radius );
    const lv_color_t colour = lv_color_hex( FaceConfig::rgb( palette ) );
    for ( int y = -radius; y <= radius; ++y ) {
        const int half = static_cast<int>( sqrtf( static_cast<float>( radius * radius - y * y ) ) );
        drawTileRow( target.layer, target.cx - half, target.cx + half, target.cy + y, colour );
    }
}

// The page's analog dial: the hands only with a valid time.
void FacePage::onDrawAnalog( lv_event_t *event )
{
    const FacePage *face = static_cast<FacePage *>( lv_event_get_user_data( event ) );
    lv_area_t area;
    lv_obj_get_coords( face->m_analog, &area );
    // The box is an even number of pixels wide: its middle is a whole pixel.
    DialTarget target = { lv_event_get_layer( event ), &face->m_page, static_cast<int>( area.x1 + area.x2 + 1 ) / 2,
                          static_cast<int>( area.y1 + area.y2 + 1 ) / 2 };
    if ( FaceConfig::isTimeFace( face->m_page ) ) {
        TimeFaces::draw( face->m_page, face->m_place.analogRadius, face->dialInput(), drawDialPart, &target );
        return;
    }
    drawDialBackground( target, face->m_place.analogRadius + s_dialMargin );
    AnalogClock::draw( face->m_page, face->m_place.analogRadius, face->m_hour >= 0, face->m_hour, face->m_minute, face->m_second,
                       face->secondsHand(), drawDialPart, &target );
}

// HH:MM, or HH above MM on Two lines; dashes when `hour` is negative (no valid time).
void FacePage::setMonoText( int hour, int minute )
{
    const char *separator = m_place.digitSet == FaceConfig::TwoLineDigits ? "\n" : ":";
    char text[24];
    if ( hour < 0 ) {
        snprintf( text, sizeof( text ), "--%s--", separator );
    } else {
        snprintf( text, sizeof( text ), "%02d%s%02d", hour, separator, minute );
    }
    lv_label_set_text( m_mono, text );
}

// The time as seven-segment digits.
void FacePage::onDrawSegments( lv_event_t *event )
{
    const FacePage *face = static_cast<FacePage *>( lv_event_get_user_data( event ) );
    lv_layer_t *layer = lv_event_get_layer( event );
    lv_area_t area;
    lv_obj_get_coords( face->m_segments, &area );
    const float height = static_cast<float>( face->m_place.digitHeight );
    float digitX[4] = {};
    float colonX = 0;
    SevenSegment::layout( height, digitX, colonX );
    int digits[4] = { SevenSegment::Dash, SevenSegment::Dash, SevenSegment::Dash, SevenSegment::Dash };
    if ( face->m_hour >= 0 ) {
        digits[0] = face->m_hour / 10;
        digits[1] = face->m_hour % 10;
        digits[2] = face->m_minute / 10;
        digits[3] = face->m_minute % 10;
    }
    // Two lines: the hours' pair above the minutes' pair, no colon.
    const bool twoLines = face->m_place.digitSet == FaceConfig::TwoLineDigits;
    for ( int d = 0; d < 4; ++d ) {
        float x = digitX[d];
        float y = 0;
        if ( twoLines ) {
            x = digitX[d % 2] - digitX[0];
            y = d < 2 ? 0 : height + FaceConfig::TwoLineGap;
        }
        SevenSegment::Hexagon hexagons[7];
        const int count = SevenSegment::segments( digits[d], height, hexagons );
        for ( int s = 0; s < count; ++s ) {
            drawSegment( layer, hexagons[s], area.x1 + x, area.y1 + y );
        }
    }
    if ( twoLines ) {
        return;
    }
    // The colon: two squares at 0.3 and 0.7 of the height.
    const float side = SevenSegment::colonSize( height );
    lv_draw_rect_dsc_t square;
    lv_draw_rect_dsc_init( &square );
    square.bg_color = lv_color_white();
    square.bg_opa = LV_OPA_COVER;
    for ( int i = 0; i < 2; ++i ) {
        const float centreY = height * ( i == 0 ? 0.3f : 0.7f );
        lv_area_t dot;
        dot.x1 = area.x1 + static_cast<int32_t>( lroundf( colonX - side / 2 ) );
        dot.y1 = area.y1 + static_cast<int32_t>( lroundf( centreY - side / 2 ) );
        dot.x2 = dot.x1 + static_cast<int32_t>( lroundf( side ) ) - 1;
        dot.y2 = dot.y1 + static_cast<int32_t>( lroundf( side ) ) - 1;
        lv_draw_rect( layer, &square, &dot );
    }
}

// Seven notches of the weekday ring around (cx, cy), from 12 o'clock clockwise, Monday first;
// bit i of `lit` lights the i-th.
static void drawNotches( lv_layer_t *layer, int32_t cx, int32_t cy, int lit )
{
    lv_draw_arc_dsc_t arc;
    lv_draw_arc_dsc_init( &arc );
    arc.center.x = cx;
    arc.center.y = cy;
    arc.radius = s_weekdayRadius;
    arc.width = s_weekdayWidth;
    const float step = 360.0f / 7;
    for ( int i = 0; i < 7; ++i ) {
        // LVGL counts angles clockwise from 3 o'clock.
        arc.start_angle = 270 + i * step + s_notchGap / 2;
        arc.end_angle = 270 + ( i + 1 ) * step - s_notchGap / 2;
        arc.color = ( lit & ( 1 << i ) ) != 0 ? s_amber : s_notchOff;
        lv_draw_arc( layer, &arc );
    }
}

// An alarm icon (AlarmIcons) centred at (cx, cy), a rectangle per run of pixels in a row; the
// hourglass's sand only when `sand`.
static void drawIcon( lv_layer_t *layer, AlarmIcons::Icon icon, int32_t cx, int32_t cy, lv_color_t colour, bool sand )
{
    lv_draw_rect_dsc_t rect;
    lv_draw_rect_dsc_init( &rect );
    rect.bg_color = colour;
    const int width = AlarmIcons::width( icon );
    const int height = AlarmIcons::height( icon );
    const int32_t left = cx - width / 2;
    const int32_t top = cy - height / 2;
    for ( int y = 0; y < height; ++y ) {
        int x = 0;
        while ( x < width ) {
            const AlarmIcons::Pixel p = AlarmIcons::pixel( icon, x, y );
            if ( p == AlarmIcons::Empty || ( p == AlarmIcons::Sand && !sand ) ) {
                ++x;
                continue;
            }
            int end = x + 1;
            while ( end < width ) {
                const AlarmIcons::Pixel next = AlarmIcons::pixel( icon, end, y );
                if ( next == AlarmIcons::Empty || ( next == AlarmIcons::Sand && !sand ) ) {
                    break;
                }
                ++end;
            }
            const lv_area_t run = { left + x, top + y, left + end - 1, top + y };
            lv_draw_rect( layer, &rect, &run );
            x = end;
        }
    }
}

// The time icon: the hourglass lit with its sand while a timer runs; else while an alarm is on
// the small bell lit inside the ring of the next due alarm's days; else the bell dim.
void FacePage::onDrawTimeIcon( lv_event_t *event )
{
    const FacePage *face = static_cast<FacePage *>( lv_event_get_user_data( event ) );
    const FaceText::AlarmIconState &alarms = face->m_inputs.alarms;
    lv_layer_t *layer = lv_event_get_layer( event );
    int32_t cx = 0;
    int32_t cy = 0;
    boxCentre( face->m_timeIcon, cx, cy );
    if ( alarms.timerRunning ) {
        drawIcon( layer, AlarmIcons::Hourglass, cx, cy, s_amber, true );
    } else if ( alarms.anyOn && alarms.next >= 0 && alarms.next < 4 ) {
        drawNotches( layer, cx, cy, alarms.days[alarms.next] );
        drawIcon( layer, AlarmIcons::SmallBell, cx, cy, s_amber, false );
    } else {
        drawIcon( layer, AlarmIcons::Bell, cx, cy, alarms.anyOn ? s_amber : s_notchOff, false );
    }
}

// The tide's wave (Tide::waveHeight) in a round window (the owner's wish, 2026-11-23): a grey
// ring, the water as columns from its surface down, the surface a lighter line, both cut to the
// ring; nothing without the interval.
void FacePage::onDrawTideIcon( lv_event_t *event )
{
    const FacePage *face = static_cast<FacePage *>( lv_event_get_user_data( event ) );
    if ( face->m_inputs.table == nullptr || face->m_tideKey < 0 ) {
        return;
    }
    lv_layer_t *layer = lv_event_get_layer( event );
    int32_t cx = 0;
    int32_t cy = 0;
    boxCentre( face->m_tideIcon, cx, cy );
    const int radius = 20;
    const int inner = radius - 2;  // inside the ring's 2 px
    const int level = face->m_tideKey * 10;
    lv_draw_arc_dsc_t ring;
    lv_draw_arc_dsc_init( &ring );
    ring.color = lv_color_hex( 0x969696 );
    ring.width = 2;
    ring.center.x = cx;
    ring.center.y = cy;
    ring.radius = radius;
    ring.start_angle = 0;
    ring.end_angle = 360;
    lv_draw_arc( layer, &ring );
    lv_draw_rect_dsc_t water;
    lv_draw_rect_dsc_init( &water );
    water.bg_color = lv_color_hex( 0x4080E0 );
    lv_draw_line_dsc_t surface;
    lv_draw_line_dsc_init( &surface );
    surface.color = lv_color_hex( 0x96C8FF );
    surface.width = 2;
    int32_t lastX = 0;
    int32_t lastY = 0;
    bool lastInside = false;
    // Columns 2 px wide (half the draw calls: it is drawn again on every frame of a page slide).
    for ( int dx = -inner; dx <= inner; dx += 2 ) {
        // The wave over the ring's box (its whole width and height), the column inside the ring.
        const float h = Tide::waveHeight( level, ( dx + inner + 0.5f ) / ( 2 * inner + 1 ) );
        const int32_t y = cy - inner + static_cast<int32_t>( lroundf( 2 * inner * ( 1.0f - h ) ) );
        const int32_t half = static_cast<int32_t>( sqrtf( static_cast<float>( inner * inner - dx * dx ) ) );
        const int32_t top = y > cy - half ? y : cy - half;
        if ( top <= cy + half ) {
            const lv_area_t column = { cx + dx, top, cx + dx + 1, cy + half };
            lv_draw_rect( layer, &water, &column );
        }
        const bool inside = y >= cy - half;
        if ( inside && lastInside ) {
            surface.p1.x = lastX;
            surface.p1.y = lastY;
            surface.p2.x = cx + dx;
            surface.p2.y = y;
            lv_draw_line( layer, &surface );
        }
        lastX = cx + dx;
        lastY = y;
        lastInside = inside;
    }
}

// The Wi-Fi sign: light blue while the setup portal or an internet update runs, dim blue while
// the updates wait for their next time. Without them it is the way to the setup: a gear at its
// lower right, dim like the bell without an alarm. After a failed update it is red with an
// exclamation mark there, which also tells it in the red night mode.
void FacePage::onDrawWeatherIcon( lv_event_t *event )
{
    const FacePage *face = static_cast<FacePage *>( lv_event_get_user_data( event ) );
    if ( face->m_weatherKey < 0 ) {
        return;
    }
    int32_t cx = 0;
    int32_t cy = 0;
    boxCentre( face->m_weatherIcon, cx, cy );
    WeatherPages::drawSymbol( lv_event_get_layer( event ), cx, cy + WeatherSymbol::CornerSymbolY, WeatherSymbol::CornerSize,
                              static_cast<Weather::Kind>( face->m_weatherKey / 2 ), face->m_weatherKey % 2 == 1 );
}

void FacePage::onDrawTonightIcon( lv_event_t *event )
{
    const FacePage *face = static_cast<FacePage *>( lv_event_get_user_data( event ) );
    if ( face->m_tonight == Tonight::NoVerdict ) {
        return;
    }
    int32_t cx = 0;
    int32_t cy = 0;
    boxCentre( face->m_tonightIcon, cx, cy );
    SkyNewsPages::drawStar( lv_event_get_layer( event ), cx, cy, StarSymbol::CornerRadius, static_cast<Tonight::Verdict>( face->m_tonight ) );
}

void FacePage::onDrawKpIcon( lv_event_t *event )
{
    const FacePage *face = static_cast<FacePage *>( lv_event_get_user_data( event ) );
    if ( face->m_kp == SpaceWeather::Unknown ) {
        return;
    }
    int32_t cx = 0;
    int32_t cy = 0;
    boxCentre( face->m_kpIcon, cx, cy );
    const lv_point_t middle = { cx, cy };
    for ( int i = 0; i < KpSymbol::ArcCount; ++i ) {
        float x[KpSymbol::PointCount];
        float y[KpSymbol::PointCount];
        KpSymbol::cornerArc( i, x, y );
        for ( int k = 1; k < KpSymbol::PointCount; ++k ) {
            PageDraw::line( lv_event_get_layer( event ), middle, x[k - 1], y[k - 1], x[k], y[k], SkyNewsPages::kpColour( face->m_kp ), 2 );
        }
    }
}

void FacePage::updateNotes()
{
    for ( int i = 0; i < NoteCount; ++i ) {
        CornerNews::Note note = {};
        if ( !m_inputs.timeValid || m_inputs.table == nullptr ||
             !CornerNews::note( FaceConfig::AirIcon + i, m_inputs.news, *m_inputs.table, m_inputs.now, FaceText::offsetMinutes( m_inputs ), note ) ) {
            note = {};
        }
        CornerNews::Note &shown = m_shownNotes[i];
        if ( strcmp( note.text, shown.text ) == 0 && note.band == shown.band && note.lit == shown.lit ) {
            continue;
        }
        shown = note;
        lv_label_set_text( m_noteTexts[i], note.text );
        if ( note.band >= 0 ) {
            lv_obj_set_style_text_color( m_noteTexts[i], lv_color_hex( WeatherPages::airColour( note.band ) ), 0 );
        }
        lv_obj_invalidate( m_notes[i] );
    }
}

void FacePage::onDrawNote( lv_event_t *event )
{
    const FacePage *face = static_cast<FacePage *>( lv_event_get_user_data( event ) );
    int index = 0;
    while ( face->m_notes[index] != lv_event_get_current_target( event ) ) {
        ++index;
    }
    const CornerNews::Note &note = face->m_shownNotes[index];
    if ( note.text[0] == '\0' ) {
        return;
    }
    int32_t cx = 0;
    int32_t cy = 0;
    boxCentre( face->m_notes[index], cx, cy );
    WeatherSymbol::Part parts[WeatherSymbol::MaxParts];
    const int count = CornerNews::symbol( FaceConfig::AirIcon + index, note.lit, parts );
    WeatherPages::drawParts( lv_event_get_layer( event ), cx, cy, parts, count, note.band >= 0 ? WeatherPages::airColour( note.band ) : 0 );
}

void FacePage::onDrawTray( lv_event_t *event )
{
    const FacePage *face = static_cast<FacePage *>( lv_event_get_user_data( event ) );
    // By Tray::Sign.
    static const uint32_t s_colours[Tray::SignCount] = { PageDraw::Amber, PageDraw::Amber, PageDraw::Yellow, 0x37D2E6, PageDraw::Red };
    lv_area_t area;
    lv_obj_get_coords( face->m_root, &area );
    for ( int i = 0; i < face->m_signCount; ++i ) {
        int x = 0;
        int y = 0;
        Tray::place( i, face->m_signCount, face->m_signLetters, x, y );
        const lv_point_t middle = { area.x1 + x, area.y1 + y };
        int8_t px[Tray::MaxPoints];
        int8_t py[Tray::MaxPoints];
        int count = 0;
        for ( int line = 0; ( count = Tray::points( face->m_signs[i], line, px, py ) ) > 0; ++line ) {
            for ( int k = 1; k < count; ++k ) {
                PageDraw::line( lv_event_get_layer( event ), middle, px[k - 1], py[k - 1], px[k], py[k], s_colours[face->m_signs[i]], 2.4f );
            }
        }
    }
}

int FacePage::signAt( int x, int y ) const
{
    // Down to where the line below begins.
    for ( int i = 0; i < m_signCount && y < 46; ++i ) {
        int signX = 0;
        int signY = 0;
        Tray::place( i, m_signCount, m_signLetters, signX, signY );
        if ( abs( x - signX ) <= 16 ) {
            return m_signs[i];
        }
    }
    return -1;
}

void FacePage::onDrawWifiIcon( lv_event_t *event )
{
    const FacePage *face = static_cast<FacePage *>( lv_event_get_user_data( event ) );
    lv_layer_t *layer = lv_event_get_layer( event );
    int32_t cx = 0;
    int32_t cy = 0;
    boxCentre( face->m_wifiIcon, cx, cy );
    const bool internetSet = face->m_inputs.internetSet;
    const bool problem = face->m_inputs.internetProblem && !face->m_inputs.wifiOn;
    const lv_color_t colour = face->m_inputs.wifiOn ? s_wifiOn : ( problem ? s_red : ( internetSet ? s_wifiWaiting : s_notchOff ) );
    lv_draw_rect_dsc_t disc;
    lv_draw_rect_dsc_init( &disc );
    disc.radius = LV_RADIUS_CIRCLE;
    // The sign left of the middle: the dot, then three arcs above it.
    const int32_t signX = internetSet && !problem ? cx : cx - 4;
    const int32_t signY = cy + 9;
    disc.bg_color = colour;
    const lv_area_t dotArea = { signX - 3, signY - 3, signX + 3, signY + 3 };
    lv_draw_rect( layer, &disc, &dotArea );
    lv_draw_arc_dsc_t arc;
    lv_draw_arc_dsc_init( &arc );
    arc.color = colour;
    arc.width = 4;
    arc.rounded = 1;
    arc.center.x = signX;
    arc.center.y = signY;
    // LVGL's angles run clockwise from 3 o'clock: 225 to 315 is the upper quarter.
    arc.start_angle = 225;
    arc.end_angle = 315;
    static const uint16_t s_radii[3] = { 8, 15, 22 };
    for ( int i = 0; i < 3; ++i ) {
        arc.radius = s_radii[i];
        lv_draw_arc( layer, &arc );
    }
    if ( problem ) {
        disc.bg_color = lv_color_black();
        const lv_area_t gap = { cx + 6, cy - 6, cx + 18, cy + 18 };
        lv_draw_rect( layer, &disc, &gap );
        disc.bg_color = colour;
        const lv_area_t stroke = { cx + 10, cy - 3, cx + 13, cy + 7 };
        lv_draw_rect( layer, &disc, &stroke );
        const lv_area_t point = { cx + 10, cy + 11, cx + 13, cy + 14 };
        lv_draw_rect( layer, &disc, &point );
        return;
    }
    if ( internetSet ) {
        return;
    }
    // The gear on a black disc that cuts the arcs: a body, eight teeth and a hole.
    const int32_t gearX = cx + 12;
    const int32_t gearY = cy + 11;
    disc.bg_color = lv_color_black();
    const lv_area_t cut = { gearX - 9, gearY - 9, gearX + 9, gearY + 9 };
    lv_draw_rect( layer, &disc, &cut );
    disc.bg_color = colour;
    const lv_area_t body = { gearX - 5, gearY - 5, gearX + 5, gearY + 5 };
    lv_draw_rect( layer, &disc, &body );
    lv_draw_line_dsc_t tooth;
    lv_draw_line_dsc_init( &tooth );
    tooth.color = colour;
    tooth.width = 3;
    for ( int i = 0; i < 8; ++i ) {
        const float angle = static_cast<float>( M_PI ) * i / 4.0f;
        tooth.p1.x = gearX + lroundf( 4.0f * cosf( angle ) );
        tooth.p1.y = gearY + lroundf( 4.0f * sinf( angle ) );
        tooth.p2.x = gearX + lroundf( 7.5f * cosf( angle ) );
        tooth.p2.y = gearY + lroundf( 7.5f * sinf( angle ) );
        lv_draw_line( layer, &tooth );
    }
    disc.bg_color = lv_color_black();
    const lv_area_t hole = { gearX - 2, gearY - 2, gearX + 2, gearY + 2 };
    lv_draw_rect( layer, &disc, &hole );
}

// The cycle: a ring of its days (its mean length), the passed ones bright, a white mark outside
// it at today, the day's number inside; in the phase colours while the cycle page is unlocked,
// one grey otherwise (CyclePages, the lock).
void FacePage::onDrawCycleIcon( lv_event_t *event )
{
    const FacePage *face = static_cast<FacePage *>( lv_event_get_user_data( event ) );
    const FaceText::Inputs &in = face->m_inputs;
    lv_layer_t *layer = lv_event_get_layer( event );
    int32_t cx = 0;
    int32_t cy = 0;
    boxCentre( face->m_cycleIcon, cx, cy );
    const FaceTable *table = in.table;
    const int length = table != nullptr && table->cycleLength > 0 ? table->cycleLength : 28;
    const int day = table != nullptr && table->cycleStart > 0 && in.timeValid
                        ? Dates::dayNumber( in.year, in.month, in.day ) - table->cycleStart + 1
                        : 0;
    lv_draw_arc_dsc_t arc;
    lv_draw_arc_dsc_init( &arc );
    arc.width = 4;
    arc.center.x = cx;
    arc.center.y = cy;
    arc.radius = 21;
    // A gap of 2 degrees each side, less for long cycles: past 90 days a day has under 4 degrees,
    // and an end before the start would draw the arc the long way round.
    const float step = 360.0f / length;
    const float gap = step >= 8 ? 2 : step / 4;
    for ( int d = 1; d <= length; ++d ) {
        uint32_t hex = 0x969696;
        if ( in.cycleColour && table != nullptr ) {
            if ( d <= table->cyclePeriod ) {
                hex = 0xFF5064;
            } else if ( table->fertileFirst > 0 && d >= table->fertileFirst && d <= table->fertileLast ) {
                hex = 0x5A96FF;
            }
        }
        lv_color_t colour = lv_color_hex( hex );
        if ( d > day ) {
            colour = lv_color_mix( colour, lv_color_black(), 80 );
        }
        arc.color = colour;
        arc.start_angle = -90 + ( d - 1 ) * step + gap;
        arc.end_angle = -90 + d * step - gap;
        lv_draw_arc( layer, &arc );
    }
    if ( day <= 0 ) {
        return;
    }
    const float a = static_cast<float>( ( -90 + ( day - 0.5f ) * 360.0f / length ) * M_PI / 180 );
    lv_draw_triangle_dsc_t mark;
    lv_draw_triangle_dsc_init( &mark );
    mark.color = lv_color_white();
    mark.p[0].x = cx + static_cast<int32_t>( lroundf( 24 * cosf( a ) ) );
    mark.p[0].y = cy + static_cast<int32_t>( lroundf( 24 * sinf( a ) ) );
    mark.p[1].x = cx + static_cast<int32_t>( lroundf( 31 * cosf( a + 0.17f ) ) );
    mark.p[1].y = cy + static_cast<int32_t>( lroundf( 31 * sinf( a + 0.17f ) ) );
    mark.p[2].x = cx + static_cast<int32_t>( lroundf( 31 * cosf( a - 0.17f ) ) );
    mark.p[2].y = cy + static_cast<int32_t>( lroundf( 31 * sinf( a - 0.17f ) ) );
    lv_draw_triangle( layer, &mark );
    char number[12];
    snprintf( number, sizeof( number ), "%d", day );
    lv_draw_label_dsc_t text;
    lv_draw_label_dsc_init( &text );
    text.font = &jetbrains_mono_18;
    text.color = lv_color_white();
    text.align = LV_TEXT_ALIGN_CENTER;
    text.text = number;
    text.text_local = 1;
    const lv_area_t box = { cx - 20, cy - 11, cx + 20, cy + 11 };
    lv_draw_label( layer, &text, &box );
}

// Seven notches around the weekday's letter, from 12 o'clock clockwise: the first n lit on the
// n-th day of the week (Monday one, Sunday seven).
void FacePage::onDrawWeekday( lv_event_t *event )
{
    const FacePage *face = static_cast<FacePage *>( lv_event_get_user_data( event ) );
    if ( face->m_weekdayShown < 0 ) {
        return;
    }
    int32_t cx = 0;
    int32_t cy = 0;
    boxCentre( face->m_weekday, cx, cy );
    drawNotches( lv_event_get_layer( event ), cx, cy, ( 2 << face->m_weekdayShown ) - 1 );
}

// Dots every `step` pixels along the circle of `radius` around (cx, cy) from angle a0 to a1
// (degrees, clockwise from 3 o'clock).
static void drawDottedArc( lv_layer_t *layer, float cx, float cy, float radius, float a0, float a1, float step,
                           lv_color_t colour )
{
    const int count = static_cast<int>( static_cast<float>( M_PI ) / 180.0f * ( a1 - a0 ) * radius / step );
    for ( int k = 0; k <= count; ++k ) {
        const float a = ( a0 + ( a1 - a0 ) * k / ( count > 0 ? count : 1 ) ) * static_cast<float>( M_PI ) / 180.0f;
        drawDot( layer, cx + radius * cosf( a ), cy + radius * sinf( a ), colour );
    }
}

// The Milky Way: the part of the band's circle that MilkyWay::drawn() keeps, as one arc.
static void drawBand( lv_layer_t *layer, int originX, int originY, const MilkyWay::Band &band, bool bright, float clip )
{
    // Around the observer's own angle on the circle: the kept part lies within 60 degrees of it
    // and may pass 0 degrees.
    const float observer = std::atan2( s_horizonY - band.cy, FaceConfig::CentreX - band.cx ) * 180.0f / static_cast<float>( M_PI );
    int first = 1000;
    int last = -1000;
    lv_area_t box = { 10000, 10000, -10000, -10000 };
    for ( int step = -60; step <= 60; ++step ) {
        const float a = ( observer + step ) * static_cast<float>( M_PI ) / 180.0f;
        const float x = band.cx + band.radius * cosf( a );
        const float y = band.cy + band.radius * sinf( a );
        if ( !MilkyWay::drawn( band, x, y, FaceConfig::CentreX, s_horizonY, clip ) ) {
            continue;
        }
        first = LV_MIN( first, step );
        last = LV_MAX( last, step );
        box.x1 = LV_MIN( box.x1, originX + static_cast<int32_t>( x ) - s_bandWidth );
        box.y1 = LV_MIN( box.y1, originY + static_cast<int32_t>( y ) - s_bandWidth );
        box.x2 = LV_MAX( box.x2, originX + static_cast<int32_t>( x ) + s_bandWidth );
        box.y2 = LV_MAX( box.y2, originY + static_cast<int32_t>( y ) + s_bandWidth );
    }
    if ( first > last || !inClip( layer, box ) ) {
        return;
    }
    lv_draw_arc_dsc_t arc;
    lv_draw_arc_dsc_init( &arc );
    arc.color = s_band;
    arc.opa = bright ? 115 : 51;  // 45 % or 20 %
    arc.width = s_bandWidth;
    arc.center.x = originX + static_cast<int32_t>( lroundf( band.cx ) );
    arc.center.y = originY + static_cast<int32_t>( lroundf( band.cy ) );
    arc.radius = static_cast<uint16_t>( band.radius + s_bandWidth / 2 );
    // LVGL takes an end below the start as an arc through 360.
    arc.start_angle = static_cast<int32_t>( lroundf( std::fmod( observer + first + 720, 360.0f ) ) );
    arc.end_angle = static_cast<int32_t>( lroundf( std::fmod( observer + last + 1 + 720, 360.0f ) ) );
    lv_draw_arc( layer, &arc );
}

// The Full arcs' Milky Way: short arcs along the band's circle, each as strong as
// MilkyWay::dialFade() at its middle (faded towards the clock, one end dim).
static void drawDialBand( lv_layer_t *layer, int originX, int originY, const MilkyWay::DialBand &band,
                          const FaceConfig::ClockPlace &place )
{
    const float dialX = FaceConfig::CentreX;
    const float dialY = place.arcY;
    // The circle passes through the dial's centre; the band lies within 100 degrees of it.
    const float through = std::atan2( dialY - band.cy, dialX - band.cx ) * 180.0f / static_cast<float>( M_PI );
    lv_draw_arc_dsc_t arc;
    lv_draw_arc_dsc_init( &arc );
    arc.color = s_band;
    arc.width = MilkyWay::DialWidth;
    arc.center.x = originX + static_cast<int32_t>( lroundf( band.cx ) );
    arc.center.y = originY + static_cast<int32_t>( lroundf( band.cy ) );
    arc.radius = static_cast<uint16_t>( band.radius + MilkyWay::DialWidth / 2 );
    // 2 degrees a piece (about 7 px along the band): 4 showed the steps of the fade, and the
    // frame time while swiping did not change with the number of pieces.
    const int piece = 2;
    for ( int step = -100; step < 100; step += piece ) {
        const float middle = ( through + step + piece / 2.0f ) * static_cast<float>( M_PI ) / 180.0f;
        const float x = band.cx + band.radius * cosf( middle );
        const float y = band.cy + band.radius * sinf( middle );
        const float fade = MilkyWay::dialFade( band, x, y, dialX, dialY, place.arcScale );
        const lv_area_t box = { originX + static_cast<int32_t>( x ) - MilkyWay::DialWidth, originY + static_cast<int32_t>( y ) - MilkyWay::DialWidth,
                                originX + static_cast<int32_t>( x ) + MilkyWay::DialWidth, originY + static_cast<int32_t>( y ) + MilkyWay::DialWidth };
        if ( fade < 0.02f || !inClip( layer, box ) ) {
            continue;
        }
        arc.opa = static_cast<lv_opa_t>( 140 * fade );  // 55 % at full strength
        arc.start_angle = static_cast<int32_t>( lroundf( std::fmod( through + step + 720, 360.0f ) ) );
        arc.end_angle = static_cast<int32_t>( lroundf( std::fmod( through + step + piece + 720, 360.0f ) ) );
        lv_draw_arc( layer, &arc );
    }
}

// The planets on the circle of `radius` around (cx, cy); below the horizon dim (Full arcs) or
// not at all (Half arcs). Saturn gets a short line through it for its ring.
static void drawPlanets( lv_layer_t *layer, const Planets::ArcPlace *places, float cx, float cy, float radius,
                         bool belowShown )
{
    const int count = static_cast<int>( sizeof( s_planetDots ) / sizeof( s_planetDots[0] ) );
    for ( int i = 0; i < count; ++i ) {
        const Planets::ArcPlace &place = places[i];
        if ( !place.known || ( !place.up && !belowShown ) ) {
            continue;
        }
        const PlanetDot &dot = s_planetDots[i];
        lv_color_t colour = lv_color_hex( dot.colour );
        if ( !place.up ) {
            // The dim tone of the Sun's and the Moon's orbits below the horizon.
            colour = lv_color_make( colour.red * 35 / 100, colour.green * 35 / 100, colour.blue * 35 / 100 );
        }
        const float a = place.angle * static_cast<float>( M_PI ) / 180.0f;
        const float x = cx + radius * cosf( a );
        const float y = cy + radius * sinf( a );
        if ( dot.body == Planets::Saturn ) {
            lv_draw_line_dsc_t ring;
            lv_draw_line_dsc_init( &ring );
            ring.color = colour;
            ring.width = 1;
            ring.p1.x = static_cast<int32_t>( lroundf( x ) ) - dot.radius - 4;
            ring.p1.y = static_cast<int32_t>( lroundf( y ) );
            ring.p2.x = static_cast<int32_t>( lroundf( x ) ) + dot.radius + 4;
            ring.p2.y = ring.p1.y;
            lv_draw_line( layer, &ring );
        }
        drawDot( layer, x, y, colour, dot.radius );
    }
}

// The orbits (Full arcs) or the paths over the horizon (Half arcs), the Sun, and the Moon below
// the horizon; the Moon above it is its own object (m_skyMoon).
void FacePage::onDrawArcs( lv_event_t *event )
{
    const FacePage *face = static_cast<FacePage *>( lv_event_get_user_data( event ) );
    lv_layer_t *layer = lv_event_get_layer( event );
    lv_area_t area;
    lv_obj_get_coords( face->m_arcs, &area );
    const float x0 = static_cast<float>( area.x1 );
    const float y0 = static_cast<float>( area.y1 );
    const lv_color_t colours[2] = { s_amber, s_moonLit };
    const lv_color_t dimColours[2] = { s_sunDim, s_moonDim };
    if ( face->m_page.layout == FaceConfig::FullArcs ) {
        const float cx = x0 + FaceConfig::CentreX;
        const float scale = face->m_place.arcScale;
        const float cy = y0 + face->m_place.arcY;
        if ( face->m_dialBand.shown ) {
            drawDialBand( layer, static_cast<int>( x0 ), static_cast<int>( y0 ), face->m_dialBand, face->m_place );
        }
        for ( int i = 0; i < 2; ++i ) {
            const Corners::ArcPlace &body = face->m_bodies[i];
            const float r = s_orbitRadius[i] * scale;
            const bool dial = i == 1 && FaceConfig::moonOrbitScale( face->m_page );
            if ( dial ) {
                // The hours and the minutes of the clock inside, which has no marks.
                for ( int minute = 0; minute < 60; ++minute ) {
                    const float degrees = minute * 6.0f - 90;
                    const float a = degrees * static_cast<float>( M_PI ) / 180.0f;
                    drawDot( layer, cx + r * cosf( a ), cy + r * sinf( a ),
                             Corners::overHorizon( body, degrees ) ? colours[i] : dimColours[i], minute % 5 == 0 ? 3 : 1 );
                }
            }
            if ( body.known ) {
                // Dense above the horizon, sparse below, marks at rise and set; on a wide page as many
                // dots as on a normal one, a little farther apart (the always-on face's shape count).
                if ( !dial ) {
                    drawDottedArc( layer, cx, cy, r, body.rise, body.set, 5 * scale, colours[i] );
                    drawDottedArc( layer, cx, cy, r, body.set, body.rise + 360, 15 * scale, dimColours[i] );
                }
                lv_draw_line_dsc_t mark;
                lv_draw_line_dsc_init( &mark );
                mark.color = colours[i];
                mark.width = 2;
                const float edges[2] = { body.rise, body.set };
                for ( int k = 0; k < 2; ++k ) {
                    const float a = edges[k] * static_cast<float>( M_PI ) / 180.0f;
                    mark.p1.x = static_cast<int32_t>( lroundf( cx + ( r - 6 ) * cosf( a ) ) );
                    mark.p1.y = static_cast<int32_t>( lroundf( cy + ( r - 6 ) * sinf( a ) ) );
                    mark.p2.x = static_cast<int32_t>( lroundf( cx + ( r + 6 ) * cosf( a ) ) );
                    mark.p2.y = static_cast<int32_t>( lroundf( cy + ( r + 6 ) * sinf( a ) ) );
                    lv_draw_line( layer, &mark );
                }
            } else if ( !dial ) {
                // No rise or set near now (no location, or the polar day or night).
                drawDottedArc( layer, cx, cy, r, 0, 360, ( body.alwaysUp ? 5 : 15 ) * scale,
                               body.alwaysUp ? colours[i] : dimColours[i] );
            }
        }
        const Corners::ArcPlace &sun = face->m_bodies[0];
        if ( sun.known ) {
            const float a = sun.angle * static_cast<float>( M_PI ) / 180.0f;
            drawDot( layer, cx + s_orbitRadius[0] * scale * cosf( a ), cy + s_orbitRadius[0] * scale * sinf( a ), sun.up ? s_amber : s_sunDim, 9 );
        }
        const Corners::ArcPlace &moon = face->m_bodies[1];
        if ( moon.known && !moon.up ) {
            const float a = moon.angle * static_cast<float>( M_PI ) / 180.0f;
            drawDot( layer, cx + s_orbitRadius[1] * scale * cosf( a ), cy + s_orbitRadius[1] * scale * sinf( a ), s_moonDim, 8 );
        }
        drawPlanets( layer, face->m_planets, cx, cy, s_planetOrbitRadius * scale, true );
        return;
    }
    if ( face->m_page.layout != FaceConfig::HalfArcs ) {
        return;
    }
    const float cx = x0 + FaceConfig::CentreX;
    // A wide page's paths grow (FaceConfig::clockPlace) with as many dots, as the orbits do.
    const float scale = face->m_place.arcScale;
    const float cy = y0 + face->m_place.arcY;
    if ( face->m_bandShown ) {
        drawBand( layer, static_cast<int>( x0 ), static_cast<int>( y0 ), face->m_band, face->m_bandBright, s_bandClip * scale );
    }
    drawDottedArc( layer, cx, cy, s_pathRadius[0] * scale, 180, 360, 6 * scale, s_amber );
    drawDottedArc( layer, cx, cy, s_pathRadius[1] * scale, 180, 360, 6 * scale, s_moonLit );
    lv_draw_line_dsc_t horizon;
    lv_draw_line_dsc_init( &horizon );
    horizon.color = s_horizon;
    horizon.width = 1;
    const int horizonHalf = static_cast<int>( lroundf( ( FaceConfig::CentreX - s_horizonLeft ) * scale ) );
    horizon.p1.x = static_cast<int32_t>( x0 ) + FaceConfig::CentreX - horizonHalf;
    horizon.p1.y = static_cast<int32_t>( cy );
    horizon.p2.x = static_cast<int32_t>( x0 ) + FaceConfig::CentreX + horizonHalf;
    horizon.p2.y = static_cast<int32_t>( cy );
    lv_draw_line( layer, &horizon );
    const Corners::ArcPlace &sun = face->m_bodies[0];
    if ( sun.known && sun.up ) {
        const float a = sun.angle * static_cast<float>( M_PI ) / 180.0f;
        drawDot( layer, cx + s_pathRadius[0] * scale * cosf( a ), cy + s_pathRadius[0] * scale * sinf( a ), s_amber, 8 );
    }
    drawPlanets( layer, face->m_planets, cx, cy, s_planetPathRadius * scale, false );
}
