#pragma once

#include <cstdint>

#include "DayCounters.h"
#include "Rtc.h"
#include "StackPage.h"
#include "Timers.h"
#include "AlarmStore.h"
#include "WorldClock.h"
#include "lvgl.h"

// The clock page: world clock, stopwatch, countdown, day counters and alarms, one over the other
// (StackPage). Display builds it and calls it with the display lock held.
class ClockPages
{
public:
    enum Part
    {
        WorldPart,
        StopwatchPart,
        TimerPart,
        DaysPart,
        AlarmsPart,  // last: the parts are numbered in the saved orders (PartOrder)
        PartCount
    };

    // The stopwatch and the countdown, once at the start: the alarms read the countdown even
    // while the page is not built.
    void loadTimers();

    void build( lv_obj_t *tile );

    // The objects were deleted with the tile's contents (another page opened): the values, the
    // timers and the part shown stay for the next build.
    void forget();

    StackPage &stack();

    // Every second: the time (Unix seconds), the UTC offset and the local date and time.
    void update( int64_t utcSeconds, int utcOffsetMinutes, const Rtc::DateTime &localTime );

    // The world clock's cities and the day counters (copied).
    void setCities( const WorldClock &worldClock );
    void setCounters( const DayCounters &counters );

    // The fixed scene of the screenshots: sample stopwatch and countdown states.
    void setScene( bool scene );

    // The scene's world clock cities (offsets on its 21 June) and day counters (days from 21 June
    // 2026, names by Language::Id), also for the face slots.
    static const char *const SceneCityNames[WorldClock::ShownCities];
    static const int SceneCityOffsets[WorldClock::ShownCities];
    static const char *const SceneCounterNames[2][4];
    static const int SceneCounterDays[4];

    // Development (host command "B <name>"): presses a button or tap area as a finger would:
    // lap, start (stopwatch), +1, +5, +10, reset, go (countdown).
    bool press( const char *name );

    // The alarms part: the definitions and their next due times (Unix s, 0: none), and a row
    // tapped since the last call (its alarm to switch on or off).
    void setAlarms( const AlarmStore::List &alarms, const int64_t *due );
    bool takeAlarmToggle( int &index );

    // The alarms: the countdown's end while it runs (Unix ms; 0: stopped), whether the stopwatch
    // runs, and the countdown stopped at 00:00 after it rang.
    // In the regatta mode none: its start is a short signal (serviceRegatta), not the alarm.
    int64_t countdownEndMs() const;
    bool stopwatchRunning() const;
    void finishCountdown();

    // Every 20 ms in active mode, built or not: the regatta mode's signals when the time left
    // passes 4:00, 1:00 and 0:00 (Regatta, Ringer::signal). True while its countdown runs to
    // the start: active mode stays on meanwhile (main.cpp), so that no signal is missed.
    bool serviceRegatta();

private:
    static void onTick( lv_timer_t *timer );
    static void onStopwatchButton( lv_event_t *event );
    static void onTimerButton( lv_event_t *event );
    static void onAlarmRow( lv_event_t *event );
    void showAlarms();
    // The labels of the time, the cities and the counters (update(), and a new build).
    void showTime();

    void showStopwatch( int64_t nowMs );
    void showCountdown( int64_t nowMs );
    int64_t nowMs() const;
    // "hh:mm" of a Unix time in milliseconds, in local time.
    void formatLocal( char *text, int size, int64_t unixMs ) const;

    StackPage m_stack;
    lv_timer_t *m_tick = nullptr;
    // The objects exist (build() to forget()); the values below are kept without them.
    bool m_built = false;
    Timers m_timers;
    int64_t m_utcSeconds = 0;
    bool m_scene = false;
    bool m_sceneRegatta = false;  // the scene's countdown in the regatta start (a tap on its title)
    int m_offsetMinutes = 0;
    Rtc::DateTime m_local = {};
    // Unix milliseconds at esp_timer time m_baseUs (the RTC has whole seconds only).
    int64_t m_baseMs = 0;
    int64_t m_baseUs = 0;

    // World clock: our own time first, then the cities from the setup portal.
    void showCities( int64_t utcSeconds );
    lv_obj_t *m_homeTime = nullptr;
    lv_obj_t *m_homeDate = nullptr;
    lv_obj_t *m_homeZone = nullptr;
    lv_obj_t *m_cityHint = nullptr;
    lv_obj_t *m_cityNames[WorldClock::ShownCities] = {};
    lv_obj_t *m_cityDiffs[WorldClock::ShownCities] = {};
    lv_obj_t *m_cityTimes[WorldClock::ShownCities] = {};
    WorldClock::City m_cities[WorldClock::MaxCities] = {};
    int m_cityCount = 0;

    lv_obj_t *m_stopwatchTime = nullptr;
    lv_obj_t *m_stopwatchSince = nullptr;
    lv_obj_t *m_lapNames[Timers::LapCount] = {};
    lv_obj_t *m_lapTimes[Timers::LapCount] = {};
    lv_obj_t *m_stopwatchLeft = nullptr;   // Lap / Reset
    lv_obj_t *m_stopwatchRight = nullptr;  // Start / Stop

    lv_obj_t *m_timerTime = nullptr;
    lv_obj_t *m_timerInfo = nullptr;
    // +1, +5, +10, Reset, Start / Pause, Sync (regatta mode, in place of the three first).
    lv_obj_t *m_timerButtons[6] = {};
    lv_obj_t *m_timerTitle = nullptr;  // a button: a tap switches the regatta mode
    lv_obj_t *m_timerMode = nullptr;   // its selector: Timer | Regatta
    int64_t m_regattaLastMs = -1;      // the time left at the last serviceRegatta(), -1: none

    // Day counters.
    void showCounters();
    lv_obj_t *m_counterHint = nullptr;
    lv_obj_t *m_counterNames[DayCounters::MaxCounters] = {};
    lv_obj_t *m_counterValues[DayCounters::MaxCounters] = {};
    DayCounters::Counter m_counters[DayCounters::MaxCounters] = {};
    int m_counterCount = 0;
    lv_obj_t *m_alarmNames[Alarms::MaxAlarms] = {};
    lv_obj_t *m_alarmNext[Alarms::MaxAlarms] = {};
    lv_obj_t *m_alarmStates[Alarms::MaxAlarms] = {};
    lv_obj_t *m_alarmSwitches[Alarms::MaxAlarms] = {};  // on or off, at the row's right
    lv_obj_t *m_alarmRows[Alarms::MaxAlarms] = {};
    lv_obj_t *m_alarmHint = nullptr;
    AlarmStore::List m_alarms = {};
    int64_t m_alarmDue[Alarms::MaxAlarms] = {};
    volatile int m_alarmToggle = -1;

    int m_today = 0;  // today's local day number (days since 1970-01-01)
};
