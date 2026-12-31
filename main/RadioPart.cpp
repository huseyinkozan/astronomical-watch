#include "RadioPart.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>

#include "Fonts.h"
#include "Language.h"
#include "PageDraw.h"
#include "Screen.h"
#include "TableText.h"

static const int s_fmRows = Screen::fit( 8, 7 );
static const int s_rows = 7;  // of the stations on the other waves
static const uint32_t s_closed = 0x6E6E6E;

void RadioPart::build( StackPage &stack, int part )
{
    m_stack = &stack;
    m_part = part;
    m_drawing = PageDraw::drawing( stack.part( part ), 0, onDraw, this );
    m_tile = lv_obj_get_parent( stack.part( part ) );
    lv_obj_add_event_cb( m_tile, onGesture, LV_EVENT_GESTURE, this );
    showScreen();
}

void RadioPart::forget()
{
    if ( m_tile != nullptr ) {
        lv_obj_remove_event_cb_with_user_data( m_tile, onGesture, this );
        m_tile = nullptr;
    }
    m_drawing = nullptr;
    m_screen = 0;
}

bool RadioPart::swipesSideways() const
{
    return m_drawing != nullptr && m_stack->current() == m_part;
}

void RadioPart::setPlace( const char *place )
{
    snprintf( m_place, sizeof( m_place ), "%s", place );
}

static int pagesOf( int rows, int perScreen )
{
    return rows > 0 ? ( rows + perScreen - 1 ) / perScreen : 1;
}

int RadioPart::screensOf( int kind ) const
{
    switch ( kind ) {
    case Fm:
        return m_fmOn ? pagesOf( m_fm != nullptr ? m_fm->count : 0, s_fmRows ) : 0;
    case Medium:
        return pagesOf( m_mediumCount, s_rows );
    case OnAir:
        return m_shortWave != nullptr ? pagesOf( m_onAirCount, s_rows ) : 0;
    default:
        return 1;
    }
}

int RadioPart::screens() const
{
    int count = 0;
    for ( int kind = 0; kind < KindCount; ++kind ) {
        count += screensOf( kind );
    }
    return count;
}

int RadioPart::kindShown( int &screen ) const
{
    screen = m_screen;
    int kind = Fm;
    while ( kind < Bands && screen >= screensOf( kind ) ) {
        screen -= screensOf( kind );
        ++kind;
    }
    return kind;
}

void RadioPart::showScreen()
{
    m_stack->setScreens( m_part, m_located ? screens() : 0, m_screen );
    lv_obj_invalidate( m_drawing );
}

void RadioPart::onGesture( lv_event_t *event )
{
    RadioPart *self = static_cast<RadioPart *>( lv_event_get_user_data( event ) );
    const lv_dir_t direction = lv_indev_get_gesture_dir( lv_indev_active() );
    if ( !self->swipesSideways() || ( direction != LV_DIR_LEFT && direction != LV_DIR_RIGHT ) ) {
        return;
    }
    const int count = self->screens();
    self->m_screen = ( self->m_screen + ( direction == LV_DIR_LEFT ? 1 : count - 1 ) ) % count;
    self->showScreen();
}

