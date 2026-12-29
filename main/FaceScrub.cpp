#include "FaceScrub.h"

#include "FaceName.h"
#include "Fonts.h"
#include "Language.h"
#include "Panel.h"
#include "Styles.h"

static const int s_nameWidth = 300;  // clear of the marks

static lv_obj_t *createLine( lv_obj_t *parent, const lv_font_t *font, uint32_t colour )
{
    lv_obj_t *label = lv_label_create( parent );
    Styles::text( label, font, lv_color_hex( colour ) );
    lv_obj_set_width( label, s_nameWidth );
    lv_obj_set_style_text_align( label, LV_TEXT_ALIGN_CENTER, 0 );
    return label;
}

void FaceScrub::build( lv_obj_t *parent )
{
    m_shade = lv_obj_create( parent );
    lv_obj_remove_style_all( m_shade );
    lv_obj_set_size( m_shade, Panel::WIDTH, Panel::HEIGHT );
    lv_obj_set_style_bg_color( m_shade, lv_color_black(), 0 );
    lv_obj_set_style_bg_opa( m_shade, LV_OPA_COVER, 0 );
    lv_obj_set_clickable( m_shade, false );
    m_number = createLine( m_shade, &jetbrains_mono_48, 0xFFFFFF );
    m_name = createLine( m_shade, &jetbrains_mono_26, 0xFFFFFF );
    m_detail = createLine( m_shade, &jetbrains_mono_26, 0xA0A0A0 );
    lv_obj_align( m_number, LV_ALIGN_CENTER, 0, -70 );
    lv_obj_align( m_name, LV_ALIGN_CENTER, 0, 10 );
    hide();
}

void FaceScrub::show( int place, int count, const FaceConfig::Page &page )
{
    lv_label_set_text_fmt( m_number, "%d/%d", place + 1, count );
    lv_label_set_text_static( m_name, Language::text( FaceName::clock( page ) ) );
    const Language::Text detail = FaceName::detail( page );
    lv_label_set_text_static( m_detail, detail == Language::TextCount ? "" : Language::text( detail ) );
    // Under the name, which may take two lines.
    lv_obj_align_to( m_detail, m_name, LV_ALIGN_OUT_BOTTOM_MID, 0, 8 );
    lv_obj_set_hidden( m_shade, false );
    m_shown = true;
}

void FaceScrub::hide()
{
    lv_obj_set_hidden( m_shade, true );
    m_shown = false;
}

bool FaceScrub::isShown() const
{
    return m_shown;
}
