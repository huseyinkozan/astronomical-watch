#include "SkyNewsPages.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "Dates.h"
#include "Fonts.h"
#include "Language.h"
#include "PageDraw.h"
#include "Screen.h"
#include "StarSymbol.h"
#include "TableText.h"

static const uint32_t s_clearCell = 0x1E226E;
static const uint32_t s_unknownCell = 0x202020;

// The space station.
static const uint32_t s_horizon = 0x464646;
static const uint32_t s_ring = 0x2D2D2D;
static const int s_highPass = 35;  // degrees
static const int s_listRows = 7;
static const char *const s_stationNames[Passes::StationCount] = { "ISS", "Tiangong" };
static const int64_t s_noPassAge = 36 * 3600;

void SkyNewsPages::build( lv_obj_t *tile )
{
    m_tile = tile;
    m_stack.build( tile, PartCount, Language::text( Language::SkyNewsPageName ) );
    // After StackPage's handler, which takes the vertical swipes.
    lv_obj_add_event_cb( tile, onGesture, LV_EVENT_GESTURE, this );
    for ( int i = 0; i < PartCount; ++i ) {
        m_drawings[i] = PageDraw::drawing( m_stack.part( i ), i, onDraw, this );
    }
}

void SkyNewsPages::forget()
{
    if ( m_tile != nullptr ) {
        lv_obj_remove_event_cb_with_user_data( m_tile, onGesture, this );
        m_tile = nullptr;
    }
    m_station = -1;
    m_stack.forget();
    for ( int i = 0; i < PartCount; ++i ) {
        m_drawings[i] = nullptr;
    }
}

StackPage &SkyNewsPages::stack()
{
    return m_stack;
}

bool SkyNewsPages::swipesSideways() const
{
    return m_stack.current() == IssPart && m_data.stations[Passes::Iss] != nullptr && m_data.stations[Passes::Tiangong] != nullptr;
}

int SkyNewsPages::stationShown() const
{
    Passes::Coming first = {};
    if ( m_station >= 0 || Passes::coming( m_data.stations, m_now, &first, 1 ) == 0 ) {
        return m_station >= 0 ? m_station : Passes::Iss;
    }
    return first.station;
}

void SkyNewsPages::onGesture( lv_event_t *event )
{
    SkyNewsPages *self = static_cast<SkyNewsPages *>( lv_event_get_user_data( event ) );
    const lv_dir_t direction = lv_indev_get_gesture_dir( lv_indev_active() );
    if ( self->swipesSideways() && ( direction == LV_DIR_LEFT || direction == LV_DIR_RIGHT ) ) {
        self->m_station = self->stationShown() == Passes::Iss ? Passes::Tiangong : Passes::Iss;
        lv_obj_invalidate( self->m_drawings[IssPart] );
    }
}

