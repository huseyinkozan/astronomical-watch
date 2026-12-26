#include "ClockPages.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "Dates.h"
#include "Screen.h"
#include "Styles.h"
#include "Fonts.h"
#include "Language.h"
#include "Selection.h"
#include "Panel.h"
#include "Regatta.h"
#include "Ringer.h"
#include "esp_timer.h"

static const lv_color_t s_grey = LV_COLOR_MAKE( 0xA0, 0xA0, 0xA0 );
static const lv_color_t s_dim = LV_COLOR_MAKE( 0x5A, 0x5A, 0x5A );
static const lv_color_t s_amber = LV_COLOR_MAKE( 0xFF, 0xB0, 0x40 );
// Content stays inside the corner gauges: rows from x 52 to 358.
static const int s_left = 52;
static const int s_right = 358;
static const int s_tickMs = 50;
// The stopwatch's and the timer's lower buttons, and the timer's row over them.
static const int s_buttonTop = Screen::fit( 318, 268 );
static const int s_buttonBottom = Screen::fit( 398, 344 );
static const int s_addTop = Screen::fit( 224, 194 );
static const int s_addBottom = Screen::fit( 292, 258 );
static const int s_titleY = Screen::fit( 34, 28 );

static lv_obj_t *label( lv_obj_t *parent, const lv_font_t *font, lv_color_t colour, lv_align_t align, int x, int y,
                        const char *text )
{
    lv_obj_t *object = lv_label_create( parent );
    Styles::text( object, font, colour );
    lv_label_set_text( object, text );
    lv_obj_align( object, align, x, y );
    lv_obj_set_clickable( object, false );
    return object;
}

static lv_obj_t *title( lv_obj_t *part, const char *text )
{
    return label( part, &jetbrains_mono_26, s_grey, LV_ALIGN_TOP_MID, 0, s_titleY, text );
}

// A button like the settings rows: black with a mid-grey outline, lit while pressed. Returns
// its label; the button is the label's parent.
static lv_obj_t *button( lv_obj_t *part, int x1, int y1, int x2, int y2, const char *text, lv_event_cb_t onClicked,
                         void *user )
{
    lv_obj_t *box = lv_obj_create( part );
    lv_obj_set_pos( box, x1, y1 );
    lv_obj_set_size( box, x2 - x1, y2 - y1 );
    lv_obj_set_scrollable( box, false );
    lv_obj_set_press_lock( box, false );
    Styles::button( box );
    lv_obj_add_event_cb( box, onClicked, LV_EVENT_CLICKED, user );
    return label( box, &jetbrains_mono_26, lv_color_white(), LV_ALIGN_CENTER, 0, 0, text );
}

// "mm:ss.cc", or "h:mm:ss" from one hour on.
static void formatStopwatch( char *text, int size, int64_t ms )
{
    const int64_t seconds = ms / 1000;
    if ( seconds >= 3600 ) {
        snprintf( text, size, "%d:%02d:%02d", static_cast<int>( seconds / 3600 ), static_cast<int>( seconds / 60 % 60 ),
                  static_cast<int>( seconds % 60 ) );
    } else {
        snprintf( text, size, "%02d:%02d.%02d", static_cast<int>( seconds / 60 ), static_cast<int>( seconds % 60 ),
                  static_cast<int>( ms / 10 % 100 ) );
    }
}

// Sets the text only when it changed, so that LVGL redraws nothing else.
static void setText( lv_obj_t *object, const char *text )
{
    if ( strcmp( lv_label_get_text( object ), text ) != 0 ) {
        lv_label_set_text( object, text );
    }
}

void ClockPages::loadTimers()
{
    m_timers.load();
}

