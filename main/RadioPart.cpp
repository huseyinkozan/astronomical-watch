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
static const uint32_t s_closed = 0x6E6E6E;

void RadioPart::build( StackPage &stack, int part )
{
    m_stack = &stack;
    m_part = part;
    m_drawing = PageDraw::drawing( stack.part( part ), 0, onDraw, this );
    m_tile = lv_obj_get_parent( stack.part( part ) );
    lv_obj_add_event_cb( m_tile, onGesture, LV_EVENT_GESTURE, this );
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

int RadioPart::fmScreens() const
{
    if ( !m_fmOn ) {
        return 0;
    }
    return m_fm != nullptr && m_fm->count > 0 ? ( m_fm->count + s_fmRows - 1 ) / s_fmRows : 1;
}

int RadioPart::screens() const
{
    return fmScreens() + 2;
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
    lv_obj_invalidate( self->m_drawing );
}

void RadioPart::show( int64_t now, int utcOffsetMinutes, bool fmOn, const FmList *fm, const Astronomy::Observer *observer )
{
    const bool moved = ( observer != nullptr ) != m_located ||
                       ( observer != nullptr && ( observer->latitude != m_observer.latitude || observer->longitude != m_observer.longitude ) );
    const bool changed = moved || now / 60 != m_now / 60 || utcOffsetMinutes != m_offsetMinutes || fmOn != m_fmOn || fm != m_fm;
    m_offsetMinutes = utcOffsetMinutes;
    m_fmOn = fmOn;
    m_fm = fm;
    m_located = observer != nullptr;
    m_observer = m_located ? *observer : Astronomy::Observer{};
    m_screen = m_screen < screens() ? m_screen : 0;
    if ( m_drawing == nullptr || !changed ) {
        // As a new page: everything is computed at its first second.
        m_now = m_drawing == nullptr ? 0 : now;
        return;
    }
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
    }
    lv_obj_invalidate( m_drawing );
}

void RadioPart::onDraw( lv_event_t *event )
{
    const RadioPart *self = static_cast<RadioPart *>( lv_event_get_user_data( event ) );
    lv_layer_t *layer = lv_event_get_layer( event );
    const lv_point_t origin = PageDraw::origin( event );
    const int middle = StackPage::PartWidth / 2;
    if ( !self->m_located ) {
        PageDraw::title( layer, origin, Language::text( Language::PartRadio ) );
        PageDraw::text( layer, origin, &jetbrains_mono_26, middle, Screen::Height / 2, PageDraw::Middle, PageDraw::Grey, Language::text( Language::NoLocation ) );
        return;
    }
    const int fm = self->fmScreens();
    if ( self->m_screen < fm ) {
        self->drawFm( layer, origin, self->m_screen );
    } else {
        self->drawWaves( layer, origin, self->m_screen == fm );
    }
    char text[32];
    snprintf( text, sizeof( text ), "%d / %d", self->m_screen + 1, self->screens() );
    PageDraw::sideways( layer, origin );
    PageDraw::text( layer, origin, &jetbrains_mono_18, middle, PageDraw::SidewaysY, PageDraw::Middle, PageDraw::Grey, text );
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

void RadioPart::drawWaves( lv_layer_t *layer, const lv_point_t &origin, bool longWave ) const
{
    const int middle = StackPage::PartWidth / 2;
    PageDraw::title( layer, origin, Language::text( longWave ? Language::RadioLongWave : Language::RadioShortWave ) );
    PageDraw::text( layer, origin, &jetbrains_mono_26, middle, Screen::fit( 128, 98 ), PageDraw::Middle, PageDraw::Amber,
                    Language::text( longWave ? ( m_night ? Language::RadioLongNight : Language::RadioLongDay )
                                             : ( m_night ? Language::RadioShortNight : Language::RadioShortDay ) ) );
    char text[32];
    if ( m_change != 0 ) {
        const int minute = static_cast<int>( ( ( m_change + 30 ) / 60 + m_offsetMinutes ) % 1440 );
        char clock[8];
        snprintf( clock, sizeof( clock ), "%02d:%02d", minute / 60, minute % 60 );
        snprintf( text, sizeof( text ), Language::text( Language::RadioUntilFmt ), clock );
        PageDraw::text( layer, origin, &jetbrains_mono_18, middle, Screen::fit( 157, 122 ), PageDraw::Middle, PageDraw::Grey, text );
    }
    const int headY = Screen::fit( 186, 144 );
    PageDraw::text( layer, origin, &jetbrains_mono_16, PageDraw::LeftX, headY, PageDraw::Left, PageDraw::Dim, longWave ? "kHz" : Language::text( Language::RadioBand ) );
    PageDraw::text( layer, origin, &jetbrains_mono_16, PageDraw::RightX, headY, PageDraw::Right, PageDraw::Dim, longWave ? "km" : "kHz" );
    PageDraw::note( layer, origin, Language::text( longWave ? Language::RadioStations : Language::RadioComputed ) );
    if ( longWave && m_longCount == 0 ) {
        PageDraw::text( layer, origin, &jetbrains_mono_26, middle, Screen::Height / 2, PageDraw::Middle, PageDraw::White, Language::text( Language::RadioNoneNear ) );
        return;
    }
    const int rows = longWave ? m_longCount : Radio::BandCount;
    for ( int i = 0; i < rows; ++i ) {
        const int y = Screen::fit( 214, 170 ) + i * Screen::fit( 32, 27 );
        const bool open = longWave ? m_long[i].now : Radio::band( i ).night == m_night;
        const uint32_t name = open ? PageDraw::Green : s_closed;
        const uint32_t value = open ? PageDraw::White : s_closed;
        if ( longWave ) {
            const Radio::Heard &heard = m_long[i];
            snprintf( text, sizeof( text ), "%d", heard.khz );
            PageDraw::text( layer, origin, &jetbrains_mono_26, PageDraw::LeftX, y, PageDraw::Left, name, text );
            PageDraw::text( layer, origin, &jetbrains_mono_26, 94, y, PageDraw::Left, value, Language::text( static_cast<Language::Text>( Language::RadioRomania + heard.country ) ) );
            PageDraw::text( layer, origin, &jetbrains_mono_26, 290, y, PageDraw::Right, open ? PageDraw::Grey : s_closed,
                            Language::text( static_cast<Language::Text>( Language::WindN + heard.wind ) ) );
            snprintf( text, sizeof( text ), "%d", heard.km );
            PageDraw::text( layer, origin, &jetbrains_mono_26, PageDraw::RightX, y, PageDraw::Right, open ? PageDraw::Grey : s_closed, text );
        } else {
            const Radio::Band &band = Radio::band( i );
            snprintf( text, sizeof( text ), "%d m", band.metres );
            PageDraw::text( layer, origin, &jetbrains_mono_26, PageDraw::LeftX, y, PageDraw::Left, name, text );
            snprintf( text, sizeof( text ), "%d-%d", band.from, band.to );
            PageDraw::text( layer, origin, &jetbrains_mono_26, PageDraw::RightX, y, PageDraw::Right, value, text );
        }
    }
}
