#include "CalendarPages.h"

#include "Dates.h"
#include "Fonts.h"
#include "Language.h"
#include "Screen.h"

#include <cmath>
#include <cstdarg>
#include <cstdio>

static const uint32_t s_amber = 0xFFB040;
static const uint32_t s_green = 0x48D26E;  // the Hijri calendar's colour
static const uint32_t s_red = 0xE67878;    // the old Turkic year, while it differs from the new one

static void setText( TablePart &table, int row, int cell, const char *format, ... )
{
    char text[TableText::CellSize * 2];
    va_list arguments;
    va_start( arguments, format );
    vsnprintf( text, sizeof( text ), format, arguments );
    va_end( arguments );
    table.text().set( row, cell, text );
}

static void setRowColour( TablePart &table, int row, bool amber )
{
    table.text().setColours( row, amber ? s_amber : TableText::Grey, amber ? s_amber : TableText::White );
}

static void buildTable( TablePart &table, lv_obj_t *part, Language::Text title, int rows )
{
    // The name's and the value's boxes share the whole width: their lengths differ from row to row,
    // and together they fit (23 letters).
    TablePart::Layout layout = { Language::text( title ), rows, {}, -1, TablePart::Pitch, TablePart::Pitch, 20, 370, 20, 185, 0,
                                 TablePart::MaxHeight };
    for ( int i = 0; i < rows; ++i ) {
        layout.kinds[i] = TablePart::OneValue;
    }
    table.build( part, layout );
}

void CalendarPages::build( lv_obj_t *tile )
{
    m_tile = tile;
    m_stack.build( tile, PartCount, Language::text( Language::CalendarPageName ) );
    // After StackPage's handler: it takes the vertical swipes, this one the sideways ones.
    lv_obj_add_event_cb( tile, onGesture, LV_EVENT_GESTURE, this );
    m_months.build( m_stack.part( GregorianPart ), m_stack.part( HijriPart ) );
    static const Language::Text calendars[Rows] = { Language::CalendarHijri,  Language::CalendarRumi,   Language::CalendarIran,
                                                    Language::CalendarHebrew, Language::CalendarChinese, Language::CalendarIndian,
                                                    Language::CalendarEthiopian, Language::JulianDayRow };
    static const Language::Text hours[Rows] = { Language::Ezani,         Language::HoursItalian,    Language::HoursBabylonian,
                                                Language::HoursSeasonal, Language::HoursJapanese,   Language::HoursDouble,
                                                Language::CalendarEthiopian, Language::HoursDecimal };
    for ( int i = 0; i < Rows; ++i ) {
        m_today.text().set( i, 0, Language::text( calendars[i] ) );
        m_oldHours.text().set( i, 0, Language::text( hours[i] ) );
    }
    m_today.text().setColours( 0, TableText::Grey, s_green );
    buildTable( m_today, m_stack.part( TodayPart ), Language::PartToday, Rows );
    buildTable( m_planetHours, m_stack.part( PlanetHoursPart ), Language::PartPlanetHours, Rows );
    buildTable( m_oldHours, m_stack.part( OldHoursPart ), Language::PartOldHours, Rows );
    buildTable( m_folk, m_stack.part( FolkPart ), Language::PartFolk, Rows );
    m_animals = lv_obj_create( m_stack.part( AnimalsPart ) );
    if ( m_animals != nullptr ) {
        lv_obj_remove_style_all( m_animals );
        lv_obj_set_size( m_animals, LV_PCT( 100 ), LV_PCT( 100 ) );
        lv_obj_set_clickable( m_animals, false );
        lv_obj_set_scrollable( m_animals, false );
        lv_obj_add_event_cb( m_animals, onDrawAnimals, LV_EVENT_DRAW_MAIN, this );
    }
    m_built = true;
}

