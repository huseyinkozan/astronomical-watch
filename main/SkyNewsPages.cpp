#include "SkyNewsPages.h"

#include <cstdio>
#include <cstring>

#include "Fonts.h"
#include "Language.h"
#include "PageDraw.h"
#include "Screen.h"
#include "StarSymbol.h"

static const uint32_t s_clearCell = 0x1E226E;
static const uint32_t s_unknownCell = 0x202020;

void SkyNewsPages::build( lv_obj_t *tile )
{
    m_stack.build( tile, PartCount, Language::text( Language::SkyNewsPageName ) );
    for ( int i = 0; i < PartCount; ++i ) {
        m_drawings[i] = PageDraw::drawing( m_stack.part( i ), i, onDraw, this );
    }
}

void SkyNewsPages::forget()
{
    m_stack.forget();
    for ( int i = 0; i < PartCount; ++i ) {
        m_drawings[i] = nullptr;
    }
}

StackPage &SkyNewsPages::stack()
{
    return m_stack;
}

void SkyNewsPages::show( int64_t now, int utcOffsetMinutes, const Weather *weather, const Tonight::Data *tonight )
{
    const int64_t takenAt = weather != nullptr ? weather->takenAt : 0;
    const bool changed = now / 60 != m_now / 60 || takenAt != m_takenAt || utcOffsetMinutes != m_offsetMinutes;
    m_weather = weather;
    m_tonight = tonight;
    m_now = now;
    m_offsetMinutes = utcOffsetMinutes;
    m_takenAt = takenAt;
    for ( int i = 0; i < PartCount && changed; ++i ) {
        if ( m_drawings[i] != nullptr ) {
            lv_obj_invalidate( m_drawings[i] );
        }
    }
}

void SkyNewsPages::setPlace( const char *place )
{
    snprintf( m_place, sizeof( m_place ), "%s", place );
}

void SkyNewsPages::drawStar( lv_layer_t *layer, int x, int y, int radius, Tonight::Verdict verdict )
{
    const lv_point_t origin = { x, y };
    const uint32_t colour = verdict == Tonight::Unsuitable ? PageDraw::Grey : PageDraw::Amber;
    for ( int row = -radius; row <= radius && verdict != Tonight::Unsuitable; ++row ) {
        float from[2];
        float to[2];
        const int count = StarSymbol::row( static_cast<float>( radius ), static_cast<float>( row ), verdict == Tonight::Partly, from, to );
        for ( int i = 0; i < count; ++i ) {
            PageDraw::box( layer, origin, from[i], static_cast<float>( row ), to[i], static_cast<float>( row ), colour );
        }
    }
    float px[StarSymbol::PointCount];
    float py[StarSymbol::PointCount];
    StarSymbol::points( static_cast<float>( radius ), px, py );
    for ( int i = 0; i < StarSymbol::PointCount; ++i ) {
        const int next = ( i + 1 ) % StarSymbol::PointCount;
        PageDraw::line( layer, origin, px[i], py[i], px[next], py[next], colour, 2 );
    }
}

void SkyNewsPages::onDraw( lv_event_t *event )
{
    const SkyNewsPages *page = static_cast<SkyNewsPages *>( lv_event_get_user_data( event ) );
    lv_layer_t *layer = lv_event_get_layer( event );
    const lv_point_t origin = PageDraw::origin( event );
    PageDraw::title( layer, origin, Language::text( Language::SkyTonight ) );
    Tonight::Forecast forecast = {};
    if ( page->m_tonight != nullptr ) {
        forecast = Tonight::judge( *page->m_tonight, page->m_weather, page->m_now );
    }
    if ( forecast.verdict == Tonight::NoVerdict ) {
        PageDraw::text( layer, origin, &jetbrains_mono_26, StackPage::PartWidth / 2, Screen::Height / 2, PageDraw::Middle, PageDraw::White,
                        Language::text( Language::WeatherNone ) );
        return;
    }
    page->drawTonight( layer, origin, forecast );
    const bool air = forecast.air.seeing != Seeing::Unknown || forecast.air.transparency != Seeing::Unknown;
    PageDraw::source( layer, origin, page->m_place, page->m_weather->latitude, page->m_weather->longitude, page->m_takenAt, page->m_now,
                      page->m_offsetMinutes, air ? "Open-Meteo, 7Timer" : "Open-Meteo" );
}