void ClockPages::build( lv_obj_t *tile )
{
    m_stack.build( tile, PartCount, Language::text( Language::ClockPageName ) );

    lv_obj_t *world = m_stack.part( WorldPart );
    title( world, Language::text( Language::WorldClock ) );
    label( world, &jetbrains_mono_26, lv_color_white(), LV_ALIGN_TOP_LEFT, s_left, Screen::fit( 76, 60 ), Language::text( Language::Here ) );
    m_homeDate = label( world, &jetbrains_mono_26, s_grey, LV_ALIGN_TOP_RIGHT, s_right - StackPage::PartWidth, Screen::fit( 76, 60 ), "" );
    m_homeTime = label( world, &jetbrains_mono_48, lv_color_white(), LV_ALIGN_TOP_LEFT, s_left, Screen::fit( 104, 88 ), "" );
    m_homeZone = label( world, &jetbrains_mono_26, s_grey, LV_ALIGN_TOP_RIGHT, s_right - StackPage::PartWidth, Screen::fit( 120, 104 ), "" );
    lv_obj_t *line = lv_obj_create( world );
    lv_obj_remove_style_all( line );
    lv_obj_set_pos( line, s_left, Screen::fit( 166, 150 ) );
    lv_obj_set_size( line, s_right - s_left, 1 );
    lv_obj_set_style_bg_opa( line, LV_OPA_COVER, 0 );
    lv_obj_set_style_bg_color( line, lv_color_hex( 0x303030 ), 0 );
    m_cityHint = label( world, &jetbrains_mono_26, s_dim, LV_ALIGN_TOP_MID, 0, Screen::fit( 230, 214 ), Language::text( Language::CitiesHint ) );
    lv_obj_set_style_text_align( m_cityHint, LV_TEXT_ALIGN_CENTER, 0 );
    for ( int i = 0; i < WorldClock::ShownCities; ++i ) {
        const int y = Screen::fit( 180 + i * 72, 160 + i * 66 );
        m_cityNames[i] = label( world, &jetbrains_mono_26, s_grey, LV_ALIGN_TOP_LEFT, s_left, y, "" );
        // Left of the time: long names end in dots.
        lv_obj_set_width( m_cityNames[i], 150 );
        lv_label_set_long_mode( m_cityNames[i], LV_LABEL_LONG_MODE_DOTS );
        m_cityDiffs[i] = label( world, &jetbrains_mono_26, s_dim, LV_ALIGN_TOP_LEFT, s_left, y + 28, "" );
        m_cityTimes[i] = label( world, &jetbrains_mono_48, lv_color_white(), LV_ALIGN_TOP_RIGHT, s_right - StackPage::PartWidth,
                                y + 2, "" );
    }

    lv_obj_t *stopwatch = m_stack.part( StopwatchPart );
    title( stopwatch, Language::text( Language::Stopwatch ) );
    m_stopwatchTime = label( stopwatch, &jetbrains_mono_48, lv_color_white(), LV_ALIGN_TOP_MID, 0, Screen::fit( 84, 60 ), "" );
    m_stopwatchSince = label( stopwatch, &jetbrains_mono_26, s_grey, LV_ALIGN_TOP_MID, 0, Screen::fit( 142, 118 ), "" );
    for ( int i = 0; i < Timers::LapCount; ++i ) {
        const int y = Screen::fit( 190 + i * 36, 154 + i * 34 );
        m_lapNames[i] = label( stopwatch, &jetbrains_mono_26, s_grey, LV_ALIGN_TOP_LEFT, s_left, y, "" );
        m_lapTimes[i] = label( stopwatch, &jetbrains_mono_26, lv_color_white(), LV_ALIGN_TOP_RIGHT, s_right - StackPage::PartWidth,
                               y, "" );
    }
    m_stopwatchLeft = button( stopwatch, s_left, s_buttonTop, 200, s_buttonBottom, "", onStopwatchButton, this );
    m_stopwatchRight = button( stopwatch, 210, s_buttonTop, s_right, s_buttonBottom, "", onStopwatchButton, this );

    lv_obj_t *timer = m_stack.part( TimerPart );
    // The title is a button: a tap switches between the countdown and the regatta start.
    m_timerTitle = button( timer, 105, Screen::fit( 30, 26 ), 305, Screen::fit( 70, 64 ), "", onTimerButton, this );
    m_timerMode = Selection::createSelector( lv_obj_get_parent( m_timerTitle ), Language::text( Language::TimerShort ),
                                             Language::text( Language::Regatta ), 0, &jetbrains_mono_18, 30 );
    lv_obj_center( m_timerMode );
    // The selector draws its own frame: the button keeps only its tap area.
    lv_obj_set_style_border_width( lv_obj_get_parent( m_timerTitle ), 0, 0 );
    m_timerTime = label( timer, &jetbrains_mono_light_90, lv_color_white(), LV_ALIGN_TOP_MID, 0, 72, "" );
    m_timerInfo = label( timer, &jetbrains_mono_26, s_grey, LV_ALIGN_TOP_MID, 0, Screen::fit( 182, 152 ), "" );
    static const char *s_add[3] = { "+1", "+5", "+10" };
    for ( int i = 0; i < 3; ++i ) {
        m_timerButtons[i] = button( timer, s_left + i * 104, s_addTop, s_left + 96 + i * 104, s_addBottom, s_add[i], onTimerButton, this );
    }
    m_timerButtons[3] = button( timer, s_left, s_buttonTop, 200, s_buttonBottom, Language::text( Language::Reset ), onTimerButton, this );
    m_timerButtons[4] = button( timer, 210, s_buttonTop, s_right, s_buttonBottom, "", onTimerButton, this );
    m_timerButtons[5] = button( timer, s_left, s_addTop, s_right, s_addBottom, Language::text( Language::Sync ), onTimerButton, this );
    // Until the first tick: the mode's title and buttons.
    Selection::setSelector( m_timerMode, m_timers.regatta() ? 1 : 0 );
    for ( int i = 0; i < 3; ++i ) {
        lv_obj_set_hidden( lv_obj_get_parent( m_timerButtons[i] ), m_timers.regatta() );
    }
    lv_obj_set_hidden( lv_obj_get_parent( m_timerButtons[5] ), !m_timers.regatta() );

    lv_obj_t *days = m_stack.part( DaysPart );
    title( days, Language::text( Language::Days ) );
    m_counterHint = label( days, &jetbrains_mono_26, s_dim, LV_ALIGN_TOP_MID, 0, Screen::fit( 200, 180 ), Language::text( Language::DaysHint ) );
    lv_obj_set_style_text_align( m_counterHint, LV_TEXT_ALIGN_CENTER, 0 );
    for ( int i = 0; i < DayCounters::MaxCounters; ++i ) {
        m_counterNames[i] = label( days, &jetbrains_mono_26, s_grey, LV_ALIGN_TOP_LEFT, s_left, Screen::fit( 90 + i * 74, 72 + i * 72 ), "" );
        m_counterValues[i] = label( days, &jetbrains_mono_26, lv_color_white(), LV_ALIGN_TOP_RIGHT, s_right - StackPage::PartWidth,
                                    Screen::fit( 118 + i * 74, 100 + i * 72 ), "" );
    }

    lv_obj_t *alarms = m_stack.part( AlarmsPart );
    title( alarms, Language::text( Language::AlarmsPartName ) );
    m_alarmHint = label( alarms, &jetbrains_mono_26, s_dim, LV_ALIGN_TOP_MID, 0, Screen::fit( 180, 160 ), Language::text( Language::AlarmsHint ) );
    lv_obj_set_style_text_align( m_alarmHint, LV_TEXT_ALIGN_CENTER, 0 );
    for ( int i = 0; i < Alarms::MaxAlarms; ++i ) {
        const int y = Screen::fit( 76 + i * 70, 64 + i * 64 );
        // The whole row is the tap area; a finger sliding off it cancels the tap.
        lv_obj_t *row = lv_obj_create( alarms );
        lv_obj_remove_style_all( row );
        lv_obj_set_pos( row, s_left - 6, y - 4 );
        lv_obj_set_size( row, s_right - s_left + 12, 64 );
        lv_obj_set_scrollable( row, false );
        // As the settings rows: released off the row or after a drag, no toggle.
        lv_obj_set_press_lock( row, false );
        lv_obj_set_style_bg_color( row, lv_color_hex( 0x303030 ), LV_STATE_PRESSED );
        lv_obj_set_style_bg_opa( row, LV_OPA_COVER, LV_STATE_PRESSED );
        lv_obj_add_event_cb( row, onAlarmRow, LV_EVENT_CLICKED, this );
        lv_obj_set_hidden( row, true );
        m_alarmRows[i] = row;
        m_alarmNames[i] = label( alarms, &jetbrains_mono_26, lv_color_white(), LV_ALIGN_TOP_LEFT, s_left, y, "" );
        m_alarmNext[i] = label( alarms, &jetbrains_mono_26, s_grey, LV_ALIGN_TOP_LEFT, s_left, y + 28, "" );
        m_alarmStates[i] = label( alarms, &jetbrains_mono_26, s_grey, LV_ALIGN_TOP_RIGHT, s_right - StackPage::PartWidth, y + 28, "" );
        m_alarmSwitches[i] = Selection::createSwitch( alarms, false );
        lv_obj_set_pos( m_alarmSwitches[i], s_right - Selection::SwitchWidth, y + 14 );
        lv_obj_set_hidden( m_alarmSwitches[i], true );
    }
    lv_obj_t *note = label( alarms, Screen::Landscape ? &jetbrains_mono_18 : &jetbrains_mono_26, s_dim, LV_ALIGN_TOP_MID, 0,
                            Screen::fit( 364, 324 ),
                            Language::text( Language::AlarmBatteryNote ) );
    lv_obj_set_style_text_align( note, LV_TEXT_ALIGN_CENTER, 0 );
    showAlarms();

    m_tick = lv_timer_create( onTick, s_tickMs, this );
    m_built = true;

    // A page built again: the values kept meanwhile are shown at once.
    lv_obj_set_hidden( m_cityHint, m_cityCount > 0 );
    lv_obj_set_hidden( m_counterHint, m_counterCount > 0 );
    if ( m_scene ) {
        setScene( true );
    }
    showTime();
}

