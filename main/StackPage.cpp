#include "StackPage.h"

#include "Styles.h"
#include "Fonts.h"
#include "Panel.h"
#include "PartOrder.h"

static const uint32_t s_slideMs = 250;
// The line under the page name: straight at s_lineY between the upper ends of the two corner
// gauges (about 122 px from the sides), bending up to them with this radius.
static const int s_lineY = 36;
static const int s_lineEnd = 122;
static const int s_lineBend = 16;
static const lv_color_t s_lineColour = LV_COLOR_MAKE( 0x5A, 0x5A, 0x60 );

static void setTranslateY( void *object, int32_t y )
{
    lv_obj_set_style_translate_y( static_cast<lv_obj_t *>( object ), y, 0 );
}

static void hideAfterSlide( lv_anim_t *animation )
{
    lv_obj_t *part = static_cast<lv_obj_t *>( lv_anim_get_user_data( animation ) );
    lv_obj_set_hidden( part, true );
    lv_obj_set_style_translate_y( part, 0, 0 );
}

// Moves `part` vertically from `from` to `to` pixels; `hide` hides it at the end.
static void slide( lv_obj_t *part, int from, int to, bool hide )
{
    lv_anim_t animation;
    lv_anim_init( &animation );
    lv_anim_set_var( &animation, part );
    lv_anim_set_user_data( &animation, part );
    lv_anim_set_exec_cb( &animation, setTranslateY );
    lv_anim_set_values( &animation, from, to );
    lv_anim_set_duration( &animation, s_slideMs );
    lv_anim_set_path_cb( &animation, lv_anim_path_ease_out );
    if ( hide ) {
        lv_anim_set_completed_cb( &animation, hideAfterSlide );
    }
    lv_anim_start( &animation );
}

void StackPage::build( lv_obj_t *tile, int count, const char *title )
{
    m_count = count > MaxParts ? MaxParts : count;
    m_tile = tile;
    lv_obj_set_scrollable( tile, false );
    // LVGL sends a gesture to the first ancestor that does not pass it on, so the tile keeps it.
    lv_obj_set_gesture_bubble( tile, false );
    lv_obj_add_event_cb( tile, onGesture, LV_EVENT_GESTURE, this );
    for ( int i = 0; i < m_count; ++i ) {
        lv_obj_t *part = lv_obj_create( tile );
        lv_obj_remove_style_all( part );
        lv_obj_set_pos( part, ( Panel::WIDTH - PartWidth ) / 2, 0 );
        lv_obj_set_size( part, PartWidth, Panel::HEIGHT );
        lv_obj_set_scrollable( part, false );
        // Not clickable: presses and swipes go to the tile (the rows in it still take taps).
        lv_obj_set_clickable( part, false );
        lv_obj_set_style_pad_top( part, HeaderPad, 0 );
        m_parts[i] = part;
        m_order[i] = i;
    }
    m_shown = m_count;
    // After the parts, so that it stays over them while they slide.
    buildHeader( tile, title, &m_headerLine, &m_headerName );
    m_swipeLocked = false;
    // A single part needs no marks.
    if ( m_count > 1 ) {
        m_marks.build( tile, m_count );
    }
    show( 0, 0 );
}

void StackPage::buildHeader( lv_obj_t *tile, const char *title, lv_obj_t **lineObject, lv_obj_t **nameObject )
{
    lv_obj_t *line = lv_obj_create( tile );
    lv_obj_remove_style_all( line );
    lv_obj_set_size( line, Panel::WIDTH, s_lineY + 4 );
    lv_obj_set_clickable( line, false );
    lv_obj_add_event_cb( line, onDrawHeaderLine, LV_EVENT_DRAW_MAIN, nullptr );

    lv_obj_t *name = lv_label_create( tile );
    Styles::text( name, &jetbrains_mono_26, lv_color_white() );
    lv_label_set_text( name, title );
    lv_obj_align( name, LV_ALIGN_TOP_MID, 0, 2 );
    lv_obj_set_clickable( name, false );
    if ( lineObject != nullptr ) {
        *lineObject = line;
    }
    if ( nameObject != nullptr ) {
        *nameObject = name;
    }
}

void StackPage::setSwipeLocked( bool locked )
{
    m_swipeLocked = locked;
}

void StackPage::setHeaderHidden( bool hidden )
{
    if ( m_headerLine != nullptr ) {
        lv_obj_set_hidden( m_headerLine, hidden );
        lv_obj_set_hidden( m_headerName, hidden );
    }
}

void StackPage::onDrawHeaderLine( lv_event_t *event )
{
    lv_obj_t *object = static_cast<lv_obj_t *>( lv_event_get_current_target( event ) );
    lv_layer_t *layer = lv_event_get_layer( event );
    lv_area_t coords = {};
    lv_obj_get_coords( object, &coords );
    const int left = coords.x1 + s_lineEnd;
    const int right = coords.x1 + Panel::WIDTH - s_lineEnd;
    const int y = coords.y1 + s_lineY;

    lv_draw_line_dsc_t straight;
    lv_draw_line_dsc_init( &straight );
    straight.color = s_lineColour;
    straight.width = 3;
    straight.p1.x = left + s_lineBend;
    straight.p1.y = y;
    straight.p2.x = right - s_lineBend;
    straight.p2.y = y;
    lv_draw_line( layer, &straight );

    // The bends: quarter circles from the line up to the gauges' upper ends (LVGL's angles run
    // clockwise from the right).
    lv_draw_arc_dsc_t bend;
    lv_draw_arc_dsc_init( &bend );
    bend.color = s_lineColour;
    bend.width = 3;
    bend.radius = s_lineBend;
    bend.center.x = left + s_lineBend;
    bend.center.y = y - s_lineBend;
    bend.start_angle = 90;
    bend.end_angle = 180;
    lv_draw_arc( layer, &bend );
    bend.center.x = right - s_lineBend;
    bend.start_angle = 0;
    bend.end_angle = 90;
    lv_draw_arc( layer, &bend );
}

