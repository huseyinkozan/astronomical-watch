#include "WeatherPages.h"

#include <cmath>
#include <cstdio>
#include <cstring>

#include "Dates.h"
#include "Fonts.h"
#include "Language.h"
#include "PageDraw.h"
#include "Screen.h"
#include "WeatherSymbol.h"
#include "esp_heap_caps.h"

namespace {

const uint32_t s_line = 0x464646;
// By Air::Band.
const uint32_t s_bandColours[Air::BandCount] = { 0x50C878, 0x96C850, 0xF0C83C, 0xFF8232, 0xE63C3C, 0xB450C8 };
const uint32_t s_cyan = 0x40C8E1;
const uint32_t s_rainBar = 0x4682E6;

// The radar's circle, one pixel a kilometre; the turned picture has less height.
const int s_radarRadius = Screen::fit( Radar::Radius, 122 );
const int s_radarY = Screen::fit( 255, 206 );
// By Radar::Cell.
const uint32_t s_radarColours[] = { 0x000000, 0x3C5A7D, 0x008CD7, 0xFFCD3C, 0xFF5037, 0x4B4B4B, 0x969696, 0x6E5A3C };
const int s_radarStepMs = 400;
const int s_nearFlash = 50;  // km: told even when rain is nearer

// By WeatherSymbol::Colour.
const uint32_t s_symbolColours[] = { 0xFFCD3C, 0xE1E1EB, 0xBEC8D7, 0x96A0AF, 0x40C8E1, 0xE6F0FF, 0xFFCD3C, 0x000000 };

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

// `value` in tenths by `format` ("%d.%d ..."), "--" when unknown.
void tenthsText( char *text, int size, const char *format, uint8_t value )
{
    if ( value == Sea::Unknown ) {
        snprintf( text, size, "--" );
    } else {
        snprintf( text, size, format, value / 10, value % 10 );
    }
}

// The way the waves go: an arrow around (x, y), `size` from its middle to its point.
void drawArrow( lv_layer_t *layer, const lv_point_t &origin, float x, float y, float size, uint8_t direction )
{
    if ( direction == Sea::Unknown ) {
        return;
    }
    const float to = ( direction * 10 + 180 ) * static_cast<float>( M_PI ) / 180;
    const float pointX = x + size * sinf( to );
    const float pointY = y - size * cosf( to );
    PageDraw::line( layer, origin, x - size * sinf( to ), y + size * cosf( to ), pointX, pointY, s_cyan, 3 );
    for ( int side = -1; side <= 1; side += 2 ) {
        const float back = to + side * 2.6f;
        PageDraw::line( layer, origin, pointX, pointY, pointX + 0.7f * size * sinf( back ), pointY - 0.7f * size * cosf( back ), s_cyan, 3 );
    }
}

}  // namespace

uint32_t WeatherPages::airColour( int band )
{
    return s_bandColours[band];
}

void WeatherPages::drawSymbol( lv_layer_t *layer, int x, int y, int size, Weather::Kind kind, bool night )
{
    WeatherSymbol::Part parts[WeatherSymbol::MaxParts];
    const int count = WeatherSymbol::parts( kind, night, static_cast<float>( size ), parts );
    drawParts( layer, x, y, parts, count );
}

void WeatherPages::drawParts( lv_layer_t *layer, int x, int y, const WeatherSymbol::Part *parts, int count, uint32_t oneColour )
{
    const lv_point_t origin = { x, y };
    for ( int i = 0; i < count; ++i ) {
        const WeatherSymbol::Part &p = parts[i];
        const uint32_t colour = oneColour != 0 ? oneColour : s_symbolColours[p.colour];
        if ( p.shape == WeatherSymbol::Disc ) {
            PageDraw::box( layer, origin, p.x0 - p.size, p.y0 - p.size, p.x0 + p.size, p.y0 + p.size, colour, LV_RADIUS_CIRCLE );
        } else if ( p.shape == WeatherSymbol::Box ) {
            PageDraw::box( layer, origin, p.x0, p.y0, p.x1, p.y1, colour );
        } else {
            PageDraw::line( layer, origin, p.x0, p.y0, p.x1, p.y1, colour, p.size );
        }
    }
}

void WeatherPages::build( lv_obj_t *tile )
{
    m_stack.build( tile, PartCount, Language::text( Language::WeatherPageName ) );
    for ( int i = 0; i < PartCount; ++i ) {
        m_drawings[i] = PageDraw::drawing( m_stack.part( i ), i, onDraw, this );
    }
    lv_obj_set_clickable( m_drawings[RadarPart], true );
    lv_obj_add_event_cb( m_drawings[RadarPart], onRadarTap, LV_EVENT_CLICKED, this );
    m_radarPixels = static_cast<uint16_t *>( heap_caps_malloc( Radar::Size * Radar::Size * 2, MALLOC_CAP_SPIRAM ) );
    showRadarFrame( m_radar != nullptr ? m_radar->count - 1 : 0 );
}