void RadioPart::show( int64_t now, int utcOffsetMinutes, bool fmOn, const FmList *fm, const ShortList *shortWave, const Astronomy::Observer *observer )
{
    const bool moved = ( observer != nullptr ) != m_located ||
                       ( observer != nullptr && ( observer->latitude != m_observer.latitude || observer->longitude != m_observer.longitude ) );
    const bool changed = moved || now / 60 != m_now / 60 || utcOffsetMinutes != m_offsetMinutes || fmOn != m_fmOn || fm != m_fm || shortWave != m_shortWave;
    m_offsetMinutes = utcOffsetMinutes;
    m_located = observer != nullptr;
    m_observer = m_located ? *observer : Astronomy::Observer{};
    if ( m_drawing == nullptr || !changed ) {
        m_fmOn = fmOn;
        m_fm = fm;
        m_shortWave = shortWave;
        // As a new page: everything is computed at its first second.
        m_now = m_drawing == nullptr ? 0 : now;
        return;
    }
    // Stations come and go each minute: the wearer stays on the kind of screen shown.
    int screen = 0;
    const int kind = kindShown( screen );
    m_fmOn = fmOn;
    m_fm = fm;
    m_shortWave = shortWave;
    m_now = now;
    if ( m_located ) {
        const bool night = Radio::isNight( now, m_observer );
        // Searched for only when it is over: a day in steps of ten minutes.
        if ( moved || night != m_night || now >= m_change || now < m_changeFrom ) {
            m_changeFrom = now;
            if ( !Radio::nextChange( now, m_observer, m_change ) ) {
                m_change = 0;
            }
        }
        m_night = night;
        m_longCount = Radio::longWave( now, m_observer, m_long, LongRows );
        m_mediumCount = Radio::mediumWave( now, m_observer, m_medium, Radio::MostMedium );
        m_onAirCount = m_shortWave != nullptr ? Radio::shortWave( now, m_night, *m_shortWave, m_onAir, MostOnAir ) : 0;
    }
    m_screen = 0;
    for ( int i = 0; i < kind; ++i ) {
        m_screen += screensOf( i );
    }
    const int last = screensOf( kind ) - 1;
    m_screen += screen < last ? screen : ( last > 0 ? last : 0 );
    m_screen = m_screen < screens() ? m_screen : 0;
    showScreen();
}

void RadioPart::onDraw( lv_event_t *event )
{
    const RadioPart *self = static_cast<RadioPart *>( lv_event_get_user_data( event ) );
    lv_layer_t *layer = lv_event_get_layer( event );
    const lv_point_t origin = PageDraw::origin( event );
    if ( !self->m_located ) {
        PageDraw::title( layer, origin, Language::text( Language::PartRadio ) );
        PageDraw::text( layer, origin, &jetbrains_mono_26, StackPage::PartWidth / 2, Screen::Height / 2, PageDraw::Middle, PageDraw::Grey, Language::text( Language::NoLocation ) );
        return;
    }
    int screen = 0;
    switch ( self->kindShown( screen ) ) {
    case Fm:
        self->drawFm( layer, origin, screen );
        break;
    case Medium:
        self->drawStations( layer, origin, true, screen );
        break;
    case Long:
        self->drawStations( layer, origin, false, 0 );
        break;
    case OnAir:
        self->drawOnAir( layer, origin, screen );
        break;
    default:
        self->drawBands( layer, origin );
        break;
    }
    PageDraw::place( layer, origin, self->m_place, static_cast<int>( lround( self->m_observer.latitude * 10 ) ),
                     static_cast<int>( lround( self->m_observer.longitude * 10 ) ) );
}

void RadioPart::drawFm( lv_layer_t *layer, const lv_point_t &origin, int screen ) const
{
    PageDraw::title( layer, origin, "FM" );
    if ( m_fm == nullptr || m_fm->count == 0 ) {
        PageDraw::text( layer, origin, &jetbrains_mono_26, StackPage::PartWidth / 2, Screen::Height / 2, PageDraw::Middle, PageDraw::White,
                        Language::text( m_fm == nullptr ? Language::RadioFmWaiting : Language::RadioFmNone ) );
        PageDraw::note( layer, origin, "FMbassy" );
        return;
    }
    char text[40];
    for ( int row = 0; row < s_fmRows && screen * s_fmRows + row < m_fm->count; ++row ) {
        const FmList::Station &station = m_fm->stations[screen * s_fmRows + row];
        const int y = Screen::fit( 125, 98 ) + row * Screen::fit( 34, 31 );
        // Most stand on tenths of a MHz, some on halves of them.
        if ( station.frequency % 10 == 0 ) {
            snprintf( text, sizeof( text ), "%d.%d", station.frequency / 100, station.frequency / 10 % 10 );
        } else {
            snprintf( text, sizeof( text ), "%d.%02d", station.frequency / 100, station.frequency % 100 );
        }
        PageDraw::text( layer, origin, &jetbrains_mono_26, 126, y, PageDraw::Right, PageDraw::Amber, text );
        TableText::fitWithDots( station.name[0] != '\0' ? station.name : "--", 15, text, sizeof( text ) );
        PageDraw::text( layer, origin, &jetbrains_mono_26, 142, y, PageDraw::Left, PageDraw::White, text );
    }
    const time_t taken = static_cast<time_t>( m_fm->takenAt + m_offsetMinutes * 60 );
    tm fields = {};
    gmtime_r( &taken, &fields );
    snprintf( text, sizeof( text ), "FMbassy, %d %s", fields.tm_mday, Language::shortMonth( fields.tm_mon + 1 ) );
    PageDraw::note( layer, origin, text );
}

