#include "MonthCalendars.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "Dates.h"
#include "Fonts.h"
#include "Language.h"
#include "Panel.h"
#include "Screen.h"
#include "SkyPages.h"
#include "StackPage.h"
#include "Styles.h"

static const lv_color_t s_grey = LV_COLOR_MAKE( 0xA0, 0xA0, 0xA0 );
static const lv_color_t s_amber = LV_COLOR_MAKE( 0xFF, 0xB0, 0x40 );
static const lv_color_t s_holyGreen = LV_COLOR_MAKE( 0x50, 0xD0, 0x70 );
static const int s_titleY = Screen::fit( 34, 28 );
// The months: the weekdays' row, the first week's row and the weeks' distance.
static const int s_weekdaysY = Screen::fit( 84, 64 );
static const int s_weeksY = Screen::fit( 128, 102 );
static const int s_weekStep = Screen::fit( 46, 36 );

static lv_obj_t *label( lv_obj_t *parent, lv_color_t colour, int x, int y, const char *text )
{
    lv_obj_t *object = lv_label_create( parent );
    Styles::text( object, &jetbrains_mono_26, colour );
    lv_label_set_text( object, text );
    lv_obj_align( object, LV_ALIGN_TOP_MID, x, y );
    lv_obj_set_clickable( object, false );
    return object;
}

// Sets the text only when it changed, so that LVGL redraws nothing else.
static void setText( lv_obj_t *object, const char *text )
{
    if ( strcmp( lv_label_get_text( object ), text ) != 0 ) {
        lv_label_set_text( object, text );
    }
}

void MonthCalendars::build( lv_obj_t *gregorianPart, lv_obj_t *hijriPart )
{
    buildCalendar( m_gregorian, gregorianPart );
    buildCalendar( m_hijri, hijriPart );
    lv_label_set_text( m_hijri.title, "..." );
    // Two lines below the Hijri month, where the Gregorian calendar has one.
    m_holyLine = label( hijriPart, lv_color_white(), 0, Screen::fit( 396, 316 ), "" );
    lv_obj_align( m_hijri.footer, LV_ALIGN_TOP_MID, 0, Screen::fit( 426, 348 ) );
    m_built = true;

    // Built again: the calendars start from the anchor day's month (the Hijri one is asked for
    // again when seen).
    memset( m_gregorianShown, 0, sizeof( m_gregorianShown ) );
    m_gregorianStep = 0;
    m_hijriStep = 0;
    m_hijriAnchor = -1;
    show();
}

void MonthCalendars::forget()
{
    m_built = false;
}

void MonthCalendars::setScene( bool scene )
{
    m_scene = scene;
}

void MonthCalendars::update( int today )
{
    if ( today != m_today ) {
        // Midnight: the evening is over, before Display tells it again (setHijriEvening).
        m_hijriEvening = false;
    }
    m_today = today;
    show();
}

void MonthCalendars::show()
{
    if ( !m_built || m_today == 0 ) {
        return;
    }
    // A calendar left alone returns to the month of the chosen day, else of today.
    if ( m_gregorianStep != 0 && !lv_obj_is_visible( m_gregorian.part ) ) {
        m_gregorianStep = 0;
    }
    showGregorian();
    if ( m_hijriStep != 0 && !lv_obj_is_visible( m_hijri.part ) ) {
        m_hijriStep = 0;
        m_hijriAnchor = -1;
    }
    // The month is computed when the calendar is seen (the screenshots need it at once).
    const int hijriAnchor = m_chosenDay >= 0 ? m_chosenDay : hijriToday();
    if ( ( m_scene || lv_obj_is_visible( m_hijri.part ) ) && m_hijriAnchor != hijriAnchor && !m_hijriWanted ) {
        m_hijriRequest = { hijriAnchor, 0, 0 };
        m_hijriWanted = true;
    }
}

