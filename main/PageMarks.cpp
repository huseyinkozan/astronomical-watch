#include "PageMarks.h"

#include "Corners.h"
#include "Panel.h"

// In line with the corner gauges: their 5 px band (radius 113 to 117 around the corner circle's
// centre) continued along the straight right (or bottom) edge.
static const int s_width = 5;
static const int s_x = Panel::WIDTH - 1 - Corners::CornerRadius + Corners::OuterRadius - s_width + 1;
static const int s_y = Panel::HEIGHT - 1 - Corners::CornerRadius + Corners::OuterRadius - s_width + 1;
// Clear of the gauges' ends, which lie at the corner circles' centres.
static const int s_gapToGauge = 10;
static const int s_top = Corners::CornerRadius + s_gapToGauge;
static const int s_bottom = Panel::HEIGHT - 1 - Corners::CornerRadius - s_gapToGauge;
static const int s_left = Corners::CornerRadius + s_gapToGauge;
static const int s_right = Panel::WIDTH - 1 - Corners::CornerRadius - s_gapToGauge;
static const int s_gap = 6;  // between the marks
static const int s_shortest = 4;
static const uint32_t s_current = 0xD0D0D0;
static const uint32_t s_other = 0x303030;
static const uint32_t s_flashMs = 1200;

// The object over the marks' span; they are drawn on it (one object: dozens would take too much heap).
void PageMarks::create( lv_obj_t *parent )
{
    m_object = lv_obj_create( parent );
    lv_obj_remove_style_all( m_object );
    lv_obj_set_clickable( m_object, false );
    lv_obj_set_pos( m_object, m_horizontal ? s_left : s_x, m_horizontal ? s_y : s_top );
    lv_obj_set_size( m_object, m_horizontal ? s_right - s_left + 1 : s_width, m_horizontal ? s_width : s_bottom - s_top + 1 );
    lv_obj_add_event_cb( m_object, onDraw, LV_EVENT_DRAW_MAIN, this );
}

void PageMarks::build( lv_obj_t *parent, int count, bool horizontal )
{
    m_horizontal = horizontal;
    create( parent );
    setCount( count );
    show( 0 );
}

void PageMarks::setCount( int count )
{
    m_count = count < 1 ? 1 : count;
    lv_obj_invalidate( m_object );
}

void PageMarks::show( int index )
{
    m_current = index;
    lv_obj_invalidate( m_object );
}

void PageMarks::onDraw( lv_event_t *event )
{
    const PageMarks *marks = static_cast<const PageMarks *>( lv_event_get_user_data( event ) );
    lv_area_t all = {};
    lv_obj_get_coords( marks->m_object, &all );
    lv_draw_rect_dsc_t rect;
    lv_draw_rect_dsc_init( &rect );
    const int span = marks->m_horizontal ? all.x2 - all.x1 + 1 : all.y2 - all.y1 + 1;
    const int count = marks->m_scrollLength > 0 ? 2 : marks->m_count;
    for ( int i = 0; i < count; ++i ) {
        int start = 0;
        int length = span;
        bool light = i == marks->m_current;
        if ( marks->m_scrollLength > 0 ) {
            // The track, then the light part over it.
            light = i == 1;
            start = light ? marks->m_scrollStart : 0;
            length = light ? marks->m_scrollLength : span;
        } else {
            // Bars that become dots as they grow in number, a third of each one's room at most between them.
            const int room = ( span + s_gap ) / count;
            const int gap = room / 3 < s_gap ? room / 3 : s_gap;
            start = i * ( span + gap ) / count;
            length = ( i + 1 ) * ( span + gap ) / count - gap - start;
        }
        // The light one stays easy to see among dots of 2 or 3 pixels.
        if ( light && length < s_shortest ) {
            start = start < span - s_shortest ? start : span - s_shortest;
            length = s_shortest;
        }
        lv_area_t area = all;
        if ( marks->m_horizontal ) {
            area.x1 = all.x1 + start;
            area.x2 = area.x1 + length - 1;
        } else {
            area.y1 = all.y1 + start;
            area.y2 = area.y1 + length - 1;
        }
        rect.bg_color = lv_color_hex( light ? s_current : s_other );
        lv_draw_rect( lv_event_get_layer( event ), &rect, &area );
    }
}

void PageMarks::flash( int index )
{
    show( index );
    setVisible( true );
    if ( m_hideTimer == nullptr ) {
        m_hideTimer = lv_timer_create( onHide, s_flashMs, this );
        lv_timer_set_repeat_count( m_hideTimer, 1 );
        lv_timer_set_auto_delete( m_hideTimer, false );
    } else {
        lv_timer_set_repeat_count( m_hideTimer, 1 );
        lv_timer_reset( m_hideTimer );
        lv_timer_resume( m_hideTimer );
    }
}

void PageMarks::setVisible( bool visible )
{
    lv_obj_set_hidden( m_object, !visible );
}

void PageMarks::onHide( lv_timer_t *timer )
{
    static_cast<PageMarks *>( lv_timer_get_user_data( timer ) )->setVisible( false );
}

void PageMarks::buildScroll( lv_obj_t *parent )
{
    create( parent );
    showScroll( 0, 1, 1 );
}

void PageMarks::showScroll( int top, int visible, int total )
{
    const int span = s_bottom - s_top + 1;
    // At least as long as a mark of eight, so that it stays easy to see.
    const int shortest = ( span - 7 * s_gap ) / 8;
    int length = total > visible ? span * visible / total : span;
    length = length < shortest ? shortest : length;
    int y = total > visible ? ( span - length ) * top / ( total - visible ) : 0;
    // The list's elastic ends move past the range for a moment.
    y = y < 0 ? 0 : ( y > span - length ? span - length : y );
    m_scrollStart = y;
    m_scrollLength = length;
    lv_obj_invalidate( m_object );
}

void PageMarks::forget()
{
    if ( m_hideTimer != nullptr ) {
        lv_timer_delete( m_hideTimer );
        m_hideTimer = nullptr;
    }
    m_object = nullptr;
    m_count = 0;
}