void ClockPages::forget()
{
    m_stack.forget();
    if ( m_tick != nullptr ) {
        lv_timer_delete( m_tick );
        m_tick = nullptr;
    }
    m_built = false;
    // showAlarms() checks it; the other objects are used only while built.
    m_alarmHint = nullptr;
}

StackPage &ClockPages::stack()
{
    return m_stack;
}

void ClockPages::update( int64_t utcSeconds, int utcOffsetMinutes, const Rtc::DateTime &localTime )
{
    m_offsetMinutes = utcOffsetMinutes;
    m_local = localTime;
    if ( localTime.month == 0 ) {
        return;
    }
    // Keep a millisecond clock between the RTC's seconds; move it only when it is a second off.
    const int64_t predicted = nowMs();
    if ( m_baseUs == 0 || predicted < utcSeconds * 1000 - 1000 || predicted > utcSeconds * 1000 + 2000 ) {
        m_baseMs = utcSeconds * 1000 + 500;
        m_baseUs = esp_timer_get_time();
    }
    m_today = Dates::dayNumber( localTime.year, localTime.month, localTime.day );
    m_utcSeconds = utcSeconds;
    showTime();
}

void ClockPages::showTime()
{
    const Rtc::DateTime &localTime = m_local;
    if ( !m_built || localTime.month == 0 ) {
        return;
    }
    const int utcOffsetMinutes = m_offsetMinutes;
    char text[32];
    snprintf( text, sizeof( text ), "%02d:%02d", localTime.hour, localTime.minute );
    setText( m_homeTime, text );
    if ( Language::current() == Language::Turkish ) {
        snprintf( text, sizeof( text ), "%d %s %s", localTime.day, Language::shortMonth( localTime.month ),
                  Language::shortDay( Dates::weekday( m_today ) ) );
    } else {
        snprintf( text, sizeof( text ), "%s %d %s", Language::shortDay( Dates::weekday( m_today ) ), localTime.day,
                  Language::shortMonth( localTime.month ) );
    }
    setText( m_homeDate, text );
    const int offset = utcOffsetMinutes < 0 ? -utcOffsetMinutes : utcOffsetMinutes;
    if ( offset % 60 == 0 ) {
        snprintf( text, sizeof( text ), "UTC%c%d", utcOffsetMinutes < 0 ? '-' : '+', offset / 60 );
    } else {
        snprintf( text, sizeof( text ), "UTC%c%d:%02d", utcOffsetMinutes < 0 ? '-' : '+', offset / 60, offset % 60 );
    }
    setText( m_homeZone, text );
    showCities( m_utcSeconds );
    showCounters();
}