void SkyNewsPages::drawTonight( lv_layer_t *layer, const lv_point_t &origin, const Tonight::Forecast &forecast ) const
{
    const Tonight::Night &night = m_tonight->night;
    const int middle = StackPage::PartWidth / 2;
    drawStar( layer, origin.x + middle, origin.y + Screen::fit( 134, 101 ), Screen::fit( 27, 20 ), forecast.verdict );
    PageDraw::text( layer, origin, &jetbrains_mono_26, middle, Screen::fit( 180, 137 ), PageDraw::Middle,
                    forecast.verdict == Tonight::Unsuitable ? PageDraw::Grey : PageDraw::Amber,
                    Language::text( static_cast<Language::Text>( Language::TonightSuitable + forecast.verdict - Tonight::Suitable ) ) );

    // The night's hours by their clouds: dark blue clear, the lighter the cloudier.
    const int width = 308 / forecast.cellCount < 34 ? 308 / forecast.cellCount : 34;
    const int left = middle - width * forecast.cellCount / 2;
    const int top = Screen::fit( 204, 158 );
    const int bottom = top + Screen::fit( 26, 20 );
    char text[40];
    for ( int i = 0; i < forecast.cellCount; ++i ) {
        const int x = left + i * width;
        const int cloud = forecast.clouds[i];
        const int grey = 45 + cloud * 17 / 10;
        const uint32_t colour = cloud == Weather::Unknown ? s_unknownCell
                                : ( cloud <= Tonight::ClearCloud ? s_clearCell : static_cast<uint32_t>( grey << 16 | grey << 8 | ( grey + 10 ) ) );
        PageDraw::box( layer, origin, x, top, x + width - 2, bottom, colour );
        if ( i % ( forecast.cellCount > 18 ? 6 : 3 ) == 0 ) {
            const int hour = static_cast<int>( ( forecast.firstCell + i * 3600LL + m_offsetMinutes * 60 ) / 3600 % 24 );
            snprintf( text, sizeof( text ), "%02d", hour );
            PageDraw::text( layer, origin, &jetbrains_mono_18, x + width / 2, bottom + Screen::fit( 16, 14 ), PageDraw::Middle, PageDraw::Grey, text );
        }
    }
    // Where the night stands now.
    const int64_t gone = m_now - forecast.firstCell;
    if ( gone >= 0 && gone < forecast.cellCount * 3600LL ) {
        const float x = left + static_cast<float>( gone ) * width / 3600;
        PageDraw::line( layer, origin, x, top - 5, x, bottom + 3, PageDraw::White, 2 );
    }

    static const Language::Text s_names[] = { Language::TonightClearest, Language::TonightDark, Language::Moon, Language::TonightSeeing,
                                              Language::TonightTransparency };
    for ( int i = 0; i < 5; ++i ) {
        const int y = Screen::fit( 280, 217 ) + i * Screen::fit( 29, 27 );
        const Seeing::Grade grade = i == 3 ? forecast.air.seeing : forecast.air.transparency;
        if ( i == 0 ? forecast.clearEnd == 0 : ( i == 1 && !night.dark ) ) {
            snprintf( text, sizeof( text ), "%s", Language::text( Language::TonightNone ) );
        } else if ( i < 2 ) {
            const int from = static_cast<int>( ( ( i == 0 ? forecast.clearStart : night.start ) + 30 ) / 60 + m_offsetMinutes ) % 1440;
            const int to = static_cast<int>( ( ( i == 0 ? forecast.clearEnd : night.end ) + 30 ) / 60 + m_offsetMinutes ) % 1440;
            if ( i == 0 ) {
                snprintf( text, sizeof( text ), "%02d-%02d", from / 60, to / 60 );
            } else {
                snprintf( text, sizeof( text ), "%02d:%02d-%02d:%02d", from / 60, from % 60, to / 60, to % 60 );
            }
        } else if ( i == 2 ) {
            char percent[8];
            snprintf( percent, sizeof( percent ), Language::text( Language::PercentFmt ), night.moonPercent );
            const int when = static_cast<int>( ( night.moonTime + 30 ) / 60 + m_offsetMinutes ) % 1440;
            char time[8];
            snprintf( time, sizeof( time ), "%02d:%02d", when / 60, when % 60 );
            // The formats of the Moon that stays up or down use only the percentage.
            snprintf( text, sizeof( text ), Language::text( static_cast<Language::Text>( Language::MoonDownFmt + night.moon ) ), percent, time );
        } else {
            snprintf( text, sizeof( text ), "%s",
                      grade == Seeing::Unknown ? "--" : Language::text( static_cast<Language::Text>( Language::GradeExcellent + grade ) ) );
        }
        PageDraw::text( layer, origin, &jetbrains_mono_26, PageDraw::LeftX, y, PageDraw::Left, PageDraw::Grey, Language::text( s_names[i] ) );
        PageDraw::text( layer, origin, &jetbrains_mono_26, PageDraw::RightX, y, PageDraw::Right, PageDraw::White, text );
    }
}