void MonthCalendars::buildCalendar( Calendar &calendar, lv_obj_t *part )
{
    calendar.part = part;
    calendar.title = label( part, lv_color_white(), 0, s_titleY, "" );
    calendar.grid = lv_obj_create( part );
    lv_obj_remove_style_all( calendar.grid );
    lv_obj_set_size( calendar.grid, StackPage::PartWidth, Panel::HEIGHT );
    lv_obj_set_scrollable( calendar.grid, false );
    lv_obj_set_user_data( calendar.grid, &calendar );
    lv_obj_add_event_cb( calendar.grid, onDrawCalendar, LV_EVENT_DRAW_MAIN, this );
    // Taps choose a day; swipes still reach the tile (the month and part steps).
    lv_obj_add_event_cb( calendar.grid, onCalendarTouch, LV_EVENT_PRESSED, this );
    lv_obj_add_event_cb( calendar.grid, onCalendarTouch, LV_EVENT_CLICKED, this );
    // At the bottom, where the page marks show while the pages are swiped: here a sideways swipe
    // moves the month. The turned picture has room for them only beside the month's name.
    const int arrowX = Screen::fit( 70, 176 );
    const int arrowY = Screen::fit( 458, s_titleY );
    label( part, s_grey, -arrowX, arrowY, "<" );
    label( part, s_grey, arrowX, arrowY, ">" );
    calendar.footer = label( part, s_grey, 0, Screen::fit( 410, 338 ), "" );
}

void MonthCalendars::onDrawCalendar( lv_event_t *event )
{
    lv_obj_t *grid = static_cast<lv_obj_t *>( lv_event_get_current_target( event ) );
    const Calendar &calendar = *static_cast<const Calendar *>( lv_obj_get_user_data( grid ) );
    lv_layer_t *layer = lv_event_get_layer( event );
    lv_area_t coords = {};
    lv_obj_get_coords( grid, &coords );
    // The day numbers as constant strings: LVGL draws later and keeps only the pointer.
    static const char *s_numbers[31] = { "1",  "2",  "3",  "4",  "5",  "6",  "7",  "8",  "9",  "10", "11",
                                         "12", "13", "14", "15", "16", "17", "18", "19", "20", "21", "22",
                                         "23", "24", "25", "26", "27", "28", "29", "30", "31" };
    lv_draw_label_dsc_t text;
    lv_draw_label_dsc_init( &text );
    text.font = &jetbrains_mono_26;
    text.align = LV_TEXT_ALIGN_CENTER;
    for ( int column = 0; column < 7; ++column ) {
        const int x = coords.x1 + 61 + column * 48;
        const lv_area_t area = { x - 24, coords.y1 + s_weekdaysY, x + 24, coords.y1 + s_weekdaysY + 30 };
        text.color = column < 5 ? s_grey : s_amber;
        text.text = Language::dayInitials( column );
        lv_draw_label( layer, &text, &area );
    }
    for ( int day = 1; day <= calendar.length && day <= 31; ++day ) {
        const int cell = calendar.firstWeekday + day - 1;
        const int column = cell % 7;
        const int x = coords.x1 + 61 + column * 48;
        const int y = coords.y1 + s_weeksY + cell / 7 * s_weekStep;
        lv_draw_rect_dsc_t ring;
        lv_draw_rect_dsc_init( &ring );
        ring.radius = LV_RADIUS_CIRCLE;
        ring.bg_opa = LV_OPA_TRANSP;
        ring.border_width = 2;
        if ( day == calendar.today ) {
            ring.border_color = lv_color_white();
            const lv_area_t box = { x - 22, y - 7, x + 21, y + 36 };
            lv_draw_rect( layer, &ring, &box );
        }
        if ( day == calendar.chosen ) {
            // Around today's ring when both fall on the same day.
            const int grow = day == calendar.today ? 3 : 0;
            ring.border_color = s_amber;
            ring.border_width = 3;
            const lv_area_t box = { x - 22 - grow, y - 7 - grow, x + 21 + grow, y + 36 + grow };
            lv_draw_rect( layer, &ring, &box );
        }
        if ( ( calendar.marks >> ( day - 1 ) ) & 1 ) {
            // A religious day: a dot below the number, inside today's or the chosen day's ring.
            lv_draw_rect_dsc_t dot;
            lv_draw_rect_dsc_init( &dot );
            dot.radius = LV_RADIUS_CIRCLE;
            dot.bg_color = s_holyGreen;
            const lv_area_t box = { x - 2, y + 29, x + 2, y + 33 };
            lv_draw_rect( layer, &dot, &box );
        }
        const lv_area_t area = { x - 24, y, x + 24, y + 30 };
        text.color = column < 5 ? lv_color_white() : s_amber;
        text.text = s_numbers[day - 1];
        lv_draw_label( layer, &text, &area );
    }
}

void MonthCalendars::fillCalendar( Calendar &calendar, int firstWeekday, int length, int today, int chosen )
{
    calendar.firstWeekday = firstWeekday;
    calendar.length = length;
    calendar.today = today;
    calendar.chosen = chosen;
    lv_obj_invalidate( calendar.grid );
}

