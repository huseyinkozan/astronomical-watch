#include "PowerOffWindow.h"

#include "Fonts.h"
#include "Language.h"
#include "Panel.h"
#include "Screen.h"
#include "Styles.h"

static const int s_centreY = Screen::fit( 215, 150 );
static const int s_ringSize = 212;  // with a black rim of 8 px outside the ring
static const int s_ringWidth = 12;
static const int s_symbolSize = 64;
static const int s_symbolWidth = 7;
static const int s_textTop = Screen::fit( 326, 266 );
static const int s_textStep = 38;

static lv_obj_t *createArc( lv_obj_t *parent, int size, int width )
{
    lv_obj_t *arc = lv_arc_create( parent );
    lv_obj_remove_style_all( arc );
    lv_obj_set_size( arc, size, size );
    lv_obj_set_pos( arc, ( Panel::WIDTH - size ) / 2, s_centreY - size / 2 );
    lv_obj_set_style_arc_width( arc, width, LV_PART_MAIN );
    lv_obj_set_style_arc_width( arc, width, LV_PART_INDICATOR );
    lv_obj_set_clickable( arc, false );
    return arc;
}

static lv_obj_t *createLine( lv_obj_t *parent, int index, uint32_t colour )
{
    lv_obj_t *label = lv_label_create( parent );
    Styles::text( label, &jetbrains_mono_26, lv_color_hex( colour ) );
    lv_obj_set_style_bg_color( label, lv_color_black(), 0 );
    lv_obj_set_style_bg_opa( label, LV_OPA_COVER, 0 );
    lv_obj_align( label, LV_ALIGN_TOP_MID, 0, s_textTop + index * s_textStep );
    return label;
}

void PowerOffWindow::build()
{
    m_shade = lv_obj_create( lv_layer_top() );
    lv_obj_remove_style_all( m_shade );
    lv_obj_set_size( m_shade, Panel::WIDTH, Panel::HEIGHT );
    lv_obj_set_style_bg_color( m_shade, lv_color_black(), 0 );
    lv_obj_set_style_bg_opa( m_shade, LV_OPA_80, 0 );
    lv_obj_set_scrollable( m_shade, false );
    // Catches the presses: the page under it gets none.
    lv_obj_set_clickable( m_shade, true );

    m_ring = createArc( m_shade, s_ringSize, s_ringWidth );
    lv_obj_set_style_pad_all( m_ring, 8, LV_PART_MAIN );
    lv_obj_set_style_bg_color( m_ring, lv_color_black(), LV_PART_MAIN );
    lv_obj_set_style_bg_opa( m_ring, LV_OPA_COVER, LV_PART_MAIN );
    lv_obj_set_style_radius( m_ring, LV_RADIUS_CIRCLE, LV_PART_MAIN );
    lv_obj_set_style_arc_color( m_ring, lv_color_hex( 0x404040 ), LV_PART_MAIN );
    lv_obj_set_style_arc_color( m_ring, lv_color_hex( 0xFFB040 ), LV_PART_INDICATOR );
    lv_arc_set_rotation( m_ring, 270 );
    lv_arc_set_bg_angles( m_ring, 0, 360 );
    lv_arc_set_range( m_ring, 0, 1000 );

    // The power symbol: an arc open at the top and a stem through the opening.
    lv_obj_t *symbol = createArc( m_shade, s_symbolSize, s_symbolWidth );
    lv_obj_set_style_arc_color( symbol, lv_color_white(), LV_PART_MAIN );
    lv_obj_set_style_arc_rounded( symbol, true, LV_PART_MAIN );
    lv_obj_set_style_arc_opa( symbol, LV_OPA_TRANSP, LV_PART_INDICATOR );
    lv_arc_set_bg_angles( symbol, 305, 235 );
    lv_obj_t *stem = lv_obj_create( m_shade );
    lv_obj_remove_style_all( stem );
    lv_obj_set_size( stem, s_symbolWidth, 38 );
    lv_obj_set_pos( stem, ( Panel::WIDTH - s_symbolWidth ) / 2, s_centreY - 40 );
    lv_obj_set_style_bg_color( stem, lv_color_white(), 0 );
    lv_obj_set_style_bg_opa( stem, LV_OPA_COVER, 0 );
    lv_obj_set_style_radius( stem, 3, 0 );

    m_title = createLine( m_shade, 0, 0xFFFFFF );
    lv_label_set_text_static( m_title, Language::text( Language::PoweringOff ) );
    m_hint = createLine( m_shade, 1, 0xA0A0A0 );
    lv_label_set_text_static( m_hint, Language::text( Language::ReleaseToCancel ) );
    m_alarm = createLine( m_shade, 2, 0xFFB040 );
    lv_label_set_text_static( m_alarm, Language::text( Language::AlarmWillNotRing ) );
}

void PowerOffWindow::show( int permille, bool alarmLost )
{
    if ( m_shade == nullptr ) {
        build();
        lv_obj_set_hidden( m_alarm, !alarmLost );
    }
    lv_arc_set_value( m_ring, permille );
}

void PowerOffWindow::showDone()
{
    show( 1000, false );
    lv_obj_set_style_bg_opa( m_shade, LV_OPA_COVER, 0 );
    lv_label_set_text_static( m_title, Language::text( Language::PoweredOff ) );
    lv_label_set_text_static( m_hint, Language::text( Language::ReleaseKey ) );
    lv_obj_set_hidden( m_alarm, true );
}

void PowerOffWindow::hide()
{
    if ( m_shade != nullptr ) {
        lv_obj_delete( m_shade );
        m_shade = nullptr;
    }
}