void ClockPages::setCities( const WorldClock &worldClock )
{
    m_cityCount = worldClock.count() < WorldClock::ShownCities ? worldClock.count() : WorldClock::ShownCities;
    for ( int i = 0; i < m_cityCount; ++i ) {
        m_cities[i] = worldClock.city( i );
    }
    if ( !m_built ) {
        return;
    }
    lv_obj_set_hidden( m_cityHint, m_cityCount > 0 );
    for ( int i = m_cityCount; i < WorldClock::ShownCities; ++i ) {
        setText( m_cityNames[i], "" );
        setText( m_cityDiffs[i], "" );
        setText( m_cityTimes[i], "" );
    }
}

void ClockPages::setCounters( const DayCounters &counters )
{
    m_counterCount = counters.count();
    for ( int i = 0; i < m_counterCount; ++i ) {
        m_counters[i] = counters.counter( i );
    }
    if ( !m_built ) {
        return;
    }
    lv_obj_set_hidden( m_counterHint, m_counterCount > 0 );
    for ( int i = m_counterCount; i < DayCounters::MaxCounters; ++i ) {
        setText( m_counterNames[i], "" );
        setText( m_counterValues[i], "" );
    }
    showCounters();
}

void ClockPages::showCounters()
{
    if ( m_today == 0 ) {
        return;
    }
    for ( int i = 0; i < m_counterCount; ++i ) {
        const int days = m_counters[i].day - m_today;
        char text[24];
        if ( days == 0 ) {
            snprintf( text, sizeof( text ), "%s", Language::text( Language::Today ) );
        } else if ( days > 0 ) {
            snprintf( text, sizeof( text ), Language::text( Language::InDays ), days );
        } else {
            snprintf( text, sizeof( text ), Language::text( Language::DaysAgo ), -days );
        }
        setText( m_counterNames[i], m_counters[i].name );
        setText( m_counterValues[i], text );
    }
}

