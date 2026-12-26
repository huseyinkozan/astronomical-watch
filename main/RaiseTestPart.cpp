#include "RaiseTestPart.h"

#include <cstdio>
#include <cstring>

#include "Fonts.h"
#include "Language.h"
#include "Screen.h"
#include "StackPage.h"
#include "Styles.h"
#include "esp_timer.h"

// Mock G: the title button, the dial (2 px per degree) with the screen-up mark at its middle and
// the look cone above it, the line and the hint below.
static const int s_tickMs = 40;  // 25 updates a second, as the spirit level
static const int s_dialTop = Screen::fit( 100, 72 );
static const int s_dialHeight = Screen::fit( 270, 240 );
static const int s_pxPerDeg = 2;
static const int s_lookTiltDeg = 30;
static const int s_outerDeg = 45;

static const Language::Text s_levels[4] = { Language::Off, Language::RaiseLow, Language::RaiseMedium,
                                            Language::RaiseHigh };

static int level( const Settings &settings )
{
    const int value = settings.value( Settings::RaiseWake );
    return value >= 0 && value < 4 ? value : 0;
}

void RaiseTestPart::build( lv_obj_t *part, lv_obj_t *tile, Settings &settings, Motion *motion, ListPicker &picker,
                           Changed changed, void *user )
{
    m_settings = &settings;
    m_motion = motion;
    m_picker = &picker;
    m_tile = tile;
    m_changed = changed;
    m_user = user;

    lv_obj_t *button = lv_button_create( part );
    Styles::button( button );
    lv_obj_set_size( button, 240, 44 );
    lv_obj_set_pos( button, ( StackPage::PartWidth - 240 ) / 2, Screen::fit( 50, 30 ) );
    lv_obj_set_press_lock( button, false );
    lv_obj_add_event_cb( button, onTitle, LV_EVENT_CLICKED, this );
    m_title = lv_label_create( button );
    Styles::text( m_title, &jetbrains_mono_18, lv_color_white() );
    lv_obj_center( m_title );

    m_dial = lv_obj_create( part );
    lv_obj_remove_style_all( m_dial );
    lv_obj_set_pos( m_dial, 0, s_dialTop );
    lv_obj_set_size( m_dial, StackPage::PartWidth, s_dialHeight );
    lv_obj_set_clickable( m_dial, false );
    lv_obj_set_scrollable( m_dial, false );
    lv_obj_add_event_cb( m_dial, onDrawDial, LV_EVENT_DRAW_MAIN, this );

    m_line = lv_label_create( part );
    lv_obj_set_width( m_line, StackPage::PartWidth );
    lv_obj_set_style_text_align( m_line, LV_TEXT_ALIGN_CENTER, 0 );
    lv_obj_set_pos( m_line, 0, Screen::fit( 372, 314 ) );
    lv_obj_t *hint = lv_label_create( part );
    Styles::text( hint, &jetbrains_mono_16, lv_color_hex( 0x5A5A5A ) );
    lv_label_set_text( hint, Language::text( Language::RaiseTestHint ) );
    lv_obj_align( hint, LV_ALIGN_TOP_MID, 0, Screen::fit( 410, 350 ) );

    m_timer = lv_timer_create( onTick, s_tickMs, this );
    lv_timer_pause( m_timer );
    m_shown = false;
    m_found = 0;
    showTexts();
}

void RaiseTestPart::forget()
{
    if ( m_timer != nullptr ) {
        lv_timer_delete( m_timer );
    }
    m_timer = nullptr;
    m_title = nullptr;
    m_dial = nullptr;
    m_line = nullptr;
    m_shown = false;
}

void RaiseTestPart::setShown( bool shown )
{
    if ( m_timer == nullptr || m_motion == nullptr ||
         ( shown == m_shown && m_motion->streaming() == shown ) ) {
        return;
    }
    m_shown = shown;
    m_motion->setStreaming( shown );
    if ( shown ) {
        // The value 3 turns the picture (the watch worn the other way round); 1 and 2 mirror it
        // for a look through a mirror and leave the sensor's axes as they are.
        m_detect.reset( level( *m_settings ), m_settings->value( Settings::Mirror ) == 3 );
        m_found = 0;
        m_sampled = false;
        lv_timer_resume( m_timer );
    } else {
        lv_timer_pause( m_timer );
    }
    showTexts();
}

void RaiseTestPart::refresh()
{
    if ( m_title == nullptr ) {
        return;
    }
    if ( m_shown ) {
        m_detect.reset( level( *m_settings ), m_settings->value( Settings::Mirror ) == 3 );
        m_found = 0;
    }
    showTexts();
}

void RaiseTestPart::showTexts()
{
    if ( m_title == nullptr ) {
        return;
    }
    const int sensitivity = level( *m_settings );
    char text[48];
    snprintf( text, sizeof( text ), Language::text( Language::RaiseTestTitle ), Language::text( s_levels[sensitivity] ) );
    lv_label_set_text( m_title, text );
    if ( sensitivity == 0 ) {
        Styles::text( m_line, &jetbrains_mono_26, lv_color_hex( 0xA0A0A0 ) );
        lv_label_set_text( m_line, Language::text( Language::RaiseTestOff ) );
    } else if ( m_found > 0 ) {
        Styles::text( m_line, &jetbrains_mono_26, lv_color_hex( 0x3CD25A ) );
        snprintf( text, sizeof( text ), Language::text( Language::RaiseTestFound ), m_found );
        lv_label_set_text( m_line, text );
    } else {
        Styles::text( m_line, &jetbrains_mono_26, lv_color_white() );
        lv_label_set_text( m_line, Language::text( Language::RaiseTestPrompt ) );
    }
}

