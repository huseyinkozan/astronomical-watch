#pragma once

#include <cstdint>

#include "Calendars.h"
#include "Corners.h"
#include "Hijri.h"
#include "StackPage.h"
#include "TablePart.h"
#include "TimeFaces.h"
#include "lvgl.h"

// The calendar page (docs/superpowers/specs/2026-12-26-calendars-design.md): the date in eight
// calendars, the animals of the years and the hour, the planetary hours, old ways to count the
// hours, and the folk calendar. Display calls it with the display lock held.
class CalendarPages
{
public:
    enum Part
    {
        TodayPart,
        AnimalsPart,
        PlanetHoursPart,
        OldHoursPart,
        FolkPart,
        PartCount
    };

    struct Moment
    {
        int64_t now;  // Unix time
        int utcOffsetMinutes;
        Hijri::Date hijri;  // the date now, its day 0 when unknown (FaceTable::hijri)
        bool located;
        Corners::Input corners;
    };

    void build( lv_obj_t *tile );

    // The page was freed; its texts stay for the next build.
    void forget();

    StackPage &stack();

    void show( const Moment &moment );

private:
    static const int Rows = 8;
    static const int AnimalRows = 4;

    static void onDrawAnimals( lv_event_t *event );
    void showToday( const Moment &moment, const TimeFaces::Input &time, int day );
    void showAnimals( int day, int minuteOfDay );
    void showPlanetHours( const Moment &moment );
    void showOldHours( const Moment &moment, const TimeFaces::Input &time );
    void showFolk( int day );

    StackPage m_stack;
    TablePart m_today;
    TablePart m_planetHours;
    TablePart m_oldHours;
    TablePart m_folk;
    lv_obj_t *m_animals = nullptr;
    bool m_built = false;
    // The animals drawn: the two Turkic years', the Chinese year's (-1: not known) with its element, the hour's.
    int m_oldTurkic = 0;
    int m_newTurkic = 0;
    int m_chinese = -1;
    int m_element = 0;
    int m_hour = 0;
    // The middle's names; LVGL keeps only the pointers until it has drawn.
    char m_animalValues[AnimalRows][32] = {};
};