void ClockPages::showCities( int64_t utcSeconds )
{
    for ( int i = 0; i < m_cityCount; ++i ) {
        const int offset = Zones::offsetAt( m_cities[i].zone, utcSeconds );
        const int64_t local = utcSeconds + offset * 60;
        const int minuteOfDay = static_cast<int>( ( ( local % 86400 ) + 86400 ) % 86400 / 60 );
        char text[32];
        snprintf( text, sizeof( text ), "%02d:%02d", minuteOfDay / 60, minuteOfDay % 60 );
        setText( m_cityTimes[i], text );
        setText( m_cityNames[i], m_cities[i].name );
        // The difference to our own time, and the weekday when the date differs.
        const int diff = offset - m_offsetMinutes;
        const int size = diff < 0 ? -diff : diff;
        int length = 0;
        if ( diff == 0 ) {
            length = snprintf( text, sizeof( text ), "%s", Language::text( Language::SameTime ) );
        } else if ( size % 60 == 0 ) {
            length = snprintf( text, sizeof( text ), Language::text( Language::Hours ), diff < 0 ? '-' : '+', size / 60 );
        } else {
            length = snprintf( text, sizeof( text ), "%c%d:%02d", diff < 0 ? '-' : '+', size / 60, size % 60 );
        }
        const int cityDay = static_cast<int>( ( local >= 0 ? local : local - 86399 ) / 86400 );
        if ( cityDay != m_today ) {
            snprintf( text + length, sizeof( text ) - length, ", %s", Language::shortDay( Dates::weekday( cityDay ) ) );
        }
        setText( m_cityDiffs[i], text );
    }
}

int64_t ClockPages::nowMs() const
{
    return m_baseMs + ( esp_timer_get_time() - m_baseUs ) / 1000;
}

void ClockPages::formatLocal( char *text, int size, int64_t unixMs ) const
{
    const int64_t local = unixMs / 1000 + m_offsetMinutes * 60;
    const int minuteOfDay = static_cast<int>( ( ( local % 86400 ) + 86400 ) % 86400 / 60 );
    snprintf( text, size, "%02d:%02d", minuteOfDay / 60, minuteOfDay % 60 );
}

void ClockPages::showStopwatch( int64_t now )
{
    const Timers::Stopwatch &watch = m_timers.stopwatch();
    char text[32];
    formatStopwatch( text, sizeof( text ), m_timers.elapsedMs( now ) );
    setText( m_stopwatchTime, text );
    if ( watch.running ) {
        char since[8];
        formatLocal( since, sizeof( since ), watch.startMs );
        snprintf( text, sizeof( text ), Language::text( Language::RunningSince ), since );
    } else {
        snprintf( text, sizeof( text ), "%s", watch.accumulatedMs > 0 ? Language::text( Language::Stopped ) : "" );
    }
    setText( m_stopwatchSince, text );
    for ( int i = 0; i < Timers::LapCount; ++i ) {
        const int number = watch.laps - i;
        if ( number < 1 ) {
            setText( m_lapNames[i], "" );
            setText( m_lapTimes[i], "" );
            continue;
        }
        snprintf( text, sizeof( text ), Language::text( Language::LapNumber ), number );
        setText( m_lapNames[i], text );
        formatStopwatch( text, sizeof( text ), watch.lapMs[i] );
        setText( m_lapTimes[i], text );
    }
    setText( m_stopwatchLeft, Language::text( watch.running ? Language::Lap : Language::Reset ) );
    setText( m_stopwatchRight, Language::text( watch.running ? Language::Stop : Language::Start ) );
    lv_obj_set_style_text_color( m_stopwatchRight, watch.running ? s_amber : lv_color_white(), 0 );
}

void ClockPages::showCountdown( int64_t now )
{
    const Timers::Countdown &timer = m_timers.countdown();
    const bool regatta = m_timers.regatta();
    const int64_t remaining = m_timers.remainingMs( now );
    // Rounded up: the countdown shows 00:00 only once it has run out.
    const int seconds = static_cast<int>( ( remaining + 999 ) / 1000 );
    char text[40];
    snprintf( text, sizeof( text ), "%02d:%02d", seconds / 60, seconds % 60 );
    setText( m_timerTime, text );
    char end[8];
    if ( regatta ) {
        if ( timer.running ) {
            formatLocal( end, sizeof( end ), timer.endMs );
            snprintf( text, sizeof( text ), Language::text( Language::RegattaStart ), end );
        } else {
            snprintf( text, sizeof( text ), "%s", Language::text( Language::RegattaReady ) );
        }
    } else if ( timer.durationS == 0 ) {
        snprintf( text, sizeof( text ), "%s", Language::text( Language::AddMinutes ) );
    } else if ( timer.running ) {
        formatLocal( end, sizeof( end ), timer.endMs );
        if ( remaining > 0 ) {
            snprintf( text, sizeof( text ), Language::text( Language::TimerEnds ), timer.durationS / 60, timer.durationS % 60, end );
        } else {
            snprintf( text, sizeof( text ), Language::text( Language::TimerDone ), end );
        }
    } else {
        snprintf( text, sizeof( text ), Language::text( Language::TimerPaused ), timer.durationS / 60, timer.durationS % 60 );
    }
    setText( m_timerInfo, text );
    Selection::setSelector( m_timerMode, regatta ? 1 : 0 );
    for ( int i = 0; i < 3; ++i ) {
        lv_obj_set_hidden( lv_obj_get_parent( m_timerButtons[i] ), regatta );
    }
    lv_obj_set_hidden( lv_obj_get_parent( m_timerButtons[5] ), !regatta );
    const bool counting = timer.running && remaining > 0;
    setText( m_timerButtons[4], Language::text( counting ? Language::Pause : Language::Start ) );
    lv_obj_set_style_text_color( m_timerButtons[4], counting ? s_amber : lv_color_white(), 0 );
}