void CalendarPages::forget()
{
    if ( m_tile != nullptr ) {
        lv_obj_remove_event_cb_with_user_data( m_tile, onGesture, this );
        m_tile = nullptr;
    }
    m_months.forget();
    m_stack.forget();
    m_today.forget();
    m_planetHours.forget();
    m_oldHours.forget();
    m_folk.forget();
    m_animals = nullptr;
    m_built = false;
}

StackPage &CalendarPages::stack()
{
    return m_stack;
}

MonthCalendars &CalendarPages::months()
{
    return m_months;
}

bool CalendarPages::swipesSideways() const
{
    return m_stack.current() == GregorianPart || m_stack.current() == HijriPart;
}

void CalendarPages::onGesture( lv_event_t *event )
{
    CalendarPages *self = static_cast<CalendarPages *>( lv_event_get_user_data( event ) );
    const lv_dir_t direction = lv_indev_get_gesture_dir( lv_indev_active() );
    if ( direction != LV_DIR_LEFT && direction != LV_DIR_RIGHT ) {
        return;
    }
    // A swipe to the left brings the next month, as a page would come in from the right.
    const int step = direction == LV_DIR_LEFT ? 1 : -1;
    if ( self->m_stack.current() == GregorianPart ) {
        self->m_months.stepGregorian( step );
    } else if ( self->m_stack.current() == HijriPart ) {
        self->m_months.stepHijri( step );
    }
    self->showMonths();
}

// The months have no end: the marks are the year's twelve.
void CalendarPages::showMonths()
{
    m_stack.setScreens( GregorianPart, 12, m_months.gregorianMonth() - 1 );
    m_stack.setScreens( HijriPart, 12, m_months.hijriMonth() - 1 );
}

void CalendarPages::show( const Moment &moment )
{
    if ( !m_built ) {
        return;
    }
    showMonths();
    const int64_t local = moment.now + static_cast<int64_t>( moment.utcOffsetMinutes ) * 60;
    const int day = Dates::dayOf( local );
    const int second = static_cast<int>( local - static_cast<int64_t>( day ) * 86400 );
    TimeFaces::Input time = {};
    time.timeValid = true;
    time.hour = second / 3600;
    time.minute = second / 60 % 60;
    time.second = second % 60;
    if ( moment.located ) {
        // Only the Sun's hours are taken from it, which need no place.
        TimeFaces::setSky( time, moment.corners, 0, 0, 0, moment.now );
    }
    showToday( moment, time, day );
    showAnimals( day, second / 60 );
    showPlanetHours( moment );
    showOldHours( moment, time );
    showFolk( day );
}

static void setDate( TablePart &table, int row, Language::MonthNames names, const Calendars::Date &date )
{
    char text[TableText::CellSize];
    Language::calendarDate( text, sizeof( text ), table.text().text( row, 0 ), names, date.day, date.month, date.year );
    table.text().set( row, 1, text );
}

void CalendarPages::showToday( const Moment &moment, const TimeFaces::Input &time, int day )
{
    if ( moment.hijri.day > 0 ) {
        setDate( m_today, 0, Language::HijriMonths, { moment.hijri.year, moment.hijri.month, moment.hijri.day, false } );
    } else {
        m_today.text().set( 0, 1, "--" );
    }
    const Calendars::Date rumi = Calendars::rumi( day );
    setText( m_today, 1, 1, "%d %s %d", rumi.day, Language::monthName( rumi.month ), rumi.year );
    setDate( m_today, 2, Language::PersianMonths, Calendars::persian( day ) );
    // The Hebrew day begins at sunset; at midnight where the Sun or the place is not known.
    const float hour = time.hour + time.minute / 60.0f + time.second / 3600.0f;
    const bool evening = time.sunKnown && !time.sunUp && hour >= 12 && hour >= time.sunset;
    const Calendars::Date hebrew = Calendars::hebrew( evening ? day + 1 : day );
    if ( hebrew.month == 6 && hebrew.leap ) {
        setText( m_today, 3, 1, "%d Adar I %d", hebrew.day, hebrew.year );
    } else {
        setDate( m_today, 3, Language::HebrewMonths, hebrew );
    }
    Calendars::Date chinese = {};
    if ( Calendars::chinese( day, chinese ) ) {
        setText( m_today, 4, 1, Language::text( chinese.leap ? Language::ChineseLeapFmt : Language::ChineseDateFmt ), chinese.month,
                 chinese.day );
    } else {
        m_today.text().set( 4, 1, "--" );
    }
    setDate( m_today, 5, Language::IndianMonths, Calendars::indian( day ) );
    setDate( m_today, 6, Language::EthiopianMonths, Calendars::ethiopian( day ) );
    setText( m_today, 7, 1, "%d", Calendars::julianDay( moment.now ) );
    m_today.refresh();
}