void SkyNewsPages::show( int64_t now, int utcOffsetMinutes, const InternetData &data, const Astronomy::Observer *observer )
{
    const int64_t key = ( data.weather != nullptr ? data.weather->takenAt : 0 ) +
                        ( data.stations[Passes::Iss] != nullptr ? data.stations[Passes::Iss]->list.from : 0 ) +
                        ( data.stations[Passes::Tiangong] != nullptr ? data.stations[Passes::Tiangong]->list.from : 0 ) +
                        ( data.sun != nullptr ? data.sun->takenAt : 0 ) + ( data.magnetic != nullptr ? data.magnetic->takenAt : 0 ) +
                        ( data.quakes != nullptr ? data.quakes->takenAt : 0 ) + ( data.asteroids != nullptr ? data.asteroids->takenAt : 0 ) +
                        ( data.launches != nullptr ? data.launches->takenAt : 0 ) + ( data.comet != nullptr ? data.comet->takenAt : 0 );
    const bool changed = now / 60 != m_now / 60 || key != m_dataKey || utcOffsetMinutes != m_offsetMinutes;
    const bool newBest = now / 600 != m_now / 600 || key != m_dataKey;
    m_data = data;
    m_dataKey = key;
    m_now = now;
    m_offsetMinutes = utcOffsetMinutes;
    m_located = observer != nullptr;
    m_observer = m_located ? *observer : Astronomy::Observer{};
    if ( newBest ) {
        m_bestKnown = m_located && data.comet != nullptr && data.comet->best( now, m_observer, m_best );
    }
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
    static const Language::Text s_titles[PartCount] = { Language::SkyTonight, Language::IssName, Language::IssListName, Language::Sun, Language::MagneticName,
                                                          Language::QuakesName, Language::AsteroidsName, Language::LaunchesName };
    if ( part == IssPart || part == IssListPart ) {
        page->drawStation( layer, origin, part );
        return;
    }
    PageDraw::title( layer, origin, Language::text( s_titles[part] ) );
    const InternetData &data = page->m_data;
    Tonight::Forecast forecast = {};
    if ( part == TonightPart && data.tonight != nullptr ) {
        forecast = Tonight::judge( *data.tonight, data.weather, page->m_now );
    }
    bool shown = forecast.verdict != Tonight::NoVerdict;
    if ( part == SunPart ) {
        shown = data.sun != nullptr && data.sun->isFresh( page->m_now );
    } else if ( part == MagneticPart ) {
        shown = data.magnetic != nullptr && data.magnetic->stepAt( page->m_now ) >= 0;
    } else if ( part == QuakesPart ) {
        shown = data.quakes != nullptr && data.quakes->isFresh( page->m_now );
    } else if ( part == AsteroidsPart ) {
        shown = data.asteroids != nullptr && data.asteroids->isFresh( page->m_now );
    } else if ( part == LaunchesPart ) {
        shown = data.launches != nullptr && data.launches->isFresh( page->m_now );
    }
    if ( !shown ) {
        PageDraw::text( layer, origin, &jetbrains_mono_26, StackPage::PartWidth / 2, Screen::Height / 2, PageDraw::Middle, PageDraw::White,
                        Language::text( Language::WeatherNone ) );
        return;
    }
    if ( part == SunPart ) {
        page->drawSun( layer, origin, *data.sun );
        return;
    }
    if ( part == MagneticPart ) {
        page->drawMagnetic( layer, origin, *data.magnetic );
        return;
    }
    if ( part == QuakesPart ) {
        page->drawQuakes( layer, origin, *data.quakes );
        return;
    }
    if ( part == AsteroidsPart ) {
        page->drawAsteroids( layer, origin, *data.asteroids );
        return;
    }
    if ( part == LaunchesPart ) {
        page->drawLaunches( layer, origin, *data.launches );
        return;
    }
    page->drawTonight( layer, origin, forecast );
    const bool air = forecast.air.seeing != Seeing::Unknown || forecast.air.transparency != Seeing::Unknown;
    PageDraw::source( layer, origin, page->m_place, data.weather->latitude, data.weather->longitude, data.weather->takenAt, page->m_now,
                      page->m_offsetMinutes, air ? "Open-Meteo, 7Timer" : "Open-Meteo" );
}

void SkyNewsPages::drawTonight( lv_layer_t *layer, const lv_point_t &origin, const Tonight::Forecast &forecast ) const
{
    const Tonight::Night &night = m_data.tonight->night;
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
    const bool sideways = part == IssPart && swipesSideways();
    const Passes::Station *stations[Passes::StationCount] = {};
    for ( int i = 0; i < Passes::StationCount; ++i ) {
        stations[i] = !sideways || i == stationShown() ? m_data.stations[i] : nullptr;
    }
    Passes::Coming coming[s_listRows];
    const int count = Passes::coming( stations, m_now, coming, s_listRows );
    if ( sideways ) {
        PageDraw::sideways( layer, origin );
        for ( int i = 0; i < Passes::StationCount; ++i ) {
            PageDraw::text( layer, origin, &jetbrains_mono_18, i == Passes::Iss ? 155 : 235, PageDraw::SidewaysY, PageDraw::Middle,
                            i == stationShown() ? PageDraw::White : PageDraw::Dim, s_stationNames[i] );
        }
    }
    // The one of the next pass, or without one a station searched lately: an old search has nothing to say about the next seven days.
    const Passes::Station *station = count > 0 ? m_data.stations[coming[0].station] : nullptr;
    for ( int i = 0; i < Passes::StationCount && station == nullptr; ++i ) {
        const Passes::Station *searched = stations[i];
        station = searched != nullptr && m_now - searched->list.from <= s_noPassAge ? searched : nullptr;
    }
    // One pass goes by its station's name.
    PageDraw::title( layer, origin, part == IssPart && ( sideways || count > 0 ) ? s_stationNames[sideways ? stationShown() : coming[0].station]
                                                                 : Language::text( part == IssPart ? Language::IssName : Language::IssListName ) );
    if ( station == nullptr ) {
        PageDraw::text( layer, origin, &jetbrains_mono_26, middle, Screen::Height / 2, PageDraw::Middle, PageDraw::White, Language::text( Language::WeatherNone ) );
        return;
    }
    if ( count == 0 ) {
        PageDraw::text( layer, origin, &jetbrains_mono_26, middle, Screen::Height / 2 - 17, PageDraw::Middle, PageDraw::White, Language::text( Language::IssNoneDays ) );
        PageDraw::text( layer, origin, &jetbrains_mono_26, middle, Screen::Height / 2 + 17, PageDraw::Middle, PageDraw::White, Language::text( Language::IssNone ) );
    } else if ( part == IssPart ) {
        drawPass( layer, origin, station->list, station->list.passes[coming[0].pass] );
    } else {
        drawPasses( layer, origin, coming, count );
    }
    PageDraw::source( layer, origin, m_place, station->latitude, station->longitude, station->elements.takenAt, m_now, m_offsetMinutes, "CelesTrak" );
}