bool ClockPages::serviceRegatta()
{
    if ( m_scene || m_baseUs == 0 || !m_timers.regatta() || !m_timers.countdown().running ) {
        m_regattaLastMs = -1;
        return false;
    }
    const int64_t remaining = m_timers.remainingMs( nowMs() );
    // From the second call on: a wake in the middle of the sequence gives no late signal.
    if ( m_regattaLastMs >= 0 ) {
        const Regatta::Signal signal = Regatta::signal( m_regattaLastMs, remaining );
        if ( signal.beeps > 0 ) {
            Ringer ringer;
            ringer.signal( signal.beeps, signal.toneMs );
        }
    }
    m_regattaLastMs = remaining;
    return remaining > 0;
}

void ClockPages::onTick( lv_timer_t *timer )
{
    ClockPages *self = static_cast<ClockPages *>( lv_timer_get_user_data( timer ) );
    if ( self->m_scene || self->m_baseUs == 0 ) {
        return;
    }
    // Also while hidden: a part that slides in must not show an old value first. A hidden label
    // that changes is not drawn.
    const int64_t now = self->nowMs();
    self->showStopwatch( now );
    self->showCountdown( now );
}

void ClockPages::onStopwatchButton( lv_event_t *event )
{
    ClockPages *self = static_cast<ClockPages *>( lv_event_get_user_data( event ) );
    if ( self->m_scene ) {
        return;
    }
    lv_obj_t *box = static_cast<lv_obj_t *>( lv_event_get_current_target( event ) );
    const int64_t now = self->nowMs();
    if ( box == lv_obj_get_parent( self->m_stopwatchRight ) ) {
        self->m_timers.startStopStopwatch( now );
    } else if ( self->m_timers.stopwatch().running ) {
        self->m_timers.lap( now );
    } else {
        self->m_timers.resetStopwatch();
    }
    self->showStopwatch( now );
}

void ClockPages::onTimerButton( lv_event_t *event )
{
    ClockPages *self = static_cast<ClockPages *>( lv_event_get_user_data( event ) );
    lv_obj_t *box = static_cast<lv_obj_t *>( lv_event_get_current_target( event ) );
    if ( self->m_scene ) {
        // The screenshots' other view: the scene's regatta start; the watch's own timer stays.
        if ( box == lv_obj_get_parent( self->m_timerTitle ) ) {
            self->m_sceneRegatta = !self->m_sceneRegatta;
            self->setScene( true );
        }
        return;
    }
    const int64_t now = self->nowMs();
    static const int s_minutes[3] = { 1, 5, 10 };
    for ( int i = 0; i < 3; ++i ) {
        if ( box == lv_obj_get_parent( self->m_timerButtons[i] ) ) {
            self->m_timers.addMinutes( s_minutes[i] );
        }
    }
    if ( box == lv_obj_get_parent( self->m_timerButtons[3] ) ) {
        self->m_timers.resetCountdown();
    } else if ( box == lv_obj_get_parent( self->m_timerButtons[4] ) ) {
        self->m_timers.startPauseCountdown( now );
    } else if ( box == lv_obj_get_parent( self->m_timerButtons[5] ) ) {
        self->m_timers.syncRegatta( now );
    } else if ( box == lv_obj_get_parent( self->m_timerTitle ) ) {
        self->m_timers.setRegatta( !self->m_timers.regatta() );
    }
    self->showCountdown( now );
}