int MonthCalendars::dayAt( const Calendar &calendar, const lv_point_t &point )
{
    lv_area_t coords = {};
    lv_obj_get_coords( calendar.grid, &coords );
    // The cells of onDrawCalendar: 48 px columns centred from x 61, the rows from 7 px over the numbers.
    const int dx = point.x - coords.x1 - 61 + 24;
    const int dy = point.y - coords.y1 - s_weeksY + 7;
    if ( dx < 0 || dy < 0 || dx >= 7 * 48 ) {
        return 0;
    }
    const int day = dy / s_weekStep * 7 + dx / 48 - calendar.firstWeekday + 1;
    return day >= 1 && day <= calendar.length ? day : 0;
}

void MonthCalendars::onCalendarTouch( lv_event_t *event )
{
    MonthCalendars *self = static_cast<MonthCalendars *>( lv_event_get_user_data( event ) );
    lv_obj_t *grid = static_cast<lv_obj_t *>( lv_event_get_current_target( event ) );
    const Calendar &calendar = *static_cast<const Calendar *>( lv_obj_get_user_data( grid ) );
    lv_point_t point = {};
    lv_indev_get_point( lv_indev_active(), &point );
    if ( lv_event_get_code( event ) == LV_EVENT_PRESSED ) {
        self->m_pressPoint = point;
        return;
    }
    // A finger that moved was a swipe (the month step), not a tap.
    const int moved = abs( point.x - self->m_pressPoint.x ) + abs( point.y - self->m_pressPoint.y );
    const int day = moved <= 30 ? dayAt( calendar, self->m_pressPoint ) : 0;
    if ( day == 0 || calendar.length == 0 ) {
        return;
    }
    if ( &calendar == &self->m_gregorian ) {
        self->choose( Dates::dayNumber( self->m_gregorianShown[0], self->m_gregorianShown[1], day ) );
    } else if ( !self->m_hijriWanted ) {
        self->choose( self->m_hijriMonth.firstDay + day - 1 );
    }
}

void MonthCalendars::choose( int day )
{
    m_chosenDay = day;
    m_gregorianStep = 0;
    showGregorian();
    m_hijriStep = 0;
    if ( day >= m_hijriMonth.firstDay && day < m_hijriMonth.firstDay + m_hijriMonth.length ) {
        // Already in the Hijri month shown: only the marks change.
        m_hijriAnchor = day;
        showHijriMarks();
    } else if ( !m_hijriWanted ) {
        m_hijriRequest = { day, 0, 0 };
        m_hijriWanted = true;
        lv_label_set_text( m_hijri.title, "..." );
    } else {
        // update() asks for it once the month being computed has come.
        m_hijriAnchor = -1;
    }
}

int MonthCalendars::anchorDay() const
{
    return m_chosenDay >= 0 ? m_chosenDay : m_today;
}

int MonthCalendars::hijriToday() const
{
    return m_hijriEvening ? m_today + 1 : m_today;
}

void MonthCalendars::showGregorian()
{
    int year = 0;
    int month = 0;
    int anchor = 0;
    Dates::civil( anchorDay(), year, month, anchor );
    month += m_gregorianStep;
    while ( month > 12 ) {
        month -= 12;
        ++year;
    }
    while ( month < 1 ) {
        month += 12;
        --year;
    }
    const int first = Dates::dayNumber( year, month, 1 );
    const int length = Dates::daysInMonth( year, month );
    const int today = m_today >= first && m_today < first + length ? m_today - first + 1 : 0;
    const int chosen = m_chosenDay >= first && m_chosenDay < first + length ? m_chosenDay - first + 1 : 0;
    const int shown[4] = { year, month, today, chosen };
    if ( memcmp( shown, m_gregorianShown, sizeof( shown ) ) == 0 ) {
        return;
    }
    memcpy( m_gregorianShown, shown, sizeof( shown ) );
    lv_label_set_text_fmt( m_gregorian.title, "%s %d", Language::monthName( month ), year );
    fillCalendar( m_gregorian, Dates::weekday( first ), length, today, chosen );
    // The week and the day of the year of the chosen day, else of today.
    lv_label_set_text_fmt( m_gregorian.footer, Language::text( Language::WeekDay ), Dates::isoWeek( anchorDay() ),
                           Dates::dayOfYear( anchorDay() ) );
}