void WeatherPages::forget()
{
    m_stack.forget();
    for ( int i = 0; i < PartCount; ++i ) {
        m_drawings[i] = nullptr;
    }
    if ( m_radarTimer != nullptr ) {
        lv_timer_delete( m_radarTimer );
        m_radarTimer = nullptr;
    }
    heap_caps_free( m_radarPixels );
    m_radarPixels = nullptr;
}

StackPage &WeatherPages::stack()
{
    return m_stack;
}

void WeatherPages::show( int64_t now, int utcOffsetMinutes, const Weather *weather, const Sea *sea, const Air *air, const Astronomy::Observer *observer, bool visible )
{
    const Astronomy::Observer place = observer != nullptr ? *observer : Astronomy::Observer{};
    const bool moved = place.latitude != m_observer.latitude || place.longitude != m_observer.longitude;
    m_hasPlace = observer != nullptr;
    m_observer = place;
    if ( moved ) {
        showRadarFrame( m_radarFrame );
    }
    m_radarSeconds = visible && m_stack.current() == RadarPart ? m_radarSeconds + 1 : 0;
    // Not for a part that a swipe only passes.
    if ( m_radarSeconds == 2 && m_hasPlace && ( m_radar == nullptr || now - m_radar->askedAt > Radar::FreshSeconds ) ) {
        m_radarWish = 1;
    }
    const int localDay = static_cast<int>( ( now + utcOffsetMinutes * 60 ) / 86400 );
    const int hour = weather != nullptr ? weather->hourAt( now ) : -1;
    const int day = weather != nullptr ? weather->dayAt( localDay, now ) : -1;
    const int64_t takenAt = weather != nullptr ? weather->takenAt : 0;
    const int seaStep = sea != nullptr ? sea->stepAt( now ) : -1;
    const int64_t seaTakenAt = sea != nullptr ? sea->takenAt : 0;
    const int airHour = air != nullptr ? air->hourAt( now ) : -1;
    const int64_t airTakenAt = air != nullptr ? air->takenAt : 0;
    const bool newDay = localDay != static_cast<int>( ( m_now + m_offsetMinutes * 60 ) / 86400 );
    const bool changed = hour != m_hour || day != m_day || takenAt != m_takenAt || utcOffsetMinutes != m_offsetMinutes ||
                         seaStep != m_seaStep || seaTakenAt != m_seaTakenAt || airHour != m_airHour || airTakenAt != m_airTakenAt || newDay;
    m_air = air;
    m_airHour = airHour;
    m_airTakenAt = airTakenAt;
    m_sea = sea;
    m_seaStep = seaStep;
    m_seaTakenAt = seaTakenAt;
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
    const lv_point_t origin = PageDraw::origin( event );
    static const Language::Text s_titles[PartCount] = { Language::WeatherNow, Language::WeatherHours, Language::WeatherDays,
                                                        Language::SeaName, Language::SeaDays, Language::RadarName, Language::AirName };
    if ( part == RadarPart ) {
        // The title last: in the turned picture the radar's black square reaches over it.
        page->drawRadar( layer, origin );
        PageDraw::title( layer, origin, Language::text( s_titles[part] ) );
        return;
    }
    PageDraw::title( layer, origin, Language::text( s_titles[part] ) );
    const bool sea = part == SeaPart || part == SeaDaysPart;
    const int index = sea ? page->m_seaStep : ( part == AirPart ? page->m_airHour : ( part == DaysPart ? page->m_day : page->m_hour ) );
    if ( index < 0 ) {
        PageDraw::text( layer, origin, &jetbrains_mono_26, StackPage::PartWidth / 2, Screen::Height / 2, PageDraw::Middle, PageDraw::White,
                  Language::text( Language::WeatherNone ) );
        return;
    }
    if ( sea ) {
        if ( part == SeaPart ) {
            page->drawSea( layer, origin, index );
        } else {
            page->drawSeaDays( layer, origin );
        }
        PageDraw::source( layer, origin, page->m_place, page->m_sea->latitude, page->m_sea->longitude, page->m_seaTakenAt, page->m_now,
                          page->m_offsetMinutes, "Open-Meteo" );
        return;
    }
    if ( part == AirPart ) {
        page->drawAir( layer, origin, index );
        // CAMS wants its name beside Open-Meteo's.
        PageDraw::source( layer, origin, page->m_place, page->m_air->latitude, page->m_air->longitude, page->m_airTakenAt, page->m_now,
                          page->m_offsetMinutes, "Open-Meteo, CAMS" );
        return;
    }
    if ( part == NowPart ) {
        page->drawNow( layer, origin, page->m_weather->hours[index] );
    } else if ( part == HoursPart ) {
        page->drawHours( layer, origin, index );
    } else {
        page->drawDays( layer, origin, index );
    }
    PageDraw::source( layer, origin, page->m_place, page->m_weather->latitude, page->m_weather->longitude, page->m_takenAt, page->m_now,
                      page->m_offsetMinutes, "Open-Meteo" );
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
    PageDraw::text( layer, origin, &jetbrains_mono_light_80, numberX, symbolY, PageDraw::Middle, PageDraw::White, text );
    lv_draw_arc_dsc_t ring;
    lv_draw_arc_dsc_init( &ring );
    ring.color = lv_color_hex( PageDraw::White );
    ring.width = 3;
    ring.center.x = origin.x + numberX + size.x / 2 + 10;
    ring.center.y = origin.y + symbolY - 22;
    ring.radius = 9;
    ring.start_angle = 0;
    ring.end_angle = 360;
    lv_draw_arc( layer, &ring );

    const int middle = StackPage::PartWidth / 2;
    PageDraw::text( layer, origin, &jetbrains_mono_26, middle, Screen::fit( 236, 192 ), PageDraw::Middle, PageDraw::Amber,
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
        PageDraw::text( layer, origin, &jetbrains_mono_26, PageDraw::LeftX, y, PageDraw::Left, PageDraw::Grey, Language::text( s_names[i] ) );
        PageDraw::text( layer, origin, &jetbrains_mono_26, PageDraw::RightX, y, PageDraw::Right, PageDraw::White, text );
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
    PageDraw::line( layer, origin, left, axis, left + 24 * step, axis, s_line, 1 );
    for ( int i = first; i < last; ++i ) {
        const float x = left + ( i - first ) * step;
        PageDraw::line( layer, origin, x, curveBottom - ( w.hours[i].temperature - lowest ) * scale, x + step,
                  curveBottom - ( w.hours[i + 1].temperature - lowest ) * scale, PageDraw::Amber, 3 );
    }
    char text[32];
    for ( int i = first; i <= last; i += 6 ) {
        const Weather::Hour &hour = w.hours[i];
        const int x = static_cast<int>( lroundf( left + ( i - first ) * step ) );
        const float y = curveBottom - ( hour.temperature - lowest ) * scale;
        drawSymbol( layer, origin.x + x, origin.y + Screen::fit( 135, 106 ), Screen::fit( 50, 46 ), hour.kind, hour.night );
        PageDraw::box( layer, origin, x - 4, y - 4, x + 4, y + 4, PageDraw::Amber, LV_RADIUS_CIRCLE );
        // Over the highest place of the curve under the number, which a steep rise would run through.
        int top = hour.temperature;
        for ( int j = i - 2; j <= i + 2; ++j ) {
            top = j >= first && j <= last && w.hours[j].temperature > top ? w.hours[j].temperature : top;
        }
        degreesText( text, sizeof( text ), Weather::wholeDegrees( hour.temperature ) );
        PageDraw::text( layer, origin, &jetbrains_mono_26, x, static_cast<int>( curveBottom - ( top - lowest ) * scale ) - 20, PageDraw::Middle, PageDraw::White, text );
        PageDraw::line( layer, origin, x, axis, x, axis + 6, PageDraw::Grey, 1 );
        const int localHour = static_cast<int>( ( ( w.firstHour + i * 3600LL + m_offsetMinutes * 60 ) / 3600 ) % 24 );
        snprintf( text, sizeof( text ), "%02d", localHour );
        PageDraw::text( layer, origin, &jetbrains_mono_18, x, axis + 20, PageDraw::Middle, PageDraw::Grey, text );
    }
    if ( rain == 0 ) {
        PageDraw::text( layer, origin, &jetbrains_mono_26, StackPage::PartWidth / 2, Screen::fit( 370, 300 ), PageDraw::Middle, PageDraw::Grey,
                  Language::text( Language::WeatherNoRain ) );
        return;
    }
    const int rainY = Screen::fit( 340, 276 );
    const int barBottom = Screen::fit( 412, 338 );
    const float barScale = Screen::fit( 50, 40 ) / 100.0f;
    char percent[8];
    percentText( percent, sizeof( percent ), rain );
    snprintf( text, sizeof( text ), Language::text( Language::WeatherMost ), percent );
    PageDraw::text( layer, origin, &jetbrains_mono_26, PageDraw::LeftX, rainY, PageDraw::Left, PageDraw::Grey, Language::text( Language::WeatherRain ) );
    PageDraw::text( layer, origin, &jetbrains_mono_26, PageDraw::RightX, rainY, PageDraw::Right, s_cyan, text );
    for ( int i = first; i <= last; ++i ) {
        const int share = w.hours[i].rain != Weather::Unknown ? w.hours[i].rain : 0;
        const float x = left + ( i - first ) * step;
        if ( share > 0 ) {
            PageDraw::box( layer, origin, x - 5, barBottom - share * barScale, x + 5, barBottom, s_rainBar );
        }
    }
    PageDraw::line( layer, origin, left - 5, barBottom + 1, left + 24 * step + 5, barBottom + 1, s_line, 1 );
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
        PageDraw::text( layer, origin, &jetbrains_mono_26, PageDraw::LeftX, y, PageDraw::Left, i == 0 ? PageDraw::White : PageDraw::Grey, name );
        drawSymbol( layer, origin.x + 112, origin.y + y, 40, day.kind, false );
        degreesText( text, sizeof( text ), day.lowest );
        PageDraw::text( layer, origin, &jetbrains_mono_26, 196, y, PageDraw::Right, PageDraw::Grey, text );
        PageDraw::box( layer, origin, left, y - 3, left + 90, y + 3, 0x2D2D2D, 3 );
        // The day's own span in the colours of its degrees, in pieces 3 px wide.
        const float from = left + ( day.lowest - lowest ) * scale;
        const float to = left + ( day.highest - lowest ) * scale;
        for ( float x = from; x <= to; x += 3 ) {
            const float end = std::fmin( x + 2, std::fmax( to, from + 2 ) );
            PageDraw::box( layer, origin, x, y - 4, end, y + 4, heatColour( lowest + ( x - left ) / scale ) );
        }
        degreesText( text, sizeof( text ), day.highest );
        PageDraw::text( layer, origin, &jetbrains_mono_26, 350, y, PageDraw::Right, PageDraw::White, text );
        if ( day.rain != Weather::Unknown && day.rain >= 10 ) {
            percentText( text, sizeof( text ), day.rain );
            PageDraw::text( layer, origin, &jetbrains_mono_14, 388, y, PageDraw::Right, s_cyan, text );
        }
    }
}