lv_obj_t *StackPage::part( int index ) const
{
    return m_parts[index];
}

void StackPage::setOrder( const int *parts, int count )
{
    m_shown = 0;
    for ( int i = 0; i < count && i < m_count; ++i ) {
        if ( parts[i] >= 0 && parts[i] < m_count ) {
            m_order[m_shown++] = parts[i];
        }
    }
    if ( m_shown == 0 ) {
        m_order[m_shown++] = 0;
    }
    if ( m_count > 1 ) {
        m_marks.setCount( m_shown );
    }
    const int at = PartOrder::position( m_order, m_shown, m_current );
    show( at < 0 && m_current != m_restored ? m_order[0] : m_current, 0 );
}

int StackPage::current() const
{
    return m_current;
}

void StackPage::show( int index, int direction )
{
    const int previous = m_current;
    m_current = index;
    for ( int i = 0; i < m_count; ++i ) {
        // A slide still running ends here, so that a quick second swipe starts from rest.
        lv_anim_delete( m_parts[i], setTranslateY );
        lv_obj_set_style_translate_y( m_parts[i], 0, 0 );
        lv_obj_set_hidden( m_parts[i], i != index );
    }
    if ( m_count > 1 ) {
        m_marks.show( PartOrder::position( m_order, m_shown, index ) );
    }
    showScreens();
    if ( direction != 0 && previous != index ) {
        lv_obj_set_hidden( m_parts[previous], false );
        slide( m_parts[previous], 0, -direction * Panel::HEIGHT, true );
        slide( m_parts[index], direction * Panel::HEIGHT, 0, false );
    }
    lv_obj_send_event( m_tile, LV_EVENT_VALUE_CHANGED, nullptr );
}

void StackPage::setScreens( int part, int count, int index )
{
    const uint8_t screens = static_cast<uint8_t>( count );
    const uint8_t screen = static_cast<uint8_t>( index );
    if ( m_tile == nullptr || ( m_screens[part] == screens && m_screen[part] == screen ) ) {
        return;
    }
    m_screens[part] = screens;
    m_screen[part] = screen;
    if ( part == m_current ) {
        showScreens();
    }
}

void StackPage::showScreens()
{
    const int count = m_screens[m_current];
    if ( count > 1 ) {
        if ( m_screenMarks.object() == nullptr ) {
            m_screenMarks.build( m_tile, count, true );
            // Over the parts, the tile's first children; under what may cover the page.
            lv_obj_move_to_index( m_screenMarks.object(), m_count );
        }
        m_screenMarks.setCount( count );
        m_screenMarks.show( m_screen[m_current] );
    }
    if ( m_screenMarks.object() != nullptr ) {
        m_screenMarks.setVisible( count > 1 );
    }
}

void StackPage::onGesture( lv_event_t *event )
{
    StackPage *self = static_cast<StackPage *>( lv_event_get_user_data( event ) );
    const lv_dir_t direction = lv_indev_get_gesture_dir( lv_indev_active() );
    if ( direction == LV_DIR_TOP || direction == LV_DIR_BOTTOM ) {
        self->step( direction == LV_DIR_TOP ? 1 : -1 );
    }
}

void StackPage::step( int steps )
{
    if ( m_swipeLocked || m_shown < 2 ) {
        return;
    }
    show( PartOrder::step( m_order, m_shown, m_current, steps ), steps );
}

bool StackPage::takesSwipe( const lv_obj_t *pressed ) const
{
    if ( m_swipeLocked || m_shown < 2 ) {
        return false;
    }
    // As LVGL looks for the taker of a gesture.
    while ( pressed != nullptr && pressed != m_tile && lv_obj_is_gesture_bubble( pressed ) ) {
        pressed = lv_obj_get_parent( pressed );
    }
    return pressed != nullptr && pressed == m_tile;
}

void StackPage::showChoice( int y, const Language::Text *names )
{
    if ( m_choice.object() == nullptr ) {
        m_choice.build( m_tile );
        // Over the parts, the tile's first children; under the page name and the marks.
        lv_obj_move_to_index( m_choice.object(), m_count );
    }
    const int place = m_marks.indexAt( y );
    if ( m_choice.isShown() && place == m_choicePlace ) {
        return;
    }
    m_choicePlace = place;
    m_marks.show( place );
    m_choice.show( place, m_shown, Language::text( names[m_order[place]] ), "" );
}

void StackPage::endChoice( bool keep )
{
    m_choice.hide();
    show( keep ? m_order[m_choicePlace] : m_current, 0 );
}

void StackPage::forget()
{
    m_choice.forget();
    if ( m_tile != nullptr ) {
        lv_obj_remove_event_cb_with_user_data( m_tile, onGesture, this );
    }
    m_tile = nullptr;
    m_headerLine = nullptr;
    m_headerName = nullptr;
    for ( int i = 0; i < MaxParts; ++i ) {
        m_parts[i] = nullptr;
        m_screens[i] = 0;
    }
    m_screenMarks.forget();
    m_marks.forget();
    m_restored = -1;
}

void StackPage::restore( int part )
{
    m_restored = part >= 0 && part < m_count ? part : -1;
    show( m_restored >= 0 ? m_restored : m_order[0], 0 );
}