// The title, whether it is night, and until when.
void RadioPart::drawHead( lv_layer_t *layer, const lv_point_t &origin, Language::Text title, Language::Text state ) const
{
    const int middle = StackPage::PartWidth / 2;
    PageDraw::title( layer, origin, Language::text( title ) );
    PageDraw::text( layer, origin, &jetbrains_mono_26, middle, Screen::fit( 128, 98 ), PageDraw::Middle, PageDraw::Amber, Language::text( state ) );
    if ( m_change != 0 ) {
        const int minute = static_cast<int>( ( ( m_change + 30 ) / 60 + m_offsetMinutes ) % 1440 );
        char clock[8];
        char text[32];
        snprintf( clock, sizeof( clock ), "%02d:%02d", minute / 60, minute % 60 );
        snprintf( text, sizeof( text ), Language::text( Language::RadioUntilFmt ), clock );
        PageDraw::text( layer, origin, &jetbrains_mono_18, middle, Screen::fit( 157, 122 ), PageDraw::Middle, PageDraw::Grey, text );
    }
}

void RadioPart::drawStations( lv_layer_t *layer, const lv_point_t &origin, bool medium, int screen ) const
{
    drawHead( layer, origin, medium ? Language::RadioMediumWave : Language::RadioLongWave, m_night ? Language::RadioLongNight : Language::RadioLongDay );
    PageDraw::note( layer, origin, Language::text( Language::RadioStations ) );
    const Radio::Heard *stations = medium ? m_medium : m_long;
    const int count = medium ? m_mediumCount : m_longCount;
    if ( count == 0 ) {
        PageDraw::text( layer, origin, &jetbrains_mono_26, StackPage::PartWidth / 2, Screen::Height / 2, PageDraw::Middle, PageDraw::White,
                        Language::text( Language::RadioNoneNear ) );
        return;
    }
    const int headY = Screen::fit( 186, 144 );
    PageDraw::text( layer, origin, &jetbrains_mono_16, PageDraw::LeftX, headY, PageDraw::Left, PageDraw::Dim, "kHz" );
    PageDraw::text( layer, origin, &jetbrains_mono_16, PageDraw::RightX, headY, PageDraw::Right, PageDraw::Dim, "km" );
    char text[16];
    for ( int row = 0; row < s_rows && screen * s_rows + row < count; ++row ) {
        const Radio::Heard &heard = stations[screen * s_rows + row];
        const int y = Screen::fit( 214, 170 ) + row * Screen::fit( 30, 27 );
        const uint32_t grey = heard.now ? PageDraw::Grey : s_closed;
        snprintf( text, sizeof( text ), "%d", heard.khz );
        PageDraw::text( layer, origin, &jetbrains_mono_26, 94, y, PageDraw::Right, heard.now ? PageDraw::Green : s_closed, text );
        const char *name = heard.name != nullptr ? heard.name : Language::text( static_cast<Language::Text>( Language::RadioRomania + heard.country ) );
        // The long names in small letters, clear of the language.
        lv_point_t size = {};
        lv_text_get_size( &size, name, &jetbrains_mono_26, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE );
        const bool isLong = size.x > 140;
        PageDraw::text( layer, origin, isLong ? &jetbrains_mono_18 : &jetbrains_mono_26, 106, y, PageDraw::Left, heard.now ? PageDraw::White : s_closed, name );
        if ( heard.language != nullptr ) {
            PageDraw::text( layer, origin, &jetbrains_mono_18, 284, y, PageDraw::Right, grey, Language::radioLanguage( heard.language ) );
        }
        PageDraw::text( layer, origin, &jetbrains_mono_18, 316, y, PageDraw::Right, grey, Language::text( static_cast<Language::Text>( Language::WindN + heard.wind ) ) );
        snprintf( text, sizeof( text ), "%d", heard.km );
        PageDraw::text( layer, origin, &jetbrains_mono_26, PageDraw::RightX, y, PageDraw::Right, grey, text );
    }
}