void WeatherPages::drawSea( lv_layer_t *layer, const lv_point_t &origin, int first ) const
{
    const Sea &sea = *m_sea;
    const Sea::Step &now = sea.steps[first];
    const int middle = StackPage::PartWidth / 2;
    char text[24];
    const int waveY = Screen::fit( 142, 100 );
    tenthsText( text, sizeof( text ), "%d.%d m", now.wave );
    PageDraw::text( layer, origin, &jetbrains_mono_48, 185, waveY, PageDraw::Middle, PageDraw::White, text );
    drawArrow( layer, origin, 310, waveY, 17, now.direction );
    if ( now.wave != Sea::Unknown ) {
        PageDraw::text( layer, origin, &jetbrains_mono_26, middle, Screen::fit( 186, 138 ), PageDraw::Middle, PageDraw::Amber,
                        Language::text( static_cast<Language::Text>( Language::SeaCalm + Sea::stateOf( now.wave ) ) ) );
    }
    static const Language::Text s_names[] = { Language::SeaWaveFrom, Language::SeaPeriod, Language::SeaWater, Language::SeaCurrent };
    for ( int i = 0; i < 4; ++i ) {
        const int y = Screen::fit( 222, 170 ) + i * Screen::fit( 31, 28 );
        if ( i == 0 && now.direction == Sea::Unknown ) {
            snprintf( text, sizeof( text ), "--" );
        } else if ( i == 0 ) {
            // The nearest of the eight winds, 45 degrees each.
            snprintf( text, sizeof( text ), "%s", Language::text( static_cast<Language::Text>( Language::WindN + ( now.direction * 10 + 22 ) / 45 % 8 ) ) );
        } else if ( i == 1 ) {
            tenthsText( text, sizeof( text ), Language::text( Language::SeaPeriodFmt ), now.period );
        } else if ( i == 2 ) {
            degreesText( text, sizeof( text ), now.water );
        } else {
            tenthsText( text, sizeof( text ), Language::text( Language::SeaCurrentFmt ), now.current );
        }
        PageDraw::text( layer, origin, &jetbrains_mono_26, PageDraw::LeftX, y, PageDraw::Left, PageDraw::Grey, Language::text( s_names[i] ) );
        PageDraw::text( layer, origin, &jetbrains_mono_26, PageDraw::RightX, y, PageDraw::Right, PageDraw::White, text );
    }

    // The next 24 hours' wave height, at least half a metre high, so that a calm sea looks calm.
    const int steps = 24 / Sea::StepHours;
    const int last = first + steps < sea.count ? first + steps : sea.count - 1;
    int highest = first;
    for ( int i = first; i <= last; ++i ) {
        if ( sea.steps[i].wave != Sea::Unknown && ( sea.steps[highest].wave == Sea::Unknown || sea.steps[i].wave > sea.steps[highest].wave ) ) {
            highest = i;
        }
    }
    const float left = 45;
    const float width = 320.0f / steps;
    const int bottom = Screen::fit( 396, 318 );
    PageDraw::line( layer, origin, left, bottom, left + steps * width, bottom, s_line, 1 );
    if ( sea.steps[highest].wave == Sea::Unknown ) {
        return;
    }
    const float scale = Screen::fit( 40, 30 ) / std::fmax( 5.0f, static_cast<float>( sea.steps[highest].wave ) );
    for ( int i = first; i < last; ++i ) {
        if ( sea.steps[i].wave != Sea::Unknown && sea.steps[i + 1].wave != Sea::Unknown ) {
            PageDraw::line( layer, origin, left + ( i - first ) * width, bottom - sea.steps[i].wave * scale, left + ( i + 1 - first ) * width,
                            bottom - sea.steps[i + 1].wave * scale, s_cyan, 3 );
        }
    }
    const float highX = left + ( highest - first ) * width;
    const float highY = bottom - sea.steps[highest].wave * scale;
    PageDraw::box( layer, origin, highX - 4, highY - 4, highX + 4, highY + 4, s_cyan, LV_RADIUS_CIRCLE );
    tenthsText( text, sizeof( text ), "%d.%d m", sea.steps[highest].wave );
    PageDraw::text( layer, origin, &jetbrains_mono_16, static_cast<int>( std::fmin( std::fmax( highX, 60 ), 350 ) ), static_cast<int>( highY ) - 14,
                    PageDraw::Middle, PageDraw::White, text );
    for ( int i = first; i <= last; i += 2 ) {
        const int64_t local = sea.firstStep + i * Sea::StepHours * 3600LL + m_offsetMinutes * 60;
        snprintf( text, sizeof( text ), "%02d", static_cast<int>( local / 3600 % 24 ) );
        PageDraw::text( layer, origin, &jetbrains_mono_16, static_cast<int>( left + ( i - first ) * width ), bottom + 12, PageDraw::Middle,
                        PageDraw::Grey, text );
    }
}

