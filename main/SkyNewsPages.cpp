#include "SkyNewsPages.h"

#include <cmath>
#include <cstdio>
#include <cstring>

#include "Dates.h"
#include "Fonts.h"
#include "Language.h"
#include "PageDraw.h"
#include "Screen.h"
#include "StarSymbol.h"

static const uint32_t s_clearCell = 0x1E226E;
static const uint32_t s_unknownCell = 0x202020;

// The space station.
static const uint32_t s_horizon = 0x464646;
static const uint32_t s_ring = 0x2D2D2D;
static const int s_highPass = 35;  // degrees
static const int s_listRows = 7;
static const int64_t s_noPassAge = 36 * 3600;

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

void SkyNewsPages::show( int64_t now, int utcOffsetMinutes, const Weather *weather, const Tonight::Data *tonight,
                         const Passes::Station *station )
{
    const int64_t takenAt = weather != nullptr ? weather->takenAt : 0;
    const int64_t searchedAt = station != nullptr ? station->list.from : 0;
    const bool changed = now / 60 != m_now / 60 || takenAt != m_takenAt || utcOffsetMinutes != m_offsetMinutes ||
                         searchedAt != m_searchedAt;
    m_weather = weather;
    m_tonight = tonight;
    m_station = station;
    m_searchedAt = searchedAt;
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
    const int part = static_cast<int>( reinterpret_cast<intptr_t>( lv_obj_get_user_data( lv_event_get_target_obj( event ) ) ) );
    static const Language::Text s_titles[PartCount] = { Language::SkyTonight, Language::IssName, Language::IssListName };
    PageDraw::title( layer, origin, Language::text( s_titles[part] ) );
    if ( part != TonightPart ) {
        page->drawStation( layer, origin, part );
        return;
    }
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

int SkyNewsPages::daysAhead( int64_t time, int &minute ) const
{
    const int64_t local = time + m_offsetMinutes * 60;
    minute = static_cast<int>( local % 86400 / 60 );
    return static_cast<int>( local / 86400 - ( m_now + m_offsetMinutes * 60 ) / 86400 );
}

void SkyNewsPages::drawStation( lv_layer_t *layer, const lv_point_t &origin, int part ) const
{
    const int middle = StackPage::PartWidth / 2;
    const int next = m_station != nullptr ? m_station->list.next( m_now ) : -1;
    // An old search has nothing to say about the next seven days.
    if ( m_station == nullptr || ( next < 0 && m_now - m_station->list.from > s_noPassAge ) ) {
        PageDraw::text( layer, origin, &jetbrains_mono_26, middle, Screen::Height / 2, PageDraw::Middle, PageDraw::White, Language::text( Language::WeatherNone ) );
        return;
    }
    if ( next < 0 ) {
        PageDraw::text( layer, origin, &jetbrains_mono_26, middle, Screen::Height / 2 - 17, PageDraw::Middle, PageDraw::White, Language::text( Language::IssNoneDays ) );
        PageDraw::text( layer, origin, &jetbrains_mono_26, middle, Screen::Height / 2 + 17, PageDraw::Middle, PageDraw::White, Language::text( Language::IssNone ) );
    } else if ( part == IssPart ) {
        drawPass( layer, origin, m_station->list, m_station->list.passes[next] );
    } else {
        drawPasses( layer, origin, m_station->list, next );
    }
    PageDraw::source( layer, origin, m_place, m_station->latitude, m_station->longitude, m_station->elements.takenAt, m_now, m_offsetMinutes, "CelesTrak" );
}

void SkyNewsPages::drawPass( lv_layer_t *layer, const lv_point_t &origin, const Passes::List &list, const Passes::Pass &pass ) const
{
    // The sky from below: north on top, east on the left.
    const float x = 122;
    const float y = Screen::fit( 202, 160 );
    const float r = Screen::fit( 74, 58 );
    for ( int ring = 1; ring <= 3; ++ring ) {
        PageDraw::ring( layer, origin, x, y, r * ring / 3, ring == 3 ? s_horizon : s_ring );
    }
    static const Language::Text s_winds[4] = { Language::WindN, Language::WindE, Language::WindS, Language::WindW };
    static const int8_t s_sides[4][2] = { { 0, -1 }, { -1, 0 }, { 0, 1 }, { 1, 0 } };
    for ( int i = 0; i < 4; ++i ) {
        PageDraw::text( layer, origin, &jetbrains_mono_18, static_cast<int>( x + s_sides[i][0] * ( r + 13 ) ), static_cast<int>( y + s_sides[i][1] * ( r + 13 ) ),
                        PageDraw::Middle, PageDraw::Grey, Language::text( s_winds[i] ) );
    }
    const float k = r / 100;
    for ( int track = 0; track < 2; ++track ) {
        const Passes::Point *p = track == 0 ? pass.whole : pass.seen;
        for ( int i = 1; i < Passes::TrackCount; ++i ) {
            PageDraw::line( layer, origin, x + k * p[i - 1].x, y + k * p[i - 1].y, x + k * p[i].x, y + k * p[i].y, track == 0 ? PageDraw::Dim : PageDraw::Amber,
                            track == 0 ? 2 : 4 );
        }
    }
    const Passes::Point &end = pass.seen[Passes::TrackCount - 1];
    const Passes::Point &before = pass.seen[Passes::TrackCount - 2];
    const float way = std::atan2( static_cast<float>( end.y - before.y ), static_cast<float>( end.x - before.x ) );
    for ( int side = -1; side <= 1; side += 2 ) {
        PageDraw::line( layer, origin, x + k * end.x, y + k * end.y, x + k * end.x + 11 * std::cos( way + side * 2.6f ), y + k * end.y + 11 * std::sin( way + side * 2.6f ),
                        PageDraw::Amber, 4 );
    }

    const int column = 302;
    int minute = 0;
    const int ahead = daysAhead( list.from + pass.times[Passes::Appears], minute );
    const int localDay = static_cast<int>( ( m_now + m_offsetMinutes * 60 ) / 86400 );
    char text[40];
    PageDraw::text( layer, origin, &jetbrains_mono_26, column, Screen::fit( 134, 104 ), PageDraw::Middle, PageDraw::Grey,
                    ahead <= 0 ? Language::text( Language::WeatherToday )
                               : ( ahead == 1 ? Language::text( Language::IssTomorrow ) : Language::dayName( Dates::weekday( localDay + ahead ) ) ) );
    snprintf( text, sizeof( text ), "%02d:%02d", minute / 60, minute % 60 );
    PageDraw::text( layer, origin, &jetbrains_mono_48, column, Screen::fit( 178, 142 ), PageDraw::Middle, PageDraw::White, text );
    const int seconds = pass.times[Passes::Vanishes] - pass.times[Passes::Appears];
    snprintf( text, sizeof( text ), Language::text( Language::IssLengthFmt ), seconds / 60, seconds % 60 );
    PageDraw::text( layer, origin, &jetbrains_mono_18, column, Screen::fit( 222, 180 ), PageDraw::Middle, PageDraw::Grey, text );
    const int height = pass.altitudes[Passes::Highest];
    PageDraw::text( layer, origin, &jetbrains_mono_26, column, Screen::fit( 252, 206 ), PageDraw::Middle, PageDraw::Amber,
                    Language::text( height > 60 ? Language::IssOverhead : ( height > s_highPass ? Language::IssHigh : Language::IssLow ) ) );

    for ( int i = 0; i < Passes::MomentCount; ++i ) {
        const int row = Screen::fit( 314, 258 ) + i * Screen::fit( 34, 30 );
        daysAhead( list.from + pass.times[i], minute );
        PageDraw::text( layer, origin, &jetbrains_mono_26, PageDraw::LeftX, row, PageDraw::Left, PageDraw::Grey,
                        Language::text( static_cast<Language::Text>( Language::IssAppears + i ) ) );
        snprintf( text, sizeof( text ), "%02d:%02d", minute / 60, minute % 60 );
        PageDraw::text( layer, origin, &jetbrains_mono_26, 276, row, PageDraw::Right, PageDraw::White, text );
        PageDraw::text( layer, origin, &jetbrains_mono_26, column, row, PageDraw::Middle, PageDraw::White,
                        Language::text( static_cast<Language::Text>( Language::WindN + pass.winds[i] ) ) );
        snprintf( text, sizeof( text ), "%d°", pass.altitudes[i] );
        PageDraw::text( layer, origin, &jetbrains_mono_26, PageDraw::RightX, row, PageDraw::Right, PageDraw::White, text );
    }
}

void SkyNewsPages::drawPasses( lv_layer_t *layer, const lv_point_t &origin, const Passes::List &list, int first ) const
{
    static const int s_columns[4] = { PageDraw::LeftX, 176, 250, PageDraw::RightX };
    for ( int i = 0; i < 4; ++i ) {
        PageDraw::text( layer, origin, &jetbrains_mono_16, s_columns[i], Screen::fit( 122, 96 ), i == 0 ? PageDraw::Left : PageDraw::Right, PageDraw::Dim,
                        Language::text( static_cast<Language::Text>( Language::IssHeadDay + i ) ) );
    }
    const int localDay = static_cast<int>( ( m_now + m_offsetMinutes * 60 ) / 86400 );
    for ( int i = 0; i < s_listRows && first + i < list.count; ++i ) {
        const Passes::Pass &pass = list.passes[first + i];
        const int y = Screen::fit( 150, 122 ) + i * Screen::fit( 38, 31 );
        int minute = 0;
        const int ahead = daysAhead( list.from + pass.times[Passes::Appears], minute );
        char text[16];
        PageDraw::text( layer, origin, &jetbrains_mono_26, s_columns[0], y, PageDraw::Left, PageDraw::Grey,
                        ahead <= 0 ? Language::text( Language::IssTodayShort )
                                   : ( ahead == 1 ? Language::text( Language::IssTomorrowShort ) : Language::shortDay( Dates::weekday( localDay + ahead ) ) ) );
        snprintf( text, sizeof( text ), "%02d:%02d", minute / 60, minute % 60 );
        PageDraw::text( layer, origin, &jetbrains_mono_26, s_columns[1], y, PageDraw::Right, PageDraw::White, text );
        const int minutes = ( pass.times[Passes::Vanishes] - pass.times[Passes::Appears] + 30 ) / 60;
        snprintf( text, sizeof( text ), Language::text( Language::IssMinutesFmt ), minutes );
        PageDraw::text( layer, origin, &jetbrains_mono_26, s_columns[2], y, PageDraw::Right, PageDraw::Grey, text );
        PageDraw::text( layer, origin, &jetbrains_mono_26, 318, y, PageDraw::Right, PageDraw::Grey,
                        Language::text( static_cast<Language::Text>( Language::WindN + pass.winds[Passes::Highest] ) ) );
        const int height = pass.altitudes[Passes::Highest];
        snprintf( text, sizeof( text ), "%d°", height );
        PageDraw::text( layer, origin, &jetbrains_mono_26, s_columns[3], y, PageDraw::Right, height > s_highPass ? PageDraw::Amber : PageDraw::White, text );
    }
}
