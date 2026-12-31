#pragma once

#include <atomic>
#include <cstdint>

#include "Hijri.h"
#include "HolyDays.h"
#include "lvgl.h"

// The Gregorian and Hijri months of the calendar page (CalendarPages): a tap chooses a day on both,
// a sideways swipe shows the month before or after. The Hijri months are
// computed by the main task (up to 0.5 s each with the local crescent method), which takes the
// request and hands the month back. Called with the display lock held.
class MonthCalendars
{
public:
    void build( lv_obj_t *gregorianPart, lv_obj_t *hijriPart );

    // The objects were deleted with the page; the chosen day and the month stay for the next build.
    void forget();

    // Every second, built or not: today's local day number (days since 1970-01-01).
    void update( int today );

    void stepGregorian( int step );
    void stepHijri( int step );

    // The months shown, 1 to 12; 0: none yet.
    int gregorianMonth() const;
    int hijriMonth() const;

    // A Hijri month the calendar asked for: with `step` 0 the month that holds local day
    // `fromDay`; with 1 the month after the one that starts on `fromDay` and lasts `length` days,
    // with -1 the month before it. Taken once; false when nothing is waiting.
    struct HijriRequest
    {
        int fromDay;
        int length;
        int step;
    };
    bool takeHijriRequest( HijriRequest &request );
    // The next Hijri day has begun, at sunset (FaceTable::hijriEvening): the calendar's today is the
    // day after the civil one.
    void setHijriEvening( bool evening );

    // The month for the Hijri calendar; `today`: the local day number; `method`: Hijri::Method;
    // `next`: today's next religious day and the Ramadan counts (HolyDays), shown below it.
    void showHijriMonth( const Hijri::Month &month, int today, int method, const HolyDays::Next &next );

    // The fixed scene of the screenshots: the Hijri month is asked for before it is seen.
    void setScene( bool scene );

    // Development (host command "B <name>"): g<, g>, h<, h> step the calendars as a sideways swipe
    // does; gd<n> and hd<n> choose day n of the month shown.
    bool press( const char *name );

private:
    // A calendar: title, footer, and one object that draws the weekday row, up to six weeks of
    // days, a ring around today and one around the chosen day (labels for each day took 20 KB of
    // the heap, which the portal's Wi-Fi needs). A tap on a day chooses it on both calendars.
    struct Calendar
    {
        lv_obj_t *part;
        lv_obj_t *title;
        lv_obj_t *grid;
        lv_obj_t *footer;
        int firstWeekday;  // 0 Monday
        int length;        // 0: nothing to draw yet
        int today;         // the day of the month to ring, 0 for none
        int chosen;        // the chosen day of the month, 0 for none
        uint32_t marks;    // the religious days (HolyDays::marks), bit 0 for day 1
    };
    static void onDrawCalendar( lv_event_t *event );
    static void onCalendarTouch( lv_event_t *event );
    void buildCalendar( Calendar &calendar, lv_obj_t *part );
    // `firstWeekday`: 0 Monday; `today` and `chosen`: days of the month, 0 for none.
    void fillCalendar( Calendar &calendar, int firstWeekday, int length, int today, int chosen );
    // The day of the month at a point on the screen, 0 for none.
    static int dayAt( const Calendar &calendar, const lv_point_t &point );
    // Chooses `day` (days since 1970-01-01, local) on both calendars.
    void choose( int day );
    // The Hijri calendar's today: the day after the civil one from sunset on.
    int hijriToday() const;
    // The day whose month the calendars show when not stepped: the chosen one, else today.
    int anchorDay() const;
    void show();
    void showGregorian();
    void showHijriMarks();
    // The Hijri calendar's two lines below the month: the next religious day, then the Ramadan
    // count in Shaban and Ramadan, else the method.
    void showHolyDays();

    // The objects exist (build() to forget()); the values below are kept without them.
    bool m_built = false;
    bool m_scene = false;
    Calendar m_gregorian = {};
    Calendar m_hijri = {};
    lv_point_t m_pressPoint = {};
    int m_gregorianStep = 0;  // months from the anchor day's
    int m_gregorianShown[4] = {};  // year, month, today, chosen day: redraw when one changes
    int m_hijriStep = 0;
    int m_today = 0;
    bool m_hijriEvening = false;
    int m_chosenDay = -1;    // the day chosen on a calendar, -1: none (each wake starts without)
    int m_hijriAnchor = -1;  // the anchor day whose Hijri month was asked for, -1: none yet
    Hijri::Month m_hijriMonth = {};
    int m_hijriMethod = 0;
    HolyDays::Next m_holyNext = {};
    lv_obj_t *m_holyLine = nullptr;
    std::atomic<bool> m_hijriWanted { false };
    HijriRequest m_hijriRequest = {};
};