void WeatherPages::drawAir( lv_layer_t *layer, const lv_point_t &origin, int first ) const
{
    // By Air::Band.
    const Air &air = *m_air;
    const Air::Hour &now = air.hours[first];
    char text[32];
    const int numberY = Screen::fit( 142, 113 );
    if ( now.index == Air::Unknown ) {
        PageDraw::text( layer, origin, &jetbrains_mono_48, StackPage::PartWidth / 2, numberY, PageDraw::Middle, PageDraw::White, "--" );
    } else {
        const Air::Band band = Air::bandOf( now.index );
        snprintf( text, sizeof( text ), "%d", now.index );
        PageDraw::text( layer, origin, &jetbrains_mono_light_80, 125, numberY, PageDraw::Middle, s_bandColours[band], text );
        PageDraw::text( layer, origin, &jetbrains_mono_26, 275, numberY, PageDraw::Middle, s_bandColours[band],
                        Language::text( static_cast<Language::Text>( Language::AirGood + band ) ) );
    }

    // The next 24 hours' index, a bar an hour; its scale ends at 100, where the last band begins.
    const float left = 45;
    const float width = 320.0f / 24;
    const int bottom = Screen::fit( 250, 186 );
    const float height = Screen::fit( 58, 40 );
    PageDraw::line( layer, origin, left, bottom + 2, left + 24 * width, bottom + 2, s_line, 1 );
    for ( int i = 0; i < 24 && first + i < air.count; ++i ) {
        const uint8_t index = air.hours[first + i].index;
        const float x = left + i * width;
        if ( index != Air::Unknown ) {
            const float top = bottom - std::fmax( 3.0f, std::fmin( index, 100 ) * height / 100 );
            PageDraw::box( layer, origin, x, top, x + width - 4, bottom, s_bandColours[Air::bandOf( index )], 2 );
        }
        if ( i % 6 == 0 ) {
            const int64_t local = air.firstHour + ( first + i ) * 3600LL + m_offsetMinutes * 60;
            snprintf( text, sizeof( text ), "%02d", static_cast<int>( local / 3600 % 24 ) );
            PageDraw::text( layer, origin, &jetbrains_mono_16, static_cast<int>( x + width / 2 ), bottom + 14, PageDraw::Middle, PageDraw::Grey, text );
        }
    }

    const Air::Day today = air.dayOf( static_cast<int>( ( m_now + m_offsetMinutes * 60 ) / 86400 ), m_offsetMinutes );
    static const Language::Text s_names[] = { Language::AirUv, Language::AirFine, Language::AirDesert, Language::AirPollen };
    for ( int i = 0; i < 4; ++i ) {
        const int y = Screen::fit( 296, 226 ) + i * Screen::fit( 32, 28 );
        const uint16_t dust = i == 1 ? now.fine : now.desert;
        uint32_t colour = PageDraw::White;
        snprintf( text, sizeof( text ), "--" );
        if ( i == 0 && today.uv != Air::Unknown ) {
            // The World Health Organization's steps: from 3 on protection is needed, from 8 on extra.
            const int uv = ( today.uv + 5 ) / 10;
            colour = uv < 3 ? PageDraw::Green : ( uv < 6 ? PageDraw::Yellow : ( uv < 8 ? 0xFF8232 : PageDraw::Red ) );
            snprintf( text, sizeof( text ), "%d  %02d:00", uv, today.uvHour );
        } else if ( ( i == 1 || i == 2 ) && dust != Air::UnknownDust ) {
            snprintf( text, sizeof( text ), "%d µg/m³", dust );
        } else if ( i == 3 && today.pollen == 0 ) {
            snprintf( text, sizeof( text ), "%s", Language::text( Language::AirNoPollen ) );
        } else if ( i == 3 && today.pollen != Air::Unknown ) {
            snprintf( text, sizeof( text ), "%s %d/m³", Language::text( static_cast<Language::Text>( Language::PollenAlder + today.plant ) ), today.pollen );
        }
        PageDraw::text( layer, origin, &jetbrains_mono_26, PageDraw::LeftX, y, PageDraw::Left, PageDraw::Grey, Language::text( s_names[i] ) );
        PageDraw::text( layer, origin, &jetbrains_mono_26, PageDraw::RightX, y, PageDraw::Right, colour, text );
    }
}

