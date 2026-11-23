#include "ListPicker.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

#include "Fonts.h"
#include "Language.h"
#include "ListPickerRules.h"
#include "Panel.h"
#include "Styles.h"

// Mock F: rows of 52 px, 7 px apart, between the name (to y 44) and Cancel (from y 404).
static const int s_listTop = 44;
static const int s_listHeight = 354;
static const int s_rowHeight = 52;
static const int s_rowPitch = 59;
static const int s_rowWidth = 306;
static const int s_cancelTop = 406;
static const int s_cancelWidth = 170;
static const int s_cancelHeight = 50;

void ListPicker::open( lv_obj_t *parent, const char *title, const char *const *values, int count, int current,
                       Chosen chosen, void *user )
{
    close();
    m_count = count < MaxValues ? count : MaxValues;
    m_chosen = chosen;
    m_user = user;

    m_overlay = lv_obj_create( parent );
    lv_obj_remove_style_all( m_overlay );
    lv_obj_set_pos( m_overlay, 0, 0 );
    lv_obj_set_size( m_overlay, Panel::WIDTH, Panel::HEIGHT );
    lv_obj_set_style_bg_color( m_overlay, lv_color_black(), 0 );
    lv_obj_set_style_bg_opa( m_overlay, LV_OPA_COVER, 0 );
    lv_obj_set_scrollable( m_overlay, false );
    // Taps, drags and swipes stay on the list: nothing under it takes them.
    lv_obj_set_clickable( m_overlay, true );
    lv_obj_set_gesture_bubble( m_overlay, false );

    lv_obj_t *name = lv_label_create( m_overlay );
    Styles::text( name, &jetbrains_mono_26, lv_color_white() );
    lv_label_set_text( name, title );
    lv_obj_align( name, LV_ALIGN_TOP_MID, 0, 3 );

    m_list = lv_obj_create( m_overlay );
    lv_obj_remove_style_all( m_list );
    lv_obj_set_pos( m_list, 0, s_listTop );
    lv_obj_set_size( m_list, Panel::WIDTH, s_listHeight );
    lv_obj_set_scroll_dir( m_list, LV_DIR_VER );
    lv_obj_set_scrollbar_mode( m_list, LV_SCROLLBAR_MODE_OFF );
    lv_obj_set_scroll_elastic( m_list, false );
    lv_obj_set_scroll_chain( m_list, false );
    lv_obj_set_gesture_bubble( m_list, false );
    lv_obj_add_event_cb( m_list, onScrolled, LV_EVENT_SCROLL, this );
    for ( int i = 0; i < m_count; ++i ) {
        snprintf( m_texts[i], MaxText, "%s", values[i] );
        lv_obj_t *row = lv_button_create( m_list );
        Styles::row( row );
        lv_obj_set_size( row, s_rowWidth, s_rowHeight );
        lv_obj_set_pos( row, ( Panel::WIDTH - s_rowWidth ) / 2, i * s_rowPitch + 3 );
        lv_obj_set_style_radius( row, 12, 0 );
        // As the settings rows: released off the row or after a drag, no choice.
        lv_obj_set_press_lock( row, false );
        if ( i == current ) {
            lv_obj_set_style_border_color( row, lv_color_white(), 0 );
            lv_obj_t *check = lv_obj_create( row );
            lv_obj_remove_style_all( check );
            lv_obj_set_size( check, 24, 18 );
            lv_obj_align( check, LV_ALIGN_LEFT_MID, 0, 0 );
            lv_obj_set_clickable( check, false );
            lv_obj_add_event_cb( check, onDrawCheck, LV_EVENT_DRAW_MAIN, nullptr );
        }
        lv_obj_t *label = lv_label_create( row );
        Styles::text( label, &jetbrains_mono_26, lv_color_white() );
        lv_label_set_text_static( label, m_texts[i] );
        lv_obj_center( label );
        lv_obj_set_user_data( row, reinterpret_cast<void *>( static_cast<intptr_t>( i ) ) );
        lv_obj_add_event_cb( row, onRow, LV_EVENT_CLICKED, this );
        m_rows[i] = row;
    }

    lv_obj_t *cancel = lv_button_create( m_overlay );
    Styles::accent( cancel );
    lv_obj_set_size( cancel, s_cancelWidth, s_cancelHeight );
    lv_obj_set_pos( cancel, ( Panel::WIDTH - s_cancelWidth ) / 2, s_cancelTop );
    lv_obj_set_press_lock( cancel, false );
    lv_obj_t *cancelText = lv_label_create( cancel );
    Styles::text( cancelText, &jetbrains_mono_26, lv_color_hex( Styles::Amber ) );
    lv_label_set_text( cancelText, Language::text( Language::Cancel ) );
    lv_obj_center( cancelText );
    lv_obj_add_event_cb( cancel, onCancel, LV_EVENT_CLICKED, this );

    m_marks.buildScroll( m_overlay );
    const int visibleRows = s_listHeight / s_rowPitch;
    lv_obj_update_layout( m_list );
    lv_obj_scroll_to_y( m_list, ListPickerRules::firstVisible( current, m_count, visibleRows ) * s_rowPitch,
                        LV_ANIM_OFF );
    showMarks();
}