void SkyNewsPages::drawPass( lv_layer_t *layer, const lv_point_t &origin, const Passes::List &list, const Passes::Pass &pass ) const
{
    // The sky from below: north on top, east on the left.
    const float x = 122;
    const float y = Screen::fit( 199, 158 );
    const float r = Screen::fit( 72, 56 );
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
                    ahead <= 0 ? Language::text( Language::PartToday )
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
        const int row = Screen::fit( 309, 252 ) + i * Screen::fit( 31, 28 );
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

void SkyNewsPages::drawPasses( lv_layer_t *layer, const lv_point_t &origin, const Passes::Coming *coming, int count ) const
{
    static const int s_columns[4] = { PageDraw::LeftX, 176, 250, PageDraw::RightX };
    for ( int i = 0; i < 4; ++i ) {
        PageDraw::text( layer, origin, &jetbrains_mono_16, s_columns[i], Screen::fit( 122, 96 ), i == 0 ? PageDraw::Left : PageDraw::Right, PageDraw::Dim,
                        Language::text( static_cast<Language::Text>( Language::IssHeadDay + i ) ) );
    }
    const int localDay = static_cast<int>( ( m_now + m_offsetMinutes * 60 ) / 86400 );
    // The colour of the time tells the station.
    static const uint32_t s_colours[Passes::StationCount] = { PageDraw::White, PageDraw::Cyan };
    if ( m_data.stations[Passes::Tiangong] != nullptr ) {
        const int y = Screen::fit( 401, 334 );
        PageDraw::text( layer, origin, &jetbrains_mono_18, 150, y, PageDraw::Middle, s_colours[Passes::Iss], s_stationNames[Passes::Iss] );
        PageDraw::text( layer, origin, &jetbrains_mono_18, 235, y, PageDraw::Middle, s_colours[Passes::Tiangong], s_stationNames[Passes::Tiangong] );
    }
    for ( int i = 0; i < count; ++i ) {
        const Passes::List &list = m_data.stations[coming[i].station]->list;
        const Passes::Pass &pass = list.passes[coming[i].pass];
        const int y = Screen::fit( 148, 120 ) + i * Screen::fit( 36, 31 );
        int minute = 0;
        const int ahead = daysAhead( list.from + pass.times[Passes::Appears], minute );
        char text[16];
        PageDraw::text( layer, origin, &jetbrains_mono_26, s_columns[0], y, PageDraw::Left, PageDraw::Grey,
                        ahead <= 0 ? Language::text( Language::IssTodayShort )
                                   : ( ahead == 1 ? Language::text( Language::IssTomorrowShort ) : Language::shortDay( Dates::weekday( localDay + ahead ) ) ) );
        snprintf( text, sizeof( text ), "%02d:%02d", minute / 60, minute % 60 );
        PageDraw::text( layer, origin, &jetbrains_mono_26, s_columns[1], y, PageDraw::Right, s_colours[coming[i].station], text );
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

uint32_t SkyNewsPages::kpColour( int kp )
{
    static const uint32_t s_colours[] = { PageDraw::Green, PageDraw::Yellow, PageDraw::Amber, PageDraw::Red };
    return s_colours[SpaceWeather::levelOf( kp )];
}

// The name and the value of a row.
static void drawRow( lv_layer_t *layer, const lv_point_t &origin, int y, Language::Text name, const char *value )
{
    PageDraw::text( layer, origin, &jetbrains_mono_26, PageDraw::LeftX, y, PageDraw::Left, PageDraw::Grey, Language::text( name ) );
    PageDraw::text( layer, origin, &jetbrains_mono_26, PageDraw::RightX, y, PageDraw::Right, PageDraw::White, value );
}

static void drawDisc( lv_layer_t *layer, const lv_point_t &origin, float x, float y, float radius, uint32_t colour )
{
    PageDraw::box( layer, origin, x - radius, y - radius, x + radius, y + radius, colour, LV_RADIUS_CIRCLE );
}

void SkyNewsPages::drawSun( lv_layer_t *layer, const lv_point_t &origin, const SpaceWeather::Sun &sun ) const
{
    // As the eye sees it from the north: north on top, east on the left.
    const float x = 112;
    const float y = Screen::fit( 192, 154 );
    const float r = Screen::fit( 78, 60 );
    drawDisc( layer, origin, x, y, r, 0xFFBE3C );
    drawDisc( layer, origin, x, y, r - 5, 0xFFCD55 );
    for ( int i = 0; i < sun.spotCount; ++i ) {
        float right = 0;
        float up = 0;
        SpaceWeather::place( sun.spots[i], m_now, right, up );
        const float size = std::fmax( 2.0f, std::sqrt( sun.spots[i].area * 10.0f ) * 0.55f * r / 78 );
        drawDisc( layer, origin, x + r * right, y - r * up, size + 1.5f, 0xC8781E );
        drawDisc( layer, origin, x + r * right, y - r * up, size, 0x46230A );
    }

    const int column = 300;
    char text[40];
    PageDraw::text( layer, origin, &jetbrains_mono_26, column, Screen::fit( 134, 104 ), PageDraw::Middle, PageDraw::Grey, Language::text( Language::SunFlare ) );
    if ( sun.flareAt == 0 ) {
        PageDraw::text( layer, origin, &jetbrains_mono_26, column, Screen::fit( 180, 142 ), PageDraw::Middle, PageDraw::White,
                        sun.flaresKnown ? Language::text( Language::ScaleNone ) : "--" );
    } else {
        const int strength = sun.flareClass == 'X' ? 2 : ( sun.flareClass == 'M' ? 1 : 0 );
        static const uint32_t s_colours[3] = { PageDraw::Green, PageDraw::Amber, PageDraw::Red };
        snprintf( text, sizeof( text ), "%c%d.%d", sun.flareClass, sun.flareTenths / 10, sun.flareTenths % 10 );
        PageDraw::text( layer, origin, &jetbrains_mono_48, column, Screen::fit( 180, 142 ), PageDraw::Middle, s_colours[strength], text );
        int minute = 0;
        const int ahead = daysAhead( sun.flareAt, minute );
        // The day before yesterday only while the data is old: its date.
        const int day = static_cast<int>( ( sun.flareAt + m_offsetMinutes * 60 ) / 86400 );
        snprintf( text, sizeof( text ), "%s %02d:%02d",
                  ahead >= 0 ? Language::text( Language::SunToday ) : ( ahead == -1 ? Language::text( Language::SunYesterday ) : Language::shortDay( Dates::weekday( day ) ) ),
                  minute / 60, minute % 60 );
        PageDraw::text( layer, origin, &jetbrains_mono_18, column, Screen::fit( 222, 176 ), PageDraw::Middle, PageDraw::Grey, text );
        PageDraw::text( layer, origin, &jetbrains_mono_26, column, Screen::fit( 252, 202 ), PageDraw::Middle, s_colours[strength],
                        Language::text( static_cast<Language::Text>( Language::FlareWeak + strength ) ) );
    }

    const int top = Screen::fit( 302, 246 );
    const int step = Screen::fit( 32, 29 );
    snprintf( text, sizeof( text ), "%d", sun.spotCount );
    drawRow( layer, origin, top, Language::SunGroups, text );
    snprintf( text, sizeof( text ), "%d", sun.spotNumber );
    drawRow( layer, origin, top + step, Language::SunNumber, text );
    snprintf( text, sizeof( text ), sun.wind != 0 ? "%d km/s" : "--", sun.wind );
    drawRow( layer, origin, top + 2 * step, Language::SunWind, text );
    const int chance = m_data.magnetic != nullptr && m_data.magnetic->stepAt( m_now ) >= 0 ? m_data.magnetic->flareChance : static_cast<int>( SpaceWeather::Unknown );
    snprintf( text, sizeof( text ), chance != SpaceWeather::Unknown ? Language::text( Language::PercentFmt ) : "--", chance );
    drawRow( layer, origin, top + 3 * step, Language::SunChance, text );
    PageDraw::taken( layer, origin, sun.takenAt, m_now, m_offsetMinutes, "NOAA SWPC" );
}

void SkyNewsPages::drawMagnetic( lv_layer_t *layer, const lv_point_t &origin, const SpaceWeather::Magnetic &magnetic ) const
{
    const int kp = magnetic.kpAt( m_now );
    char text[40];
    const int head = Screen::fit( 142, 110 );
    PageDraw::text( layer, origin, &jetbrains_mono_26, 120, head, PageDraw::Middle, PageDraw::Grey, "Kp" );
    snprintf( text, sizeof( text ), "%d", kp );
    PageDraw::text( layer, origin, &jetbrains_mono_48, 180, head - 2, PageDraw::Middle, kpColour( kp ), text );
    PageDraw::text( layer, origin, &jetbrains_mono_26, 280, head, PageDraw::Middle, kpColour( kp ),
                    Language::text( static_cast<Language::Text>( Language::KpQuiet + SpaceWeather::levelOf( kp ) ) ) );

    // A bar for each three hours, from a day ago to two days ahead.
    const int bars = 24;
    const int past = 8;
    const float left = 45;
    const float step = 13.4f;
    const int base = Screen::fit( 270, 214 );
    const float unit = Screen::fit( 10, 8 );
    for ( int limit = 5; limit <= 9; limit += 4 ) {
        PageDraw::line( layer, origin, left, base - limit * unit, 365, base - limit * unit, 0x3C3C3C, 1 );
        snprintf( text, sizeof( text ), "%d", limit );
        PageDraw::text( layer, origin, &jetbrains_mono_14, 376, static_cast<int>( base - limit * unit ), PageDraw::Middle, PageDraw::Grey, text );
    }
    const int first = magnetic.stepAt( m_now ) - past;
    for ( int i = 0; i < bars; ++i ) {
        if ( first + i < 0 || first + i >= magnetic.count ) {
            continue;
        }
        const int tenths = magnetic.steps[first + i];
        const float x = left + i * step;
        uint32_t colour = kpColour( ( tenths + 5 ) / 10 );
        if ( i > past ) {
            // The forecast darker: 60 percent of each part.
            colour = ( colour >> 16 ) * 6 / 10 << 16 | ( colour >> 8 & 0xFF ) * 6 / 10 << 8 | ( colour & 0xFF ) * 6 / 10;
        }
        PageDraw::box( layer, origin, x, base - std::fmax( tenths / 10.0f, 0.3f ) * unit, x + 11, base, colour );
    }
    const float start = static_cast<float>( magnetic.firstStep - m_now ) / SpaceWeather::Magnetic::StepSeconds + first;
    const float nowX = left - start * step;
    PageDraw::line( layer, origin, nowX, base - 9.4f * unit, nowX, base, PageDraw::White, 1 );
    const int labels = base + Screen::fit( 16, 14 );
    PageDraw::text( layer, origin, &jetbrains_mono_16, static_cast<int>( nowX ), labels, PageDraw::Middle, PageDraw::Grey, Language::text( Language::KpNow ) );
    const int today = static_cast<int>( ( m_now + m_offsetMinutes * 60 ) / 86400 );
    for ( int day = today - 1; day <= today + 2; ++day ) {
        const float noonX = nowX + static_cast<float>( day * 86400LL + 43200 - m_offsetMinutes * 60 - m_now ) / SpaceWeather::Magnetic::StepSeconds * step;
        if ( noonX > left + 10 && noonX < 355 && std::fabs( noonX - nowX ) > 46 ) {
            PageDraw::text( layer, origin, &jetbrains_mono_16, static_cast<int>( noonX ), labels, PageDraw::Middle, PageDraw::Grey,
                            Language::shortDay( Dates::weekday( day ) ) );
        }
    }

    // NOAA's scales; that of the storms is Kp from 5 on.
    const int scales[3] = { kp > 4 ? kp - 4 : 0, magnetic.radio, magnetic.particles };
    static const char s_letters[3] = { 'G', 'R', 'S' };
    const int top = Screen::fit( 316, 252 );
    const int rows = Screen::fit( 31, 28 );
    for ( int i = 0; i < 3; ++i ) {
        const Language::Text word = i == 1 && scales[i] == 0 ? Language::RadioNormal : static_cast<Language::Text>( Language::ScaleNone + scales[i] );
        if ( scales[i] == SpaceWeather::Unknown ) {
            snprintf( text, sizeof( text ), "--" );
        } else {
            snprintf( text, sizeof( text ), "%s  %c%d", Language::text( word ), s_letters[i], scales[i] );
        }
        drawRow( layer, origin, top + i * rows, static_cast<Language::Text>( Language::MagneticStorm + i ), text );
    }
    // In the dark of the coming day.
    const SpaceWeather::Aurora aurora = SpaceWeather::aurora( magnetic.highest( m_now ), static_cast<float>( m_observer.latitude ),
                                                                static_cast<float>( m_observer.longitude ) );
    drawRow( layer, origin, top + 3 * rows, Language::MagneticAurora,
             m_located ? Language::text( static_cast<Language::Text>( Language::AuroraNotSeen + aurora ) ) : "--" );
    PageDraw::taken( layer, origin, magnetic.takenAt, m_now, m_offsetMinutes, "NOAA SWPC" );
}

void SkyNewsPages::drawQuakes( lv_layer_t *layer, const lv_point_t &origin, const Quakes &quakes ) const
{
    char text[40];
    const Quakes::Limits &limits = quakes.limits;
    int length = snprintf( text, sizeof( text ), "M%d+ %d km, ", limits.nearMagnitude, limits.nearKm );
    if ( limits.hasFar() ) {
        length += snprintf( text + length, sizeof( text ) - length, "M%d+ %d km, ", limits.farMagnitude, limits.farKm );
    }
    snprintf( text + length, sizeof( text ) - length, Language::text( Language::QuakesDaysFmt ), Quakes::Days );
    PageDraw::text( layer, origin, &jetbrains_mono_16, StackPage::PartWidth / 2, Screen::fit( 120, 94 ), PageDraw::Middle, PageDraw::Dim, text );
    if ( quakes.count == 0 ) {
        PageDraw::text( layer, origin, &jetbrains_mono_26, StackPage::PartWidth / 2, Screen::Height / 2, PageDraw::Middle, PageDraw::White,
                        Language::text( Language::QuakesNone ) );
    }
    for ( int i = 0; i < quakes.count; ++i ) {
        const Quakes::Quake &quake = quakes.list[i];
        const int y = Screen::fit( 150, 122 ) + i * Screen::fit( 38, 31 );
        snprintf( text, sizeof( text ), "%d.%d", quake.magnitude / 10, quake.magnitude % 10 );
        PageDraw::text( layer, origin, &jetbrains_mono_26, PageDraw::LeftX, y, PageDraw::Left,
                        quake.magnitude >= 50 ? PageDraw::Red : ( quake.magnitude >= 40 ? PageDraw::Amber : PageDraw::White ), text );
        int wind = 0;
        snprintf( text, sizeof( text ), "%d km", quake.distanceKm( m_observer, wind ) );
        PageDraw::text( layer, origin, &jetbrains_mono_26, 198, y, PageDraw::Right, PageDraw::White, text );
        PageDraw::text( layer, origin, &jetbrains_mono_26, 210, y, PageDraw::Left, PageDraw::Grey, Language::text( static_cast<Language::Text>( Language::WindN + wind ) ) );
        int minute = 0;
        const int ahead = daysAhead( quake.time, minute );
        if ( ahead >= 0 ) {
            snprintf( text, sizeof( text ), "%02d:%02d", minute / 60, minute % 60 );
        } else if ( ahead == -1 ) {
            snprintf( text, sizeof( text ), "%s", Language::text( Language::SunYesterday ) );
        } else {
            int year = 0;
            int month = 0;
            int day = 0;
            Dates::civil( static_cast<int>( ( quake.time + m_offsetMinutes * 60 ) / 86400 ), year, month, day );
            snprintf( text, sizeof( text ), "%d %s", day, Language::shortMonth( month ) );
        }
        PageDraw::text( layer, origin, &jetbrains_mono_26, PageDraw::RightX, y, PageDraw::Right, PageDraw::Grey, text );
    }
    PageDraw::source( layer, origin, m_place, quakes.latitude, quakes.longitude, quakes.takenAt, m_now, m_offsetMinutes, "EMSC" );
}

void SkyNewsPages::dayName( int64_t time, char *text, int size ) const
{
    int minute = 0;
    const int ahead = daysAhead( time, minute );
    if ( ahead == 0 || ahead == -1 ) {
        snprintf( text, size, "%s", Language::text( ahead == 0 ? Language::SunToday : Language::SunYesterday ) );
        return;
    }
    int year = 0;
    int month = 0;
    int day = 0;
    Dates::civil( static_cast<int>( ( time + m_offsetMinutes * 60 ) / 86400 ), year, month, day );
    snprintf( text, size, "%d %s", day, Language::shortMonth( month ) );
}

void SkyNewsPages::drawAsteroids( lv_layer_t *layer, const lv_point_t &origin, const Asteroids &asteroids ) const
{
    const int middle = StackPage::PartWidth / 2;
    PageDraw::text( layer, origin, &jetbrains_mono_16, middle, Screen::fit( 116, 92 ), PageDraw::Middle, PageDraw::Dim, Language::text( Language::AsteroidsInfo ) );
    // The Earth at the left, the Moon's distance as the unit.
    const float left = 48;
    const float unit = 32;
    const int scaleY = Screen::fit( 150, 118 );
    const int labelY = scaleY + Screen::fit( 20, 17 );
    char text[40];
    PageDraw::line( layer, origin, left, scaleY, left + Asteroids::MostMoonDistances * unit, scaleY, 0x3C3C3C, 1 );
    PageDraw::box( layer, origin, left - 9, scaleY - 9, left + 9, scaleY + 9, 0x4682E6, LV_RADIUS_CIRCLE );
    PageDraw::text( layer, origin, &jetbrains_mono_16, static_cast<int>( left + unit ), labelY, PageDraw::Middle, PageDraw::Grey, Language::text( Language::Moon ) );
    for ( int mark = 5; mark <= Asteroids::MostMoonDistances; mark += 5 ) {
        const float x = left + mark * unit;
        PageDraw::line( layer, origin, x, scaleY - 4, x, scaleY + 4, PageDraw::Grey, 1 );
        snprintf( text, sizeof( text ), "%d", mark );
        PageDraw::text( layer, origin, &jetbrains_mono_16, static_cast<int>( x ), labelY, PageDraw::Middle, PageDraw::Grey, text );
    }
    PageDraw::box( layer, origin, left + unit - 4, scaleY - 4, left + unit + 4, scaleY + 4, 0xE1E1EB, LV_RADIUS_CIRCLE );
    if ( asteroids.count == 0 ) {
        PageDraw::text( layer, origin, &jetbrains_mono_26, middle, Screen::Height / 2, PageDraw::Middle, PageDraw::White, Language::text( Language::AsteroidsNone ) );
    }
    // A bright comet takes the first row.
    const bool comet = m_data.comet != nullptr && m_data.comet->isShown( m_now );
    const int rows = Asteroids::Rows - ( comet ? 1 : 0 );
    if ( comet ) {
        drawComet( layer, origin, Screen::fit( 204, 162 ), *m_data.comet );
    }
    const int first = asteroids.first( m_now, rows );
    for ( int i = 0; i < rows && first + i < asteroids.count; ++i ) {
        const Asteroids::Pass &pass = asteroids.list[first + i];
        const bool over = pass.time < m_now;
        const uint32_t colour = over ? PageDraw::Grey : PageDraw::White;
        const float x = left + pass.distance / 100.0f * unit;
        PageDraw::box( layer, origin, x - 4, scaleY - 4, x + 4, scaleY + 4, over ? PageDraw::Dim : PageDraw::Amber, LV_RADIUS_CIRCLE );
        const int y = Screen::fit( 204, 162 ) + ( i + Asteroids::Rows - rows ) * Screen::fit( 44, 38 );
        PageDraw::text( layer, origin, &jetbrains_mono_26, PageDraw::LeftX, y, PageDraw::Left, colour, pass.name );
        const int tenths = ( pass.distance + 5 ) / 10;
        snprintf( text, sizeof( text ), "%d.%d", tenths / 10, tenths % 10 );
        PageDraw::text( layer, origin, &jetbrains_mono_26, PageDraw::RightX, y, PageDraw::Right, colour, text );
        if ( pass.metres != 0 ) {
            if ( pass.metres < 1000 ) {
                snprintf( text, sizeof( text ), "~%d m", pass.metres );
            } else {
                snprintf( text, sizeof( text ), "~%.1f km", pass.metres / 1000.0 );
            }
            PageDraw::text( layer, origin, &jetbrains_mono_18, 300, y, PageDraw::Right, PageDraw::Grey, text );
        }
        char day[16];
        dayName( pass.time, day, sizeof( day ) );
        int minute = 0;
        daysAhead( pass.time, minute );
        snprintf( text, sizeof( text ), "%s %02d:%02d", day, minute / 60, minute % 60 );
        PageDraw::text( layer, origin, &jetbrains_mono_16, PageDraw::LeftX, y + Screen::fit( 21, 19 ), PageDraw::Left, PageDraw::Grey, text );
    }
    PageDraw::taken( layer, origin, asteroids.takenAt, m_now, m_offsetMinutes, comet ? "NASA JPL, COBS" : "NASA JPL" );
}

void SkyNewsPages::drawComet( lv_layer_t *layer, const lv_point_t &origin, int y, const Comet &comet ) const
{
    const float x = 43;
    const float headY = y + 6;
    static const float s_tails[3][2] = { { 19, -7 }, { 19, -14 }, { 11, -14 } };
    for ( int i = 0; i < 3; ++i ) {
        PageDraw::line( layer, origin, x, headY, x + s_tails[i][0], headY + s_tails[i][1], PageDraw::Cyan, 2 );
    }
    PageDraw::box( layer, origin, x - 4, headY - 4, x + 4, headY + 4, PageDraw::White, LV_RADIUS_CIRCLE );
    const int left = 74;
    const int noteY = y + Screen::fit( 21, 19 );
    char text[40];
    TableText::fitWithDots( comet.name, 15, text, sizeof( text ) );
    const char *second = strchr( comet.name, '-' );
    if ( second != nullptr && strcmp( text, comet.name ) != 0 ) {
        // Too long with all its discoverers: the first alone.
        snprintf( text, sizeof( text ), "%.*s", static_cast<int>( second - comet.name ), comet.name );
    }
    PageDraw::text( layer, origin, &jetbrains_mono_26, left, y, PageDraw::Left, PageDraw::White, text );
    snprintf( text, sizeof( text ), "%s%d.%d", comet.magnitude < 0 ? "-" : "", std::abs( comet.magnitude ) / 10, std::abs( comet.magnitude ) % 10 );
    PageDraw::text( layer, origin, &jetbrains_mono_26, PageDraw::RightX, y, PageDraw::Right, PageDraw::Cyan, text );
    PageDraw::text( layer, origin, &jetbrains_mono_16, left, noteY, PageDraw::Left, PageDraw::Grey, Language::text( Language::CometName ) );
    if ( m_bestKnown ) {
        int minute = 0;
        daysAhead( m_best.time, minute );
        snprintf( text, sizeof( text ), "%02d:%02d  %s  %d\u00B0", minute / 60, minute % 60,
                  Language::text( static_cast<Language::Text>( Language::WindN + m_best.wind ) ), m_best.altitude );
        PageDraw::text( layer, origin, &jetbrains_mono_16, PageDraw::RightX, noteY, PageDraw::Right, PageDraw::Cyan, text );
    }
}

void SkyNewsPages::drawLaunches( lv_layer_t *layer, const lv_point_t &origin, const Launches &launches ) const
{
    const int first = launches.first( m_now );
    for ( int i = 0; i < Launches::Rows && first + i < launches.count; ++i ) {
        const Launches::Launch &launch = launches.list[first + i];
        const bool coming = launch.sure && launch.time > m_now;
        const int y = Screen::fit( 126, 100 ) + i * Screen::fit( 60, 51 );
        char day[16];
        char text[40];
        dayName( launch.time, day, sizeof( day ) );
        if ( launch.sure ) {
            int minute = 0;
            daysAhead( launch.time, minute );
            snprintf( text, sizeof( text ), "%s %02d:%02d", day, minute / 60, minute % 60 );
        } else {
            snprintf( text, sizeof( text ), "%s ?", day );
        }
        PageDraw::text( layer, origin, &jetbrains_mono_26, PageDraw::RightX, y, PageDraw::Right, coming ? PageDraw::Amber : PageDraw::Grey, text );
        // 22 letters fit in a row, with a wider gap where a day alone follows; a Turkish one can be two bytes.
        int letters = launch.sure ? 1 : 2;
        for ( int k = 0; text[k] != '\0'; ++k ) {
            letters += ( text[k] & 0xC0 ) != 0x80 ? 1 : 0;
        }
        char name[sizeof( launch.rocket )];
        Launches::shortName( launch.rocket, 22 - letters, name, sizeof( name ) );
        PageDraw::text( layer, origin, &jetbrains_mono_26, PageDraw::LeftX, y, PageDraw::Left, coming ? PageDraw::White : PageDraw::Grey, name );
        PageDraw::text( layer, origin, &jetbrains_mono_16, PageDraw::LeftX, y + 25, PageDraw::Left, PageDraw::Grey, launch.mission );
        PageDraw::text( layer, origin, &jetbrains_mono_16, PageDraw::RightX, y + 25, PageDraw::Right, PageDraw::Dim, launch.site );
    }
    PageDraw::taken( layer, origin, launches.takenAt, m_now, m_offsetMinutes, "The Space Devs" );
}