void WeatherPages::drawSeaDays( lv_layer_t *layer, const lv_point_t &origin ) const
{
    const int today = static_cast<int>( ( m_now + m_offsetMinutes * 60 ) / 86400 );
    const int count = 6;
    Sea::Day days[count];
    int highest = 20;  // the bars reach at least 2 m
    for ( int i = 0; i < count; ++i ) {
        days[i] = m_sea->dayOf( today + i, m_offsetMinutes );
        highest = days[i].wave != Sea::Unknown && days[i].wave > highest ? days[i].wave : highest;
    }
    const int headY = Screen::fit( 118, 88 );
    PageDraw::text( layer, origin, &jetbrains_mono_16, 200, headY, PageDraw::Middle, PageDraw::Grey, Language::text( Language::SeaHighestWave ) );
    PageDraw::text( layer, origin, &jetbrains_mono_16, 388, headY, PageDraw::Right, PageDraw::Grey, Language::text( Language::SeaWater ) );
    char text[16];
    for ( int i = 0; i < count; ++i ) {
        const int y = Screen::fit( 150, 112 ) + i * Screen::fit( 46, 42 );
        const char *name = i == 0 ? Language::text( Language::WeatherToday ) : Language::shortDay( Dates::weekday( today + i ) );
        PageDraw::text( layer, origin, &jetbrains_mono_26, PageDraw::LeftX, y, PageDraw::Left, i == 0 ? PageDraw::White : PageDraw::Grey, name );
        const float left = 94;
        const float width = 100;
        PageDraw::box( layer, origin, left, y - 3, left + width, y + 3, 0x2D2D2D, 3 );
        if ( days[i].wave != Sea::Unknown ) {
            PageDraw::box( layer, origin, left, y - 3, left + width * std::fmax( days[i].wave, 1 ) / highest, y + 3, s_cyan, 3 );
        }
        tenthsText( text, sizeof( text ), "%d.%d m", days[i].wave );
        PageDraw::text( layer, origin, &jetbrains_mono_26, 298, y, PageDraw::Right, PageDraw::White, text );
        drawArrow( layer, origin, 320, y, 9, days[i].direction );
        degreesText( text, sizeof( text ), days[i].water );
        PageDraw::text( layer, origin, &jetbrains_mono_26, 388, y, PageDraw::Right, PageDraw::White, text );
    }
}