void CalendarPages::showAnimals( int day, int minuteOfDay )
{
    Calendars::Date chinese = {};
    const bool known = Calendars::chinese( day, chinese );
    const int oldTurkic = Calendars::oldTurkicAnimal( day );
    const int newTurkic = Calendars::newTurkicAnimal( day );
    const int chineseAnimal = known ? Calendars::yearAnimal( chinese.year ) : -1;
    const int element = known ? Calendars::yearElement( chinese.year ) : 0;
    const int hour = Calendars::doubleHour( minuteOfDay );
    if ( m_animalValues[0][0] != '\0' && oldTurkic == m_oldTurkic && newTurkic == m_newTurkic && chineseAnimal == m_chinese &&
         element == m_element && hour == m_hour ) {
        return;
    }
    m_oldTurkic = oldTurkic;
    m_newTurkic = newTurkic;
    m_chinese = chineseAnimal;
    m_element = element;
    m_hour = hour;
    snprintf( m_animalValues[0], sizeof( m_animalValues[0] ), "%s", Language::yearAnimal( oldTurkic ) );
    snprintf( m_animalValues[1], sizeof( m_animalValues[1] ), "%s", Language::yearAnimal( newTurkic ) );
    if ( known ) {
        Language::elementAnimal( m_animalValues[2], sizeof( m_animalValues[2] ), element, chineseAnimal );
    } else {
        snprintf( m_animalValues[2], sizeof( m_animalValues[2] ), "--" );
    }
    snprintf( m_animalValues[3], sizeof( m_animalValues[3] ), "%s", Language::yearAnimal( hour ) );
    if ( m_animals != nullptr ) {
        lv_obj_invalidate( m_animals );
    }
}

static void drawText( lv_layer_t *layer, int x, int y, int width, const char *text, uint32_t colour, lv_text_align_t align )
{
    lv_draw_label_dsc_t label;
    lv_draw_label_dsc_init( &label );
    label.font = &jetbrains_mono_18;
    label.color = lv_color_hex( colour );
    label.align = align;
    label.flag = LV_TEXT_FLAG_EXPAND;
    label.text = text;
    const int top = y - jetbrains_mono_18.line_height / 2;
    const lv_area_t box = { x, top, x + width - 1, top + jetbrains_mono_18.line_height - 1 };
    lv_draw_label( layer, &label, &box );
}