bool ClockPages::press( const char *name )
{
    // Development: the buttons and tap areas by name, as a finger would press them.
    if ( !m_built ) {
        return false;
    }
    lv_obj_t *targets[9] = { lv_obj_get_parent( m_stopwatchLeft ),  lv_obj_get_parent( m_stopwatchRight ),
                             lv_obj_get_parent( m_timerButtons[0] ), lv_obj_get_parent( m_timerButtons[1] ),
                             lv_obj_get_parent( m_timerButtons[2] ), lv_obj_get_parent( m_timerButtons[3] ),
                             lv_obj_get_parent( m_timerButtons[4] ), lv_obj_get_parent( m_timerButtons[5] ),
                             lv_obj_get_parent( m_timerTitle ) };
    static const char *s_names[9] = { "lap", "start", "+1", "+5", "+10", "reset", "go", "sync", "regatta" };
    for ( int i = 0; i < 9; ++i ) {
        if ( strcmp( name, s_names[i] ) == 0 ) {
            lv_obj_send_event( targets[i], LV_EVENT_CLICKED, nullptr );
            return true;
        }
    }
    return false;
}

const char *const ClockPages::SceneCityNames[WorldClock::ShownCities] = { "London", "New York", "Tokyo" };
const int ClockPages::SceneCityOffsets[WorldClock::ShownCities] = { 60, -240, 540 };
const char *const ClockPages::SceneCounterNames[2][4] = { { "Trip home", "Ramadan", "Birthday", "Wedding" },
                                                          { "Eve dönüş", "Ramazan", "Doğum günü", "Düğün" } };
const int ClockPages::SceneCounterDays[4] = { 12, 232, 143, -4212 };

void ClockPages::setScene( bool scene )
{
    m_scene = scene;
    // build() calls it again.
    if ( !scene || !m_built ) {
        return;
    }
    // Sample states for the screenshots; the saved timers and cities stay as they are. The
    // offsets are those of the scene's date (21 June: summer time in London and New York).
    m_cityCount = WorldClock::ShownCities;
    for ( int i = 0; i < WorldClock::ShownCities; ++i ) {
        m_cities[i] = {};
        strlcpy( m_cities[i].name, SceneCityNames[i], sizeof( m_cities[i].name ) );
        m_cities[i].zone.offset = SceneCityOffsets[i];
    }
    lv_obj_set_hidden( m_cityHint, true );
    // Day counters relative to the scene's 21 June 2026.
    m_counterCount = 4;
    for ( int i = 0; i < 4; ++i ) {
        strlcpy( m_counters[i].name, SceneCounterNames[Language::current()][i], sizeof( m_counters[i].name ) );
        m_counters[i].day = Dates::dayNumber( 2026, 6, 21 ) + SceneCounterDays[i];
    }
    lv_obj_set_hidden( m_counterHint, true );
    setText( m_stopwatchTime, "12:34.56" );
    char text[40];
    snprintf( text, sizeof( text ), Language::text( Language::RunningSince ), "19:06" );
    setText( m_stopwatchSince, text );
    static const char *s_laps[3] = { "04:10.20", "04:02.81", "04:21.55" };
    for ( int i = 0; i < Timers::LapCount; ++i ) {
        lv_label_set_text_fmt( m_lapNames[i], Language::text( Language::LapNumber ), 3 - i );
        setText( m_lapTimes[i], s_laps[i] );
    }
    setText( m_stopwatchLeft, Language::text( Language::Lap ) );
    setText( m_stopwatchRight, Language::text( Language::Stop ) );
    lv_obj_set_style_text_color( m_stopwatchRight, s_amber, 0 );
    // Sample alarms, their next ringing from Alarms::next at the scene (Istanbul, Sunday 21 June
    // 2026, 19:19): 07:00 on weekdays, sunset -10, 06:30 on four days (off), isha +5.
    static const char *const s_sceneAlarms[4] = { "0|7|0|0|0|31|1", "1|0|0|1|-10|127|1", "0|6|30|0|0|85|0",
                                                  "1|0|0|16|5|127|1" };
    static const int64_t s_sceneDue[4] = { 1782100800, 1782063000, 0, 1782070980 };
    m_alarms = {};
    for ( int i = 0; i < 4; ++i ) {
        if ( Alarms::decode( s_sceneAlarms[i], m_alarms.alarms[i] ) ) {
            m_alarms.count = i + 1;
        }
        m_alarmDue[i] = s_sceneDue[i];
    }
    showAlarms();
    // The normal countdown or the regatta start, whatever mode the watch's own is in.
    Selection::setSelector( m_timerMode, m_sceneRegatta ? 1 : 0 );
    for ( int i = 0; i < 3; ++i ) {
        lv_obj_set_hidden( lv_obj_get_parent( m_timerButtons[i] ), m_sceneRegatta );
    }
    lv_obj_set_hidden( lv_obj_get_parent( m_timerButtons[5] ), !m_sceneRegatta );
    if ( m_sceneRegatta ) {
        setText( m_timerTime, "03:12" );
        snprintf( text, sizeof( text ), Language::text( Language::RegattaStart ), "19:22" );
    } else {
        setText( m_timerTime, "07:42" );
        snprintf( text, sizeof( text ), Language::text( Language::TimerEnds ), 10, 0, "19:27" );
    }
    setText( m_timerInfo, text );
    setText( m_timerButtons[4], Language::text( Language::Pause ) );
    lv_obj_set_style_text_color( m_timerButtons[4], s_amber, 0 );
}