// White on a black edge, so that it stands out on any rain.
static void drawBolt( lv_layer_t *layer, const lv_point_t &origin, int x, int y )
{
    static const int8_t s_points[4][2] = { { 3, -8 }, { -3, 1 }, { 3, -1 }, { -3, 8 } };
    for ( int pass = 0; pass < 2; ++pass ) {
        for ( int i = 0; i < 3; ++i ) {
            PageDraw::line( layer, origin, x + s_points[i][0], y + s_points[i][1], x + s_points[i + 1][0], y + s_points[i + 1][1],
                            pass == 0 ? 0x000000 : PageDraw::White, pass == 0 ? 6 : 2 );
        }
    }
}

void WeatherPages::drawRadar( lv_layer_t *layer, const lv_point_t &origin ) const
{
    const int middle = StackPage::PartWidth / 2;
    const int textY = Screen::fit( 421, 344 );
    const bool shown = m_radar != nullptr && m_radarPixels != nullptr;
    if ( shown ) {
        lv_draw_image_dsc_t image;
        lv_draw_image_dsc_init( &image );
        image.src = &m_radarImage;
        const int left = origin.x + middle - Radar::Radius;
        const int top = origin.y + s_radarY - Radar::Radius;
        const lv_area_t area = { left, top, left + Radar::Size - 1, top + Radar::Size - 1 };
        lv_draw_image( layer, &image, &area );
    }
    for ( int km = 50; km <= s_radarRadius; km += 50 ) {
        PageDraw::ring( layer, origin, middle, s_radarY, km, 0x555555 );
    }
    PageDraw::text( layer, origin, &jetbrains_mono_16, middle, s_radarY - s_radarRadius + 13, PageDraw::Middle, PageDraw::White,
                    Language::text( Language::WindN ) );
    PageDraw::text( layer, origin, &jetbrains_mono_14, middle + 4, s_radarY + 100 - 10, PageDraw::Middle, PageDraw::Grey, "100 km" );
    char text[40];
    uint32_t colour = PageDraw::Grey;
    if ( !m_hasPlace ) {
        snprintf( text, sizeof( text ), "%s", Language::text( Language::WeatherNone ) );
    } else if ( !shown || m_radarNote[0] != '\0' ) {
        snprintf( text, sizeof( text ), "%s", m_radarNote[0] != '\0' ? m_radarNote : Language::text( Language::RadarJoining ) );
    } else {
        const Radar::Nearest &rain = m_radarNearest;
        const Radar::Nearest &flash = m_flashNearest;
        colour = rain.any ? s_cyan : PageDraw::Grey;
        if ( flash.any && ( flash.km <= s_nearFlash || !rain.any || flash.km <= rain.km ) ) {
            colour = PageDraw::White;
            snprintf( text, sizeof( text ), Language::text( Language::RadarFlashAtFmt ), flash.km,
                      Language::text( static_cast<Language::Text>( Language::WindN + flash.direction ) ) );
        } else if ( rain.any && rain.km < 3 ) {
            snprintf( text, sizeof( text ), "%s", Language::text( Language::RadarHere ) );
        } else if ( rain.any ) {
            snprintf( text, sizeof( text ), Language::text( Language::RadarAtFmt ), rain.km,
                      Language::text( static_cast<Language::Text>( Language::WindN + rain.direction ) ) );
        } else {
            snprintf( text, sizeof( text ), "%s", Language::text( rain.covered ? Language::RadarDry : Language::RadarUnseen ) );
        }
    }
    PageDraw::text( layer, origin, &jetbrains_mono_26, middle, textY, PageDraw::Middle, colour, text );
    if ( shown ) {
        float x = 0;
        float y = 0;
        m_radar->positionOf( m_observer.latitude, m_observer.longitude, x, y );
        x += middle - Radar::Radius;
        y += s_radarY - Radar::Radius;
        for ( int i = 0; i < m_strikeCount; ++i ) {
            const int dx = m_strikes[i].x - Radar::Radius;
            const int dy = m_strikes[i].y - Radar::Radius;
            if ( dx * dx + dy * dy <= s_radarRadius * s_radarRadius ) {
                drawBolt( layer, origin, middle + dx, s_radarY + dy );
            }
        }
        PageDraw::box( layer, origin, x - 5, y - 5, x + 5, y + 5, PageDraw::Amber, LV_RADIUS_CIRCLE );
        PageDraw::source( layer, origin, m_place, m_radar->latitude, m_radar->longitude, m_radar->times[m_radarFrame], m_now, m_offsetMinutes,
                          m_radar->flashesKnown ? "RainViewer, EUMETSAT" : "RainViewer", Screen::fit( 17, 11 ) );
    }
}