void MonthCalendars::showHijriMarks()
{
    const Hijri::Month &month = m_hijriMonth;
    const int today = hijriToday();
    const bool holdsToday = today >= month.firstDay && today < month.firstDay + month.length;
    const bool holdsChosen = m_chosenDay >= month.firstDay && m_chosenDay < month.firstDay + month.length;
    m_hijri.marks = HolyDays::marks( month );
    fillCalendar( m_hijri, Dates::weekday( month.firstDay ), month.length, holdsToday ? today - month.firstDay + 1 : 0,
                  holdsChosen ? m_chosenDay - month.firstDay + 1 : 0 );
}

void MonthCalendars::showHolyDays()
{
    const HolyDays::Next &next = m_holyNext;
    char text[64] = "";
    if ( next.day != HolyDays::None ) {
        const char *name = Language::text( static_cast<Language::Text>( Language::HolyRegaip + next.day - HolyDays::Regaip ) );
        if ( next.daysLeft == 0 ) {
            snprintf( text, sizeof( text ), Language::text( Language::HolyToday ), name );
        } else {
            snprintf( text, sizeof( text ), Language::text( Language::HolyInDays ), name, next.daysLeft );
        }
    }
    setText( m_holyLine, text );
    lv_obj_set_style_text_color( m_holyLine, next.daysLeft == 0 ? s_holyGreen : lv_color_white(), 0 );
    if ( next.ramadanDay > 0 ) {
        snprintf( text, sizeof( text ), Language::text( Language::RamadanDay ), next.ramadanDay );
    } else if ( next.ramadanIn > 0 && next.day != HolyDays::RamadanStart ) {
        snprintf( text, sizeof( text ), Language::text( Language::RamadanInDays ), next.ramadanIn );
    } else {
        snprintf( text, sizeof( text ), "%s",
                  Language::text( m_hijriMethod == Hijri::Diyanet ? Language::DiyanetMethod : Language::LocalCrescent ) );
    }
    setText( m_hijri.footer, text );
}

bool MonthCalendars::takeHijriRequest( HijriRequest &request )
{
    if ( !m_hijriWanted ) {
        return false;
    }
    request = m_hijriRequest;
    return true;
}

void MonthCalendars::setHijriEvening( bool evening )
{
    m_hijriEvening = evening;
}

void MonthCalendars::showHijriMonth( const Hijri::Month &month, int today, int method, const HolyDays::Next &next )
{
    m_hijriWanted = false;
    m_hijriMonth = month;
    m_hijriMethod = method;
    m_holyNext = next;
    if ( m_hijriRequest.step == 0 ) {
        m_hijriAnchor = m_hijriRequest.fromDay;
    }
    m_today = today;
    if ( !m_built ) {
        return;
    }
    lv_label_set_text_fmt( m_hijri.title, "%s %d", SkyPages::hijriMonthName( month.month ), month.year );
    showHijriMarks();
    showHolyDays();
}

void MonthCalendars::stepGregorian( int step )
{
    m_gregorianStep += step;
    showGregorian();
}

void MonthCalendars::stepHijri( int step )
{
    // One Hijri month at a time: a swipe while the main task computes one is dropped.
    if ( m_hijriWanted || m_hijriAnchor < 0 ) {
        return;
    }
    m_hijriStep += step;
    m_hijriRequest = { m_hijriMonth.firstDay, m_hijriMonth.length, step };
    m_hijriWanted = true;
    lv_label_set_text( m_hijri.title, "..." );
}

bool MonthCalendars::press( const char *name )
{
    if ( !m_built ) {
        return false;
    }
    if ( ( name[0] == 'g' || name[0] == 'h' ) && name[1] == 'd' ) {
        const int day = atoi( name + 2 );
        if ( name[0] == 'g' && day >= 1 && day <= m_gregorian.length ) {
            choose( Dates::dayNumber( m_gregorianShown[0], m_gregorianShown[1], day ) );
            return true;
        }
        if ( name[0] == 'h' && !m_hijriWanted && day >= 1 && day <= m_hijriMonth.length ) {
            choose( m_hijriMonth.firstDay + day - 1 );
            return true;
        }
        return false;
    }
    static const char *s_steps[4] = { "g<", "g>", "h<", "h>" };
    for ( int i = 0; i < 4; ++i ) {
        if ( strcmp( name, s_steps[i] ) == 0 ) {
            if ( i < 2 ) {
                stepGregorian( i == 0 ? -1 : 1 );
            } else {
                stepHijri( i == 2 ? -1 : 1 );
            }
            return true;
        }
    }
    return false;
}