void ListPicker::close()
{
    if ( m_overlay != nullptr ) {
        m_marks.forget();
        lv_obj_delete( m_overlay );
    }
    m_overlay = nullptr;
    m_list = nullptr;
    m_count = 0;
    for ( int i = 0; i < MaxValues; ++i ) {
        m_rows[i] = nullptr;
    }
}

bool ListPicker::isOpen() const
{
    return m_overlay != nullptr;
}

lv_obj_t *ListPicker::overlay() const
{
    return m_overlay;
}

void ListPicker::choose( int index )
{
    const Chosen chosen = m_chosen;
    void *user = m_user;
    close();
    if ( chosen != nullptr ) {
        chosen( user, index );
    }
}

void ListPicker::showMarks()
{
    if ( m_list == nullptr ) {
        return;
    }
    const int top = lv_obj_get_scroll_y( m_list );
    const int height = lv_obj_get_height( m_list );
    const int total = top + height + lv_obj_get_scroll_bottom( m_list );
    // Without anything to scroll the mark says nothing: hidden.
    m_marks.setVisible( total > height );
    m_marks.showScroll( top, height, total );
}

void ListPicker::onRow( lv_event_t *event )
{
    ListPicker *self = static_cast<ListPicker *>( lv_event_get_user_data( event ) );
    lv_obj_t *row = static_cast<lv_obj_t *>( lv_event_get_current_target( event ) );
    self->choose( static_cast<int>( reinterpret_cast<intptr_t>( lv_obj_get_user_data( row ) ) ) );
}

void ListPicker::onCancel( lv_event_t *event )
{
    static_cast<ListPicker *>( lv_event_get_user_data( event ) )->close();
}

void ListPicker::onScrolled( lv_event_t *event )
{
    static_cast<ListPicker *>( lv_event_get_user_data( event ) )->showMarks();
}

// A check of two green lines: the watch font has no such character.
void ListPicker::onDrawCheck( lv_event_t *event )
{
    lv_obj_t *check = static_cast<lv_obj_t *>( lv_event_get_current_target( event ) );
    lv_layer_t *layer = lv_event_get_layer( event );
    lv_area_t area;
    lv_obj_get_coords( check, &area );
    lv_draw_line_dsc_t line;
    lv_draw_line_dsc_init( &line );
    line.color = lv_color_hex( 0x3CD25A );
    line.width = 4;
    line.round_start = 1;
    line.round_end = 1;
    line.p1.x = area.x1 + 2;
    line.p1.y = ( area.y1 + area.y2 ) / 2;
    line.p2.x = area.x1 + 9;
    line.p2.y = area.y2 - 2;
    lv_draw_line( layer, &line );
    line.p1 = line.p2;
    line.p2.x = area.x2 - 2;
    line.p2.y = area.y1 + 2;
    lv_draw_line( layer, &line );
}

bool ListPicker::press( const char *name )
{
    if ( !isOpen() ) {
        return false;
    }
    int value = 0;
    if ( sscanf( name, "pick %d", &value ) == 1 && value >= 0 && value < m_count ) {
        choose( value );
        return true;
    }
    if ( strcmp( name, "cancel" ) == 0 ) {
        close();
        return true;
    }
    if ( sscanf( name, "scroll %d", &value ) == 1 ) {
        lv_obj_scroll_to_y( m_list, value, LV_ANIM_OFF );
        showMarks();
        return true;
    }
    return false;
}
