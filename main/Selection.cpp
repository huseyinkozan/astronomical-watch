#include "Selection.h"

#include <cstdint>

#include "Fonts.h"

static const int s_switchWidth = 60;
static const int s_switchHeight = 32;
static const int s_selectorHalf = 62;
static const int s_selectorHeight = 36;

static lv_obj_t *plainObject( lv_obj_t *parent, int width, int height )
{
    lv_obj_t *object = lv_obj_create( parent );
    lv_obj_remove_style_all( object );
    lv_obj_set_size( object, width, height );
    lv_obj_set_clickable( object, false );
    lv_obj_set_scrollable( object, false );
    return object;
}

static void onDrawSwitch( lv_event_t *event )
{
    lv_obj_t *sw = static_cast<lv_obj_t *>( lv_event_get_current_target( event ) );
    lv_layer_t *layer = lv_event_get_layer( event );
    const bool on = reinterpret_cast<intptr_t>( lv_obj_get_user_data( sw ) ) != 0;
    lv_area_t area;
    lv_obj_get_coords( sw, &area );
    lv_draw_rect_dsc_t pill;
    lv_draw_rect_dsc_init( &pill );
    pill.radius = LV_RADIUS_CIRCLE;
    pill.bg_color = lv_color_hex( on ? 0x3CD25A : 0x3C3C3C );
    lv_draw_rect( layer, &pill, &area );
    const int knob = s_switchHeight - 8;
    const int x = on ? area.x2 - 4 - knob : area.x1 + 4;
    const lv_area_t knobArea = { x, area.y1 + 4, x + knob - 1, area.y1 + 4 + knob - 1 };
    lv_draw_rect_dsc_t dot;
    lv_draw_rect_dsc_init( &dot );
    dot.radius = LV_RADIUS_CIRCLE;
    dot.bg_color = lv_color_white();
    lv_draw_rect( layer, &dot, &knobArea );
}

lv_obj_t *Selection::createSwitch( lv_obj_t *parent, bool on )
{
    lv_obj_t *sw = plainObject( parent, s_switchWidth, s_switchHeight );
    lv_obj_add_event_cb( sw, onDrawSwitch, LV_EVENT_DRAW_MAIN, nullptr );
    setSwitch( sw, on );
    return sw;
}

void Selection::setSwitch( lv_obj_t *sw, bool on )
{
    lv_obj_set_user_data( sw, reinterpret_cast<void *>( static_cast<intptr_t>( on ? 1 : 0 ) ) );
    lv_obj_invalidate( sw );
}

lv_obj_t *Selection::createSelector( lv_obj_t *parent, const char *left, const char *right, int chosen )
{
    // Each half as wide as the longer text needs ("Right" is wider than "Sağ"): the font is
    // monospaced, so characters (not UTF-8 bytes) times one glyph's width.
    const int glyph = lv_font_get_glyph_width( &jetbrains_mono_26, 'M', 0 );
    int half = s_selectorHalf;
    const char *texts[2] = { left, right };
    for ( int i = 0; i < 2; ++i ) {
        int characters = 0;
        for ( const char *c = texts[i]; *c != '\0'; ++c ) {
            characters += ( static_cast<unsigned char>( *c ) & 0xC0 ) != 0x80 ? 1 : 0;
        }
        const int width = characters * glyph + 6;
        half = width > half ? width : half;
    }
    lv_obj_t *selector = plainObject( parent, 2 * half, s_selectorHeight );
    lv_obj_set_style_radius( selector, 10, 0 );
    lv_obj_set_style_border_width( selector, 2, 0 );
    lv_obj_set_style_border_color( selector, lv_color_hex( 0xA0A0A0 ), 0 );
    for ( int i = 0; i < 2; ++i ) {
        lv_obj_t *part = lv_label_create( selector );
        lv_obj_set_size( part, half, s_selectorHeight );
        lv_obj_set_pos( part, i * half, 0 );
        lv_obj_set_style_radius( part, 10, 0 );
        lv_obj_set_style_text_align( part, LV_TEXT_ALIGN_CENTER, 0 );
        lv_obj_set_style_text_font( part, &jetbrains_mono_26, 0 );
        lv_obj_set_style_pad_top( part, ( s_selectorHeight - jetbrains_mono_26.line_height ) / 2, 0 );
        lv_label_set_text_static( part, texts[i] );
        lv_obj_set_clickable( part, false );
    }
    setSelector( selector, chosen );
    return selector;
}

void Selection::setSelector( lv_obj_t *selector, int chosen )
{
    for ( int i = 0; i < 2; ++i ) {
        lv_obj_t *half = lv_obj_get_child( selector, i );
        const bool on = i == chosen;
        lv_obj_set_style_bg_opa( half, on ? LV_OPA_COVER : LV_OPA_TRANSP, 0 );
        lv_obj_set_style_bg_color( half, lv_color_white(), 0 );
        lv_obj_set_style_text_color( half, on ? lv_color_black() : lv_color_hex( 0xA0A0A0 ), 0 );
    }
}

static void onDrawChevron( lv_event_t *event )
{
    lv_obj_t *chevron = static_cast<lv_obj_t *>( lv_event_get_current_target( event ) );
    lv_layer_t *layer = lv_event_get_layer( event );
    lv_area_t area;
    lv_obj_get_coords( chevron, &area );
    lv_draw_line_dsc_t line;
    lv_draw_line_dsc_init( &line );
    line.color = lv_color_hex( 0xA0A0A0 );
    line.width = 3;
    line.round_start = 1;
    line.round_end = 1;
    const int midY = ( area.y1 + area.y2 ) / 2;
    line.p1.x = area.x1 + 1;
    line.p1.y = area.y1 + 1;
    line.p2.x = area.x2 - 1;
    line.p2.y = midY;
    lv_draw_line( layer, &line );
    line.p1.y = area.y2 - 1;
    lv_draw_line( layer, &line );
}

lv_obj_t *Selection::createChevron( lv_obj_t *parent )
{
    lv_obj_t *chevron = plainObject( parent, 10, 18 );
    lv_obj_add_event_cb( chevron, onDrawChevron, LV_EVENT_DRAW_MAIN, nullptr );
    return chevron;
}
