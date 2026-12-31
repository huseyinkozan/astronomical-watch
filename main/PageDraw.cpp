#include "PageDraw.h"

#include <cmath>
#include <cstdio>
#include <ctime>

#include "Fonts.h"
#include "Language.h"
#include "Screen.h"
#include "StackPage.h"
#include "TableText.h"

// For the upright and the turned picture.
static const int s_titleY = Screen::fit( 88, 64 );
static const int s_placeY = Screen::fit( 427, 358 );
static const int s_sourceY = Screen::fit( 445, 376 );
const int PageDraw::SidewaysY = Screen::fit( 403, 336 );

lv_point_t PageDraw::origin( lv_event_t *event )
{
    lv_area_t coords = {};
    lv_obj_get_coords( static_cast<lv_obj_t *>( lv_event_get_current_target( event ) ), &coords );
    return { coords.x1, coords.y1 - StackPage::HeaderPad };
}

void PageDraw::text( lv_layer_t *layer, const lv_point_t &origin, const lv_font_t *font, int x, int y, Anchor anchor, uint32_t colour,
                     const char *text )
{
    lv_draw_label_dsc_t label;
    lv_draw_label_dsc_init( &label );
    label.font = font;
    label.color = lv_color_hex( colour );
    label.text = text;
    // The drawing may run after the caller's buffer is gone.
    label.text_local = 1;
    label.align = anchor == Left ? LV_TEXT_ALIGN_LEFT : ( anchor == Middle ? LV_TEXT_ALIGN_CENTER : LV_TEXT_ALIGN_RIGHT );
    const int width = StackPage::PartWidth;
    const int left = origin.x + ( anchor == Left ? x : ( anchor == Middle ? x - width / 2 : x - width ) );
    const int top = origin.y + y - font->line_height / 2;
    const lv_area_t area = { left, top, left + width - 1, top + font->line_height - 1 };
    lv_draw_label( layer, &label, &area );
}

void PageDraw::box( lv_layer_t *layer, const lv_point_t &origin, float x0, float y0, float x1, float y1, uint32_t colour, int radius )
{
    lv_draw_rect_dsc_t box;
    lv_draw_rect_dsc_init( &box );
    box.bg_color = lv_color_hex( colour );
    box.radius = radius;
    const lv_area_t area = { origin.x + static_cast<int32_t>( lroundf( x0 ) ), origin.y + static_cast<int32_t>( lroundf( y0 ) ),
                             origin.x + static_cast<int32_t>( lroundf( x1 ) ), origin.y + static_cast<int32_t>( lroundf( y1 ) ) };
    lv_draw_rect( layer, &box, &area );
}

void PageDraw::line( lv_layer_t *layer, const lv_point_t &origin, float x0, float y0, float x1, float y1, uint32_t colour, float width )
{
    lv_draw_line_dsc_t line;
    lv_draw_line_dsc_init( &line );
    line.color = lv_color_hex( colour );
    line.width = static_cast<int32_t>( lroundf( width ) );
    line.round_start = 1;
    line.round_end = 1;
    line.p1.x = origin.x + lroundf( x0 );
    line.p1.y = origin.y + lroundf( y0 );
    line.p2.x = origin.x + lroundf( x1 );
    line.p2.y = origin.y + lroundf( y1 );
    lv_draw_line( layer, &line );
}

void PageDraw::title( lv_layer_t *layer, const lv_point_t &origin, const char *text )
{
    PageDraw::text( layer, origin, &jetbrains_mono_26, StackPage::PartWidth / 2, s_titleY, Middle, Grey, text );
}

void PageDraw::source( lv_layer_t *layer, const lv_point_t &origin, const char *place, int latitude, int longitude, int64_t takenAt,
                       int64_t now, int utcOffsetMinutes, const char *name, int lower )
{
    PageDraw::place( layer, origin, place, latitude, longitude, lower );
    taken( layer, origin, takenAt, now, utcOffsetMinutes, name, lower );
}

void PageDraw::place( lv_layer_t *layer, const lv_point_t &origin, const char *place, int latitude, int longitude, int lower )
{
    char line[64];
    if ( place[0] != '\0' ) {
        // Clear of the two lower corners.
        TableText::fitWithDots( place, 20, line, sizeof( line ) );
    } else {
        snprintf( line, sizeof( line ), "%.1f, %.1f", latitude / 10.0, longitude / 10.0 );
    }
    text( layer, origin, &jetbrains_mono_16, StackPage::PartWidth / 2, s_placeY + lower, Middle, Grey, line );
}

void PageDraw::sideways( lv_layer_t *layer, const lv_point_t &origin )
{
    const int middle = StackPage::PartWidth / 2;
    text( layer, origin, &jetbrains_mono_26, middle - 100, SidewaysY, Middle, Grey, "<" );
    text( layer, origin, &jetbrains_mono_26, middle + 100, SidewaysY, Middle, Grey, ">" );
}

void PageDraw::note( lv_layer_t *layer, const lv_point_t &origin, const char *line, int lower )
{
    text( layer, origin, &jetbrains_mono_16, StackPage::PartWidth / 2, s_sourceY + lower, Middle, Dim, line );
}

void PageDraw::taken( lv_layer_t *layer, const lv_point_t &origin, int64_t takenAt, int64_t now, int utcOffsetMinutes, const char *name, int lower )
{
    char line[64];
    const time_t taken = static_cast<time_t>( takenAt + utcOffsetMinutes * 60 );
    tm fields = {};
    gmtime_r( &taken, &fields );
    int length = 0;
    if ( taken / 86400 != ( now + utcOffsetMinutes * 60 ) / 86400 ) {
        length = snprintf( line, sizeof( line ), "%d %s ", fields.tm_mday, Language::shortMonth( fields.tm_mon + 1 ) );
    }
    snprintf( line + length, sizeof( line ) - length, "%02d:%02d  %s", fields.tm_hour, fields.tm_min, name );
    note( layer, origin, line, lower );
}

void PageDraw::ring( lv_layer_t *layer, const lv_point_t &origin, float x, float y, float radius, uint32_t colour )
{
    lv_draw_arc_dsc_t arc;
    lv_draw_arc_dsc_init( &arc );
    arc.color = lv_color_hex( colour );
    arc.width = 1;
    arc.center.x = origin.x + lroundf( x );
    arc.center.y = origin.y + lroundf( y );
    arc.radius = static_cast<uint16_t>( lroundf( radius ) );
    arc.start_angle = 0;
    arc.end_angle = 360;
    lv_draw_arc( layer, &arc );
}

lv_obj_t *PageDraw::drawing( lv_obj_t *part, int index, lv_event_cb_t onDraw, void *user )
{
    lv_obj_t *object = lv_obj_create( part );
    lv_obj_remove_style_all( object );
    lv_obj_set_size( object, LV_PCT( 100 ), LV_PCT( 100 ) );
    lv_obj_set_clickable( object, false );
    lv_obj_set_scrollable( object, false );
    lv_obj_set_user_data( object, reinterpret_cast<void *>( static_cast<intptr_t>( index ) ) );
    lv_obj_add_event_cb( object, onDraw, LV_EVENT_DRAW_MAIN, user );
    return object;
}