void WeatherPages::setRadar( const Radar *radar, const char *note )
{
    const bool changed = radar != m_radar;
    m_radar = radar;
    snprintf( m_radarNote, sizeof( m_radarNote ), "%s", note != nullptr ? note : "" );
    if ( changed ) {
        showRadarFrame( radar != nullptr ? radar->count - 1 : 0 );
        if ( radar != nullptr && radar->count > 1 ) {
            playRadar();
        }
    } else if ( m_drawings[RadarPart] != nullptr ) {
        lv_obj_invalidate( m_drawings[RadarPart] );
    }
}

void WeatherPages::refreshRadar()
{
    showRadarFrame( m_radarFrame );
}

int WeatherPages::takeRadarWish()
{
    const int wish = m_radarWish;
    m_radarWish = 0;
    return wish;
}

void WeatherPages::tapRadar()
{
    if ( m_radar != nullptr && m_radar->count > 1 && m_now - m_radar->askedAt <= Radar::FreshSeconds ) {
        playRadar();
    } else if ( m_hasPlace ) {
        m_radarWish = m_radar == nullptr ? 1 : Radar::FrameCount;
    }
}

void WeatherPages::onRadarTap( lv_event_t *event )
{
    static_cast<WeatherPages *>( lv_event_get_user_data( event ) )->tapRadar();
}