int64_t ClockPages::countdownEndMs() const
{
    const Timers::Countdown &countdown = m_timers.countdown();
    return countdown.running && !m_timers.regatta() ? countdown.endMs : 0;
}

bool ClockPages::stopwatchRunning() const
{
    return m_timers.stopwatch().running;
}

void ClockPages::finishCountdown()
{
    m_timers.finishCountdown();
}

void ClockPages::setAlarms( const AlarmStore::List &alarms, const int64_t *due )
{
    // The screenshots show the scene's sample alarms, not the owner's.
    if ( m_scene ) {
        return;
    }
    m_alarms = alarms;
    for ( int i = 0; i < Alarms::MaxAlarms; ++i ) {
        m_alarmDue[i] = due[i];
    }
    showAlarms();
}

bool ClockPages::takeAlarmToggle( int &index )
{
    if ( m_alarmToggle < 0 ) {
        return false;
    }
    index = m_alarmToggle;
    m_alarmToggle = -1;
    return true;
}

void ClockPages::onAlarmRow( lv_event_t *event )
{
    ClockPages *self = static_cast<ClockPages *>( lv_event_get_user_data( event ) );
    lv_obj_t *row = static_cast<lv_obj_t *>( lv_event_get_target( event ) );
    for ( int i = 0; i < Alarms::MaxAlarms; ++i ) {
        if ( self->m_alarmRows[i] == row ) {
            self->m_alarmToggle = i;
        }
    }
}

// A row: "07:00 P.Ç.C.." or "Gün batımı -10", below it the next ringing ("Cum 17:21") and on/off.
void ClockPages::showAlarms()
{
    if ( m_alarmHint == nullptr ) {
        return;
    }
    lv_obj_set_hidden( m_alarmHint, m_alarms.count > 0 );
    for ( int i = 0; i < Alarms::MaxAlarms; ++i ) {
        const bool used = i < m_alarms.count;
        lv_obj_set_hidden( m_alarmRows[i], !used );
        lv_obj_set_hidden( m_alarmSwitches[i], !used );
        if ( !used ) {
            setText( m_alarmNames[i], "" );
            setText( m_alarmNext[i], "" );
            setText( m_alarmStates[i], "" );
            continue;
        }
        const Alarms::Definition &alarm = m_alarms.alarms[i];
        char name[48];
        if ( alarm.kind == Alarms::SkyEvent ) {
            if ( alarm.offsetMinutes == 0 ) {
                snprintf( name, sizeof( name ), "%s", Language::alarmEvent( alarm.event ) );
            } else {
                snprintf( name, sizeof( name ), "%s %+d", Language::alarmEvent( alarm.event ), alarm.offsetMinutes );
            }
        } else {
            char days[24] = {};
            if ( alarm.days == 0 ) {
                snprintf( days, sizeof( days ), "%s", Language::text( Language::AlarmOnce ) );
            } else if ( alarm.days == 0x7F ) {
                snprintf( days, sizeof( days ), "%s", Language::text( Language::AlarmDaily ) );
            } else if ( alarm.days == 0x1F ) {
                snprintf( days, sizeof( days ), "%s-%s", Language::shortDay( 0 ), Language::shortDay( 4 ) );
            } else {
                // Positional: a letter for each chosen day, a dot for the others.
                int used = 0;
                for ( int d = 0; d < 7; ++d ) {
                    used += snprintf( days + used, sizeof( days ) - used, "%s",
                                      ( alarm.days & ( 1 << d ) ) != 0 ? Language::dayLetter( d ) : "." );
                }
            }
            snprintf( name, sizeof( name ), "%02d:%02d %s", alarm.hour, alarm.minute, days );
        }
        setText( m_alarmNames[i], name );
        char next[24] = "";
        const int64_t due = m_alarmDue[i];
        if ( alarm.on && due != 0 ) {
            const int64_t local = due + static_cast<int64_t>( m_offsetMinutes ) * 60;
            const int day = static_cast<int>( local / 86400 );
            snprintf( next, sizeof( next ), "%s %02d:%02d", Language::shortDay( Dates::weekday( day ) ),
                      static_cast<int>( local / 3600 % 24 ), static_cast<int>( local / 60 % 60 ) );
        } else if ( alarm.on ) {
            snprintf( next, sizeof( next ), "--:--" );
        }
        setText( m_alarmNext[i], next );
        Selection::setSwitch( m_alarmSwitches[i], alarm.on );
    }
}