void RadioPart::drawOnAir( lv_layer_t *layer, const lv_point_t &origin, int screen ) const
{
    const int middle = StackPage::PartWidth / 2;
    PageDraw::title( layer, origin, Language::text( Language::RadioShortWave ) );
    char text[40];
    snprintf( text, sizeof( text ), "EiBi %c%02d", m_shortWave->season % 2 == 0 ? 'A' : 'B', static_cast<int>( m_shortWave->season / 2 % 100 ) );
    PageDraw::note( layer, origin, text );
    if ( m_onAirCount == 0 ) {
        PageDraw::text( layer, origin, &jetbrains_mono_26, middle, Screen::Height / 2, PageDraw::Middle, PageDraw::White, Language::text( Language::RadioNoneOnAir ) );
        return;
    }
    PageDraw::text( layer, origin, &jetbrains_mono_26, middle, Screen::fit( 128, 98 ), PageDraw::Middle, PageDraw::Amber, Language::text( Language::RadioOnAir ) );
    const int headY = Screen::fit( 158, 124 );
    PageDraw::text( layer, origin, &jetbrains_mono_16, PageDraw::LeftX, headY, PageDraw::Left, PageDraw::Dim, "kHz" );
    PageDraw::text( layer, origin, &jetbrains_mono_16, PageDraw::RightX, headY, PageDraw::Right, PageDraw::Dim, Language::text( Language::RadioSpoken ) );
    for ( int row = 0; row < s_rows && screen * s_rows + row < m_onAirCount; ++row ) {
        const ShortList::Row &broadcast = m_shortWave->rows[m_onAir[screen * s_rows + row]];
        const int y = Screen::fit( 186, 150 ) + row * Screen::fit( 33, 30 );
        snprintf( text, sizeof( text ), "%d", broadcast.khz );
        PageDraw::text( layer, origin, &jetbrains_mono_26, 110, y, PageDraw::Right, PageDraw::Green, text );
        // The long names in small letters.
        const char *name = m_shortWave->names[broadcast.name];
        const bool isLong = strlen( name ) > 14;
        TableText::fitWithDots( name, isLong ? 19 : 14, text, sizeof( text ) );
        PageDraw::text( layer, origin, isLong ? &jetbrains_mono_18 : &jetbrains_mono_26, 122, y, PageDraw::Left, PageDraw::White, text );
        PageDraw::text( layer, origin, &jetbrains_mono_18, PageDraw::RightX, y, PageDraw::Right, PageDraw::Grey, Language::radioLanguage( broadcast.language ) );
    }
}

void RadioPart::drawBands( lv_layer_t *layer, const lv_point_t &origin ) const
{
    drawHead( layer, origin, Language::RadioShortWave, m_night ? Language::RadioShortNight : Language::RadioShortDay );
    PageDraw::note( layer, origin, Language::text( Language::RadioComputed ) );
    const int headY = Screen::fit( 186, 144 );
    PageDraw::text( layer, origin, &jetbrains_mono_16, PageDraw::LeftX, headY, PageDraw::Left, PageDraw::Dim, Language::text( Language::RadioBand ) );
    PageDraw::text( layer, origin, &jetbrains_mono_16, PageDraw::RightX, headY, PageDraw::Right, PageDraw::Dim, "kHz" );
    char text[32];
    for ( int i = 0; i < Radio::BandCount; ++i ) {
        const Radio::Band &band = Radio::band( i );
        const bool open = band.night == m_night;
        const int y = Screen::fit( 214, 170 ) + i * Screen::fit( 32, 27 );
        snprintf( text, sizeof( text ), "%d m", band.metres );
        PageDraw::text( layer, origin, &jetbrains_mono_26, PageDraw::LeftX, y, PageDraw::Left, open ? PageDraw::Green : s_closed, text );
        snprintf( text, sizeof( text ), "%d-%d", band.from, band.to );
        PageDraw::text( layer, origin, &jetbrains_mono_26, PageDraw::RightX, y, PageDraw::Right, open ? PageDraw::White : s_closed, text );
    }
}