void WeatherPages::playRadar()
{
    if ( m_drawings[RadarPart] == nullptr || m_radarTimer != nullptr ) {
        return;
    }
    showRadarFrame( 0 );
    m_radarTimer = lv_timer_create( onRadarTimer, s_radarStepMs, this );
}

void WeatherPages::onRadarTimer( lv_timer_t *timer )
{
    WeatherPages *page = static_cast<WeatherPages *>( lv_timer_get_user_data( timer ) );
    if ( page->m_radar != nullptr && page->m_radarFrame < page->m_radar->count - 1 ) {
        page->showRadarFrame( page->m_radarFrame + 1 );
        return;
    }
    page->m_radarTimer = nullptr;
    lv_timer_delete( timer );
}

void WeatherPages::showRadarFrame( int frame )
{
    m_radarFrame = frame;
    if ( m_radar == nullptr || m_radarPixels == nullptr ) {
        return;
    }
    m_radarNearest = m_radar->nearest( frame, m_observer.latitude, m_observer.longitude );
    // The lightning goes with the newest picture only.
    const bool flashes = frame == m_radar->count - 1 && m_radar->flashesKnown;
    m_flashNearest = flashes ? m_radar->nearestFlash( m_observer.latitude, m_observer.longitude ) : Radar::Nearest{};
    m_strikeCount = flashes ? m_radar->strikes( m_strikes ) : 0;
    uint16_t colours[Radar::Border + 1];
    for ( int i = 0; i <= Radar::Border; ++i ) {
        colours[i] = lv_color_to_u16( lv_color_hex( s_radarColours[i] ) );
    }
    for ( int y = 0; y < Radar::Size; ++y ) {
        for ( int x = 0; x < Radar::Size; ++x ) {
            const int dx = x - Radar::Radius;
            const int dy = y - Radar::Radius;
            Radar::Cell cell = dx * dx + dy * dy <= s_radarRadius * s_radarRadius ? m_radar->cellAt( frame, x, y ) : Radar::Dry;
            // Where no radar sees: thin stripes, as large grey areas shimmer.
            if ( cell == Radar::NoRadar && ( x + y ) % 8 != 0 ) {
                cell = Radar::Dry;
            }
            m_radarPixels[y * Radar::Size + x] = colours[cell];
        }
    }
    m_radarImage.header.magic = LV_IMAGE_HEADER_MAGIC;
    m_radarImage.header.cf = LV_COLOR_FORMAT_RGB565;
    m_radarImage.header.w = Radar::Size;
    m_radarImage.header.h = Radar::Size;
    m_radarImage.header.stride = Radar::Size * 2;
    m_radarImage.data_size = Radar::Size * Radar::Size * 2;
    m_radarImage.data = reinterpret_cast<const uint8_t *>( m_radarPixels );
    if ( m_drawings[RadarPart] != nullptr ) {
        lv_obj_invalidate( m_drawings[RadarPart] );
    }
}
