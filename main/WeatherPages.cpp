#include "WeatherPages.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>

#include "Dates.h"
#include "Fonts.h"
#include "Language.h"
#include "Screen.h"
#include "TableText.h"
#include "WeatherSymbol.h"

namespace {

const uint32_t s_white = 0xFFFFFF;
const uint32_t s_grey = 0x969696;
const uint32_t s_dim = 0x6A6A6A;
const uint32_t s_line = 0x464646;
const uint32_t s_amber = 0xFFB040;
const uint32_t s_cyan = 0x40C8E1;
const uint32_t s_rainBar = 0x4682E6;

// By WeatherSymbol::Colour.
const uint32_t s_symbolColours[] = { 0xFFCD3C, 0xE1E1EB, 0xBEC8D7, 0x96A0AF, 0x40C8E1, 0xE6F0FF, 0xFFCD3C, 0x000000 };

// Places on the screen, for the upright and the turned picture.
const int s_titleY = Screen::fit( 88, 64 );
const int s_placeY = Screen::fit( 427, 358 );
const int s_sourceY = Screen::fit( 445, 376 );
const int s_left = 32;
const int s_right = 384;

enum Anchor
{
    Left,
    Middle,
    Right
};

// `text` with its middle line at `y`, at `x` by `anchor`.
void drawText( lv_layer_t *layer, const lv_point_t &origin, const lv_font_t *font, int x, int y, Anchor anchor, uint32_t colour,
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

void drawBox( lv_layer_t *layer, const lv_point_t &origin, float x0, float y0, float x1, float y1, uint32_t colour, int radius = 0 )
{
    lv_draw_rect_dsc_t box;
    lv_draw_rect_dsc_init( &box );
    box.bg_color = lv_color_hex( colour );
    box.radius = radius;
    const lv_area_t area = { origin.x + static_cast<int32_t>( lroundf( x0 ) ), origin.y + static_cast<int32_t>( lroundf( y0 ) ),
                             origin.x + static_cast<int32_t>( lroundf( x1 ) ), origin.y + static_cast<int32_t>( lroundf( y1 ) ) };
    lv_draw_rect( layer, &box, &area );
}

void drawLine( lv_layer_t *layer, const lv_point_t &origin, float x0, float y0, float x1, float y1, uint32_t colour, float width )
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

void degreesText( char *text, int size, int value )
{
    if ( value == Weather::UnknownDegrees ) {
        snprintf( text, size, "--" );
    } else {
        snprintf( text, size, "%d°", value );
    }
}

void percentText( char *text, int size, int value )
{
    if ( value == Weather::Unknown ) {
        snprintf( text, size, "--" );
    } else {
        snprintf( text, size, Language::text( Language::PercentFmt ), value );
    }
}

// A temperature's colour, the same on every day and at every place: violet and blue for cold, green, yellow, red
// for 45 degrees.
uint32_t heatColour( float value )
{
    static const struct
    {
        float degrees;
        uint8_t rgb[3];
    } s_scale[] = { { -10, { 120, 90, 255 } }, { 0, { 60, 120, 255 } }, { 9, { 60, 200, 235 } }, { 17, { 90, 210, 100 } },
                    { 26, { 255, 205, 60 } },  { 35, { 255, 140, 40 } }, { 45, { 255, 60, 45 } } };
    const int count = sizeof( s_scale ) / sizeof( s_scale[0] );
    value = std::fmin( std::fmax( value, s_scale[0].degrees ), s_scale[count - 1].degrees );
    int i = 0;
    while ( i < count - 2 && value > s_scale[i + 1].degrees ) {
        ++i;
    }
    const float share = ( value - s_scale[i].degrees ) / ( s_scale[i + 1].degrees - s_scale[i].degrees );
    uint32_t colour = 0;
    for ( int c = 0; c < 3; ++c ) {
        const float mixed = s_scale[i].rgb[c] + ( s_scale[i + 1].rgb[c] - s_scale[i].rgb[c] ) * share;
        colour = colour << 8 | static_cast<uint32_t>( lroundf( mixed ) );
    }
    return colour;
}

}  // namespace

void WeatherPages::drawSymbol( lv_layer_t *layer, int x, int y, int size, Weather::Kind kind, bool night )
{
    WeatherSymbol::Part parts[WeatherSymbol::MaxParts];
    const int count = WeatherSymbol::parts( kind, night, static_cast<float>( size ), parts );
    const lv_point_t origin = { x, y };
    for ( int i = 0; i < count; ++i ) {
        const WeatherSymbol::Part &p = parts[i];
        const uint32_t colour = s_symbolColours[p.colour];
        if ( p.shape == WeatherSymbol::Disc ) {
            drawBox( layer, origin, p.x0 - p.size, p.y0 - p.size, p.x0 + p.size, p.y0 + p.size, colour, LV_RADIUS_CIRCLE );
        } else if ( p.shape == WeatherSymbol::Box ) {
            drawBox( layer, origin, p.x0, p.y0, p.x1, p.y1, colour );
        } else {
            drawLine( layer, origin, p.x0, p.y0, p.x1, p.y1, colour, p.size );
        }
    }
}

void WeatherPages::build( lv_obj_t *tile )
{
    m_stack.build( tile, PartCount, Language::text( Language::WeatherPageName ) );
    for ( int i = 0; i < PartCount; ++i ) {
        lv_obj_t *drawing = lv_obj_create( m_stack.part( i ) );
        lv_obj_remove_style_all( drawing );
        lv_obj_set_size( drawing, LV_PCT( 100 ), LV_PCT( 100 ) );
        lv_obj_set_clickable( drawing, false );
        lv_obj_set_scrollable( drawing, false );
        lv_obj_set_user_data( drawing, reinterpret_cast<void *>( static_cast<intptr_t>( i ) ) );
        lv_obj_add_event_cb( drawing, onDraw, LV_EVENT_DRAW_MAIN, this );
        m_drawings[i] = drawing;
    }
}

void WeatherPages::forget()
{
    m_stack.forget();
    for ( int i = 0; i < PartCount; ++i ) {
        m_drawings[i] = nullptr;
    }
}

StackPage &WeatherPages::stack()
{
    return m_stack;
}

void WeatherPages::show( int64_t now, int utcOffsetMinutes, const Weather *weather )
{
    const int localDay = static_cast<int>( ( now + utcOffsetMinutes * 60 ) / 86400 );
    const int hour = weather != nullptr ? weather->hourAt( now ) : -1;
    const int day = weather != nullptr ? weather->dayAt( localDay, now ) : -1;
    const int64_t takenAt = weather != nullptr ? weather->takenAt : 0;
    const bool changed = hour != m_hour || day != m_day || takenAt != m_takenAt || utcOffsetMinutes != m_offsetMinutes;
    m_weather = weather;
    m_now = now;
    m_offsetMinutes = utcOffsetMinutes;
    m_hour = hour;
    m_day = day;
    m_takenAt = takenAt;
    for ( int i = 0; i < PartCount && changed; ++i ) {
        if ( m_drawings[i] != nullptr ) {
            lv_obj_invalidate( m_drawings[i] );
        }
    }
}

void WeatherPages::setPlace( const char *place )
{
    if ( strcmp( m_place, place ) == 0 ) {
        return;
    }
    snprintf( m_place, sizeof( m_place ), "%s", place );
    for ( int i = 0; i < PartCount; ++i ) {
        if ( m_drawings[i] != nullptr ) {
            lv_obj_invalidate( m_drawings[i] );
        }
    }
}

void WeatherPages::onDraw( lv_event_t *event )
{
    const WeatherPages *page = static_cast<WeatherPages *>( lv_event_get_user_data( event ) );
    lv_obj_t *object = static_cast<lv_obj_t *>( lv_event_get_current_target( event ) );
    const int part = static_cast<int>( reinterpret_cast<intptr_t>( lv_obj_get_user_data( object ) ) );
    lv_layer_t *layer = lv_event_get_layer( event );
    lv_area_t coords = {};
    lv_obj_get_coords( object, &coords );
    // The places above are the screen's while the part stands still.
    const lv_point_t origin = { coords.x1, coords.y1 - StackPage::HeaderPad };
    static const Language::Text s_titles[PartCount] = { Language::WeatherNow, Language::WeatherHours, Language::WeatherDays };
    const int middle = StackPage::PartWidth / 2;
    drawText( layer, origin, &jetbrains_mono_26, middle, s_titleY, Middle, s_grey, Language::text( s_titles[part] ) );
    const int index = part == DaysPart ? page->m_day : page->m_hour;
    if ( page->m_weather == nullptr || index < 0 ) {
        drawText( layer, origin, &jetbrains_mono_26, middle, Screen::Height / 2, Middle, s_white,
                  Language::text( Language::WeatherNone ) );
        return;
    }
    if ( part == NowPart ) {
        page->drawNow( layer, origin, page->m_weather->hours[index] );
    } else if ( part == HoursPart ) {
        page->drawHours( layer, origin, index );
    } else {
        page->drawDays( layer, origin, index );
    }
    char place[WorldClock::NameLength + 4];
    if ( page->m_place[0] != '\0' ) {
        // Clear of the two lower corners.
        TableText::fitWithDots( page->m_place, 20, place, sizeof( place ) );
    } else {
        snprintf( place, sizeof( place ), "%.1f, %.1f", page->m_weather->latitude / 10.0, page->m_weather->longitude / 10.0 );
    }
    drawText( layer, origin, &jetbrains_mono_16, middle, s_placeY, Middle, s_grey, place );
    // When it was taken, with the day when that is not today, and by whom.
    const time_t taken = static_cast<time_t>( page->m_takenAt + page->m_offsetMinutes * 60 );
    tm fields = {};
    gmtime_r( &taken, &fields );
    char text[48];
    int length = 0;
    if ( taken / 86400 != ( page->m_now + page->m_offsetMinutes * 60 ) / 86400 ) {
        length = snprintf( text, sizeof( text ), "%d %s ", fields.tm_mday, Language::shortMonth( fields.tm_mon + 1 ) );
    }
    snprintf( text + length, sizeof( text ) - length, "%02d:%02d  Open-Meteo", fields.tm_hour, fields.tm_min );
    drawText( layer, origin, &jetbrains_mono_16, middle, s_sourceY, Middle, s_dim, text );
}

void WeatherPages::drawNow( lv_layer_t *layer, const lv_point_t &origin, const Weather::Hour &hour ) const
{
    const int symbolY = Screen::fit( 165, 128 );
    drawSymbol( layer, origin.x + 110, origin.y + symbolY, Screen::fit( 110, 96 ), hour.kind, hour.night );
    char text[32];
    // The large digits' font has no degree sign: a small ring beside them.
    snprintf( text, sizeof( text ), "%d", Weather::wholeDegrees( hour.temperature ) );
    lv_point_t size = {};
    lv_text_get_size( &size, text, &jetbrains_mono_light_80, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE );
    const int numberX = 265;
    drawText( layer, origin, &jetbrains_mono_light_80, numberX, symbolY, Middle, s_white, text );
    lv_draw_arc_dsc_t ring;
    lv_draw_arc_dsc_init( &ring );
    ring.color = lv_color_hex( s_white );
    ring.width = 3;
    ring.center.x = origin.x + numberX + size.x / 2 + 10;
    ring.center.y = origin.y + symbolY - 22;
    ring.radius = 9;
    ring.start_angle = 0;
    ring.end_angle = 360;
    lv_draw_arc( layer, &ring );

    const int middle = StackPage::PartWidth / 2;
    drawText( layer, origin, &jetbrains_mono_26, middle, Screen::fit( 236, 192 ), Middle, s_amber,
              Language::text( static_cast<Language::Text>( Language::SkyClear + hour.kind ) ) );
    static const Language::Text s_names[] = { Language::WeatherFeels, Language::WeatherWind, Language::WeatherHumidity,
                                              Language::WeatherCloud, Language::WeatherPressure };
    for ( int i = 0; i < 5; ++i ) {
        const int y = Screen::fit( 274, 224 ) + i * Screen::fit( 32, 28 );
        if ( i == 0 ) {
            degreesText( text, sizeof( text ), hour.feels );
        } else if ( i == 1 && hour.wind != Weather::Unknown && hour.direction != Weather::Unknown ) {
            snprintf( text, sizeof( text ), Language::text( Language::WeatherWindFmt ),
                      Language::text( static_cast<Language::Text>( Language::WindN + hour.direction % 8 ) ), hour.wind );
        } else if ( i == 1 ) {
            snprintf( text, sizeof( text ), "--" );
        } else if ( i == 4 ) {
            snprintf( text, sizeof( text ), hour.pressure > 0 ? "%d hPa" : "--", hour.pressure );
        } else {
            percentText( text, sizeof( text ), i == 2 ? hour.humidity : hour.cloud );
        }
        drawText( layer, origin, &jetbrains_mono_26, s_left, y, Left, s_grey, Language::text( s_names[i] ) );
        drawText( layer, origin, &jetbrains_mono_26, s_right, y, Right, s_white, text );
    }
}

void WeatherPages::drawHours( lv_layer_t *layer, const lv_point_t &origin, int first ) const
{
    const Weather &w = *m_weather;
    const int last = first + 24 < w.hourCount ? first + 24 : w.hourCount - 1;
    int lowest = w.hours[first].temperature;
    int highest = lowest;
    int rain = 0;
    for ( int i = first; i <= last; ++i ) {
        const Weather::Hour &hour = w.hours[i];
        lowest = hour.temperature < lowest ? hour.temperature : lowest;
        highest = hour.temperature > highest ? hour.temperature : highest;
        rain = hour.rain != Weather::Unknown && hour.rain > rain ? hour.rain : rain;
    }
    const float left = 45;
    const float step = 320.0f / 24;
    const int curveBottom = Screen::fit( 270, 214 );
    const int curveHeight = Screen::fit( 70, 52 );
    const int axis = Screen::fit( 288, 230 );
    // Tenths of a degree: at least 4 degrees high, so that a flat day does not look like a storm.
    const float scale = static_cast<float>( curveHeight ) / std::fmax( 40.0f, static_cast<float>( highest - lowest ) );
    drawLine( layer, origin, left, axis, left + 24 * step, axis, s_line, 1 );
    for ( int i = first; i < last; ++i ) {
        const float x = left + ( i - first ) * step;
        drawLine( layer, origin, x, curveBottom - ( w.hours[i].temperature - lowest ) * scale, x + step,
                  curveBottom - ( w.hours[i + 1].temperature - lowest ) * scale, s_amber, 3 );
    }
    char text[32];
    for ( int i = first; i <= last; i += 6 ) {
        const Weather::Hour &hour = w.hours[i];
        const int x = static_cast<int>( lroundf( left + ( i - first ) * step ) );
        const float y = curveBottom - ( hour.temperature - lowest ) * scale;
        drawSymbol( layer, origin.x + x, origin.y + Screen::fit( 135, 106 ), Screen::fit( 50, 46 ), hour.kind, hour.night );
        drawBox( layer, origin, x - 4, y - 4, x + 4, y + 4, s_amber, LV_RADIUS_CIRCLE );
        // Over the highest place of the curve under the number, which a steep rise would run through.
        int top = hour.temperature;
        for ( int j = i - 2; j <= i + 2; ++j ) {
            top = j >= first && j <= last && w.hours[j].temperature > top ? w.hours[j].temperature : top;
        }
        degreesText( text, sizeof( text ), Weather::wholeDegrees( hour.temperature ) );
        drawText( layer, origin, &jetbrains_mono_26, x, static_cast<int>( curveBottom - ( top - lowest ) * scale ) - 20, Middle, s_white, text );
        drawLine( layer, origin, x, axis, x, axis + 6, s_grey, 1 );
        const int localHour = static_cast<int>( ( ( w.firstHour + i * 3600LL + m_offsetMinutes * 60 ) / 3600 ) % 24 );
        snprintf( text, sizeof( text ), "%02d", localHour );
        drawText( layer, origin, &jetbrains_mono_18, x, axis + 20, Middle, s_grey, text );
    }
    if ( rain == 0 ) {
        drawText( layer, origin, &jetbrains_mono_26, StackPage::PartWidth / 2, Screen::fit( 370, 300 ), Middle, s_grey,
                  Language::text( Language::WeatherNoRain ) );
        return;
    }
    const int rainY = Screen::fit( 340, 276 );
    const int barBottom = Screen::fit( 412, 338 );
    const float barScale = Screen::fit( 50, 40 ) / 100.0f;
    char percent[8];
    percentText( percent, sizeof( percent ), rain );
    snprintf( text, sizeof( text ), Language::text( Language::WeatherMost ), percent );
    drawText( layer, origin, &jetbrains_mono_26, s_left, rainY, Left, s_grey, Language::text( Language::WeatherRain ) );
    drawText( layer, origin, &jetbrains_mono_26, s_right, rainY, Right, s_cyan, text );
    for ( int i = first; i <= last; ++i ) {
        const int share = w.hours[i].rain != Weather::Unknown ? w.hours[i].rain : 0;
        const float x = left + ( i - first ) * step;
        if ( share > 0 ) {
            drawBox( layer, origin, x - 5, barBottom - share * barScale, x + 5, barBottom, s_rainBar );
        }
    }
    drawLine( layer, origin, left - 5, barBottom + 1, left + 24 * step + 5, barBottom + 1, s_line, 1 );
}

void WeatherPages::drawDays( lv_layer_t *layer, const lv_point_t &origin, int first ) const
{
    const Weather &w = *m_weather;
    const int count = w.dayCount - first < 6 ? w.dayCount - first : 6;
    int lowest = w.days[first].lowest;
    int highest = w.days[first].highest;
    for ( int i = first; i < first + count; ++i ) {
        lowest = w.days[i].lowest < lowest ? w.days[i].lowest : lowest;
        highest = w.days[i].highest > highest ? w.days[i].highest : highest;
    }
    const float left = 205;
    const float scale = 90.0f / std::fmax( 1.0f, static_cast<float>( highest - lowest ) );
    char text[16];
    for ( int i = 0; i < count; ++i ) {
        const Weather::Day &day = w.days[first + i];
        const int y = Screen::fit( 138, 104 ) + i * Screen::fit( 48, 44 );
        const char *name = i == 0 ? Language::text( Language::WeatherToday )
                                  : Language::shortDay( Dates::weekday( w.firstDay + first + i ) );
        drawText( layer, origin, &jetbrains_mono_26, s_left, y, Left, i == 0 ? s_white : s_grey, name );
        drawSymbol( layer, origin.x + 112, origin.y + y, 40, day.kind, false );
        degreesText( text, sizeof( text ), day.lowest );
        drawText( layer, origin, &jetbrains_mono_26, 196, y, Right, s_grey, text );
        drawBox( layer, origin, left, y - 3, left + 90, y + 3, 0x2D2D2D, 3 );
        // The day's own span in the colours of its degrees, in pieces 3 px wide.
        const float from = left + ( day.lowest - lowest ) * scale;
        const float to = left + ( day.highest - lowest ) * scale;
        for ( float x = from; x <= to; x += 3 ) {
            const float end = std::fmin( x + 2, std::fmax( to, from + 2 ) );
            drawBox( layer, origin, x, y - 4, end, y + 4, heatColour( lowest + ( x - left ) / scale ) );
        }
        degreesText( text, sizeof( text ), day.highest );
        drawText( layer, origin, &jetbrains_mono_26, 350, y, Right, s_white, text );
        if ( day.rain != Weather::Unknown && day.rain >= 10 ) {
            percentText( text, sizeof( text ), day.rain );
            drawText( layer, origin, &jetbrains_mono_14, 388, y, Right, s_cyan, text );
        }
    }
}