void CalendarPages::onDrawAnimals( lv_event_t *event )
{
    const CalendarPages *self = static_cast<CalendarPages *>( lv_event_get_user_data( event ) );
    lv_layer_t *layer = lv_event_get_layer( event );
    lv_area_t area;
    lv_obj_get_coords( self->m_animals, &area );
    const int left = area.x1;
    // The part starts under the page's name; the places are the screen's.
    const int top = area.y1 - StackPage::HeaderPad;
    const int centreY = top + Screen::fit( 264, 226 );
    drawText( layer, left, top + Screen::fit( 72, 52 ), StackPage::PartWidth, Language::text( Language::PartAnimals ), TableText::Grey, LV_TEXT_ALIGN_CENTER );
    if ( self->m_animalValues[0][0] == '\0' ) {
        return;
    }
    const uint32_t oldColour = self->m_oldTurkic == self->m_newTurkic ? s_amber : s_red;
    // The Rat on top, clockwise, clear of the back button's arrow; the two Turkic years framed, the hour white.
    for ( int i = 0; i < 12; ++i ) {
        const float angle = static_cast<float>( i * 30 - 90 ) * static_cast<float>( M_PI ) / 180;
        const int x = left + 205 + static_cast<int>( std::lround( Screen::fit( 148, 158 ) * std::cos( angle ) ) );
        const int y = centreY + static_cast<int>( std::lround( Screen::fit( 155, 138 ) * std::sin( angle ) ) );
        const char *name = Language::yearAnimal( i );
        uint32_t colour = i == self->m_hour ? TableText::White : TableText::Grey;
        if ( i == self->m_oldTurkic || i == self->m_newTurkic ) {
            colour = i == self->m_newTurkic ? s_amber : oldColour;
            lv_point_t size = {};
            lv_text_get_size( &size, name, &jetbrains_mono_18, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_EXPAND );
            lv_draw_rect_dsc_t frame;
            lv_draw_rect_dsc_init( &frame );
            frame.bg_opa = LV_OPA_TRANSP;
            frame.border_color = lv_color_hex( colour );
            frame.border_width = 3;
            frame.radius = 9;
            const lv_area_t box = { x - size.x / 2 - 9, y - 17, x + size.x / 2 + 9, y + 17 };
            lv_draw_rect( layer, &frame, &box );
        }
        drawText( layer, x - 50, y, 100, name, colour, LV_TEXT_ALIGN_CENTER );
    }
    static const Language::Text names[AnimalRows] = { Language::TurkicOldRow, Language::TurkicNewRow, Language::CalendarChinese,
                                                      Language::HourRow };
    const uint32_t colours[AnimalRows] = { oldColour, s_amber, TableText::White, TableText::White };
    for ( int i = 0; i < AnimalRows; ++i ) {
        const int y = centreY - 50 + i * 33;
        drawText( layer, left + 102, y, 206, Language::text( names[i] ), TableText::Grey, LV_TEXT_ALIGN_LEFT );
        drawText( layer, left + 102, y, 206, self->m_animalValues[i], colours[i], LV_TEXT_ALIGN_RIGHT );
    }
}

void CalendarPages::showPlanetHours( const Moment &moment )
{
    static const int nowRow = 2;
    const int offset = moment.utcOffsetMinutes * 60;
    Corners::PlanetHour hour = {};
    // From the hour now back to the first row, then on row by row.
    int64_t time = moment.now;
    int first = nowRow;
    while ( first > 0 && moment.located && Corners::planetHour( moment.corners, time, offset, hour ) &&
            Corners::planetHour( moment.corners, hour.start - 1, offset, hour ) ) {
        time = hour.start;
        --first;
    }
    for ( int row = 0; row < Rows; ++row ) {
        const bool known = moment.located && row >= first && Corners::planetHour( moment.corners, time, offset, hour );
        setRowColour( m_planetHours, row, known && row == nowRow );
        if ( !known ) {
            m_planetHours.text().set( row, 0, "--" );
            m_planetHours.text().set( row, 1, "" );
            continue;
        }
        setText( m_planetHours, row, 0, Language::text( hour.day ? Language::DayHourFmt : Language::NightHourFmt ), hour.number );
        const int minute = static_cast<int>( ( ( hour.start + offset + 30 ) % 86400 + 86400 ) % 86400 / 60 );
        setText( m_planetHours, row, 1, "%s %02d:%02d", Language::planet( hour.planet ), minute / 60, minute % 60 );
        time = hour.end;
    }
    m_planetHours.refresh();
}