void RaiseTestPart::onTick( lv_timer_t *timer )
{
    RaiseTestPart *self = static_cast<RaiseTestPart *>( lv_timer_get_user_data( timer ) );
    int16_t mg[3] = {};
    if ( !self->m_shown || self->m_motion->readLatest( mg ) != ESP_OK ) {
        return;
    }
    // Off: the dial still follows the watch, nothing is detected.
    const bool found = self->m_detect.add( esp_timer_get_time() / 1000, mg ) && level( *self->m_settings ) != 0;
    self->m_detect.dial( self->m_dotX, self->m_dotY );
    self->m_sampled = true;
    lv_obj_invalidate( self->m_dial );
    if ( found ) {
        ++self->m_found;
        self->showTexts();
    }
}

void RaiseTestPart::onTitle( lv_event_t *event )
{
    static_cast<RaiseTestPart *>( lv_event_get_user_data( event ) )->openList();
}

void RaiseTestPart::openList()
{
    const char *values[4] = {};
    for ( int i = 0; i < 4; ++i ) {
        values[i] = Language::text( s_levels[i] );
    }
    m_picker->open( m_tile, Language::text( Language::RaiseRow ), values, 4, level( *m_settings ), onChosen, this );
}

void RaiseTestPart::onChosen( void *user, int index )
{
    RaiseTestPart *self = static_cast<RaiseTestPart *>( user );
    self->m_settings->setValue( Settings::RaiseWake, index );
    self->refresh();
    if ( self->m_changed != nullptr ) {
        self->m_changed( self->m_user );
    }
}

void RaiseTestPart::onDrawDial( lv_event_t *event )
{
    const RaiseTestPart *self = static_cast<RaiseTestPart *>( lv_event_get_user_data( event ) );
    lv_layer_t *layer = lv_event_get_layer( event );
    lv_area_t area;
    lv_obj_get_coords( self->m_dial, &area );
    // The look axis's point, and screen-up (the "+") the look tilt below it.
    const int cx = ( area.x1 + area.x2 ) / 2;
    const int lookY = area.y1 + 120;
    const int upY = lookY + s_lookTiltDeg * s_pxPerDeg;
    const int cone = RaiseDetect::params( level( *self->m_settings ) ).coneDeg * s_pxPerDeg;

    lv_draw_arc_dsc_t arc;
    lv_draw_arc_dsc_init( &arc );
    arc.center.x = cx;
    arc.center.y = lookY;
    // The outer limit, dashed: short arcs every 24 degrees.
    arc.color = lv_color_hex( 0x464646 );
    arc.width = 2;
    arc.radius = s_outerDeg * s_pxPerDeg;
    for ( int a = 0; a < 360; a += 24 ) {
        arc.start_angle = a;
        arc.end_angle = a + 8;
        lv_draw_arc( layer, &arc );
    }
    // The cone: green while the watch is inside it.
    arc.color = self->m_detect.inside() && self->m_shown ? lv_color_hex( 0x3CD25A ) : lv_color_hex( 0x6E6E6E );
    arc.width = 3;
    arc.radius = cone;
    arc.start_angle = 0;
    arc.end_angle = 360;
    lv_draw_arc( layer, &arc );

    lv_draw_line_dsc_t line;
    lv_draw_line_dsc_init( &line );
    line.color = lv_color_hex( 0x5A5A5A );
    line.width = 2;
    line.p1.x = cx - 6;
    line.p1.y = upY;
    line.p2.x = cx + 6;
    line.p2.y = upY;
    lv_draw_line( layer, &line );
    line.p1.x = cx;
    line.p1.y = upY - 6;
    line.p2.x = cx;
    line.p2.y = upY + 6;
    lv_draw_line( layer, &line );

    if ( !self->m_shown || !self->m_sampled ) {
        return;
    }
    // The dot: toward the face is up, along the forearm sideways; kept inside the dial.
    int x = cx + self->m_dotY * s_pxPerDeg / 10;
    int y = lookY - self->m_dotX * s_pxPerDeg / 10;
    x = x < area.x1 + 10 ? area.x1 + 10 : ( x > area.x2 - 10 ? area.x2 - 10 : x );
    y = y < area.y1 + 10 ? area.y1 + 10 : ( y > area.y2 - 10 ? area.y2 - 10 : y );
    const lv_area_t dot = { x - 8, y - 8, x + 8, y + 8 };
    lv_draw_rect_dsc_t rect;
    lv_draw_rect_dsc_init( &rect );
    rect.radius = LV_RADIUS_CIRCLE;
    rect.bg_color = lv_color_white();
    lv_draw_rect( layer, &rect, &dot );
}

bool RaiseTestPart::press( const char *name )
{
    if ( strcmp( name, "sens" ) == 0 && m_title != nullptr ) {
        openList();
        return true;
    }
    return false;
}
