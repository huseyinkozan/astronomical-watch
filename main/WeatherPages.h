#pragma once

#include <cstdint>

#include "StackPage.h"
#include "Weather.h"
#include "WorldClock.h"
#include "lvgl.h"

// The weather page: now, the next 24 hours, the days, each one drawn object. Only from the last update's
// data (docs/internet.md); Display calls it with the display lock held.
class WeatherPages
{
public:
    enum Part
    {
        NowPart,
        HoursPart,
        DaysPart,
        PartCount  // the parts are numbered in the saved orders (PartOrder): new ones at the end
    };

    void build( lv_obj_t *tile );

    // The page was freed: its objects are gone.
    void forget();

    StackPage &stack();

    // Every second: draws again when the hour, the day or the data changed. `weather` null: none; else it
    // stays valid and changes only under the display lock.
    void show( int64_t now, int utcOffsetMinutes, const Weather *weather );

    // The place's name as the portal gave it, at the bottom of each part; empty: the coordinates asked for.
    void setPlace( const char *place );

    // The symbol `size` wide around (x, y) on the screen, also for the face's corner icon.
    static void drawSymbol( lv_layer_t *layer, int x, int y, int size, Weather::Kind kind, bool night );

private:
    static void onDraw( lv_event_t *event );
    void drawNow( lv_layer_t *layer, const lv_point_t &origin, const Weather::Hour &hour ) const;
    void drawHours( lv_layer_t *layer, const lv_point_t &origin, int first ) const;
    void drawDays( lv_layer_t *layer, const lv_point_t &origin, int first ) const;

    StackPage m_stack;
    lv_obj_t *m_drawings[PartCount] = {};
    char m_place[WorldClock::NameLength] = {};
    const Weather *m_weather = nullptr;
    int64_t m_now = 0;
    int m_offsetMinutes = 0;
    int64_t m_takenAt = 0;  // of the data drawn, 0: none
    int m_hour = -1;        // Weather::hourAt() drawn
    int m_day = -1;         // Weather::dayAt() drawn
};