// "H:MM" of an hour count; a clock of twelve hours shows 12 for 0.
static void setHours( TablePart &table, int row, int minutes, bool twelve )
{
    const int hour = twelve ? minutes / 60 % 12 : minutes / 60 % 24;
    setText( table, row, 1, "%d:%02d", twelve && hour == 0 ? 12 : hour, minutes % 60 );
}

void CalendarPages::showOldHours( const Moment &moment, const TimeFaces::Input &time )
{
    const int second = time.hour * 3600 + time.minute * 60 + time.second;
    const float hour = second / 3600.0f;
    if ( time.sunKnown ) {
        // Since the last sunset and the last sunrise.
        const int italian = static_cast<int>( std::fmod( hour - time.lastSunset + 24, 24.0f ) * 60 );
        const int babylonian = static_cast<int>( std::fmod( hour - time.sunrise + 24, 24.0f ) * 60 );
        setHours( m_oldHours, 0, italian, true );
        setHours( m_oldHours, 1, italian, false );
        setHours( m_oldHours, 2, babylonian, false );
        setText( m_oldHours, 3, 1, Language::text( time.sunUp ? Language::DayHourFmt : Language::NightHourFmt ),
                 static_cast<int>( time.dayPart * 12 ) + 1 );
        // An hour is named by the animal in its middle, as on the time face (TimeFaces::dialTime).
        m_oldHours.text().set( 4, 1, Language::animal( ( ( time.sunUp ? 0 : 6 ) + static_cast<int>( time.dayPart * 6 + 0.5f ) ) % 12 ) );
    } else {
        for ( int i = 0; i < 5; ++i ) {
            m_oldHours.text().set( i, 1, "--" );
        }
    }
    m_oldHours.text().set( 5, 1, Language::yearAnimal( Calendars::doubleHour( second / 60 ) ) );
    // The Ethiopian clock starts at six in the morning and in the evening.
    setHours( m_oldHours, 6, second / 60 + 6 * 60, true );
    // Ten hours of a hundred minutes.
    const int decimal = static_cast<int>( static_cast<int64_t>( second ) * 1000 / 86400 );
    setText( m_oldHours, 7, 1, "%d.%02d", decimal / 100, decimal % 100 );
    m_oldHours.refresh();
}

void CalendarPages::showFolk( int day )
{
    const Calendars::FolkEntry half = Calendars::halfYear( day );
    m_folk.text().set( 0, 0, Language::folkItem( half.item ) );
    setText( m_folk, 0, 1, Language::text( Language::DayNumberFmt ), half.passed );
    const Calendars::Date old = Calendars::oldMonth( day );
    m_folk.text().set( 1, 0, Language::text( Language::OldMonthRow ) );
    setText( m_folk, 1, 1, "%d %s", old.day, Language::calendarMonth( Language::OldTurkishMonths, old.month ) );
    Calendars::FolkEntry entries[Rows - 2];
    const int count = Calendars::folk( day, entries, Rows - 2 );
    for ( int i = 0; i < count; ++i ) {
        const Calendars::FolkEntry &entry = entries[i];
        const int row = i + 2;
        m_folk.text().set( row, 0, Language::folkItem( entry.item ) );
        setRowColour( m_folk, row, entry.passed > 0 );
        if ( entry.passed > 0 && entry.length == 1 ) {
            m_folk.text().set( row, 1, Language::text( Language::FolkToday ) );
        } else if ( entry.passed > 0 ) {
            setText( m_folk, row, 1, "%d / %d", entry.passed, entry.length );
        } else {
            int year = 0;
            int month = 0;
            int date = 0;
            Dates::civil( entry.firstDay, year, month, date );
            // Three digits would touch the longest names: only the date then.
            const int left = entry.firstDay - day;
            if ( left < 100 ) {
                setText( m_folk, row, 1, "%d %s %2d", date, Language::shortMonth( month ), left );
            } else {
                setText( m_folk, row, 1, "%d %s", date, Language::shortMonth( month ) );
            }
        }
    }
    m_folk.refresh();
}
