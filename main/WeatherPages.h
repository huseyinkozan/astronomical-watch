#pragma once

#include <cstdint>

#include "Air.h"
#include "Astronomy.h"
#include "Radar.h"
#include "Sea.h"
#include "StackPage.h"
#include "Weather.h"
#include "WeatherSymbol.h"
#include "WorldClock.h"
#include "lvgl.h"

// The weather page: now, the next 24 hours, the days, the sea and its days, the rain radar, the air quality, each one drawn object. Only from the last update's
// data (docs/internet.md); Display calls it with the display lock held.
class WeatherPages
{
public:
    enum Part
    {
        NowPart,
        HoursPart,
        DaysPart,
        SeaPart,  // the sea parts only where there is a sea (Display::decodeOrder)
        SeaDaysPart,
        RadarPart,  // asks for its data itself while it is shown
        AirPart,
        PartCount  // the parts are numbered in the saved orders (PartOrder): new ones at the end
    };

    void build( lv_obj_t *tile );

    // The page was freed: its objects are gone.
    void forget();

    StackPage &stack();

    // Every second: draws again when the hour, the day or the data changed. `weather`,
    // `sea` and `air` null: none; else they stay valid and change only under the display lock.
    // `observer` null: no place; `visible`: the page is on the screen.
    void show( int64_t now, int utcOffsetMinutes, const Weather *weather, const Sea *sea, const Air *air, const Astronomy::Observer *observer, bool visible );

    // The radar's pictures, null: none; they stay valid until the next call. `note`: a text in place of what they tell (that new
    // ones are asked for, or why none came), null: none. More than one new picture plays at once.
    void setRadar( const Radar *radar, const char *note );

    // The pictures set got their lightning.
    void refreshRadar();

    // How many of its pictures the radar part wants now, 0: none. Once for each opening and tap.
    int takeRadarWish();
    void tapRadar();

    // The place's name as the portal gave it, at the bottom of each part; empty: the coordinates asked for.
    void setPlace( const char *place );

    // The symbol `size` wide around (x, y) on the screen, also for the face's corner icon.
    // Around (`x`, `y`); `oneColour` 0: in the parts' own ones.
    static void drawParts( lv_layer_t *layer, int x, int y, const WeatherSymbol::Part *parts, int count, uint32_t oneColour = 0 );
    static uint32_t airColour( int band );
    static void drawSymbol( lv_layer_t *layer, int x, int y, int size, Weather::Kind kind, bool night );

private:
    static void onDraw( lv_event_t *event );
    void drawNow( lv_layer_t *layer, const lv_point_t &origin, const Weather::Hour &hour ) const;
    void drawHours( lv_layer_t *layer, const lv_point_t &origin, int first ) const;
    void drawDays( lv_layer_t *layer, const lv_point_t &origin, int first ) const;
    void drawSea( lv_layer_t *layer, const lv_point_t &origin, int first ) const;
    void drawSeaDays( lv_layer_t *layer, const lv_point_t &origin ) const;
    void drawAir( lv_layer_t *layer, const lv_point_t &origin, int first ) const;
    void drawRadar( lv_layer_t *layer, const lv_point_t &origin ) const;
    static void onRadarTap( lv_event_t *event );
    static void onRadarTimer( lv_timer_t *timer );
    void playRadar();
    void showRadarFrame( int frame );

    StackPage m_stack;
    lv_obj_t *m_drawings[PartCount] = {};
    char m_place[WorldClock::NameLength] = {};
    const Weather *m_weather = nullptr;
    const Sea *m_sea = nullptr;
    int64_t m_seaTakenAt = 0;  // as drawn
    int m_seaStep = -1;        // Sea::stepAt() drawn
    const Air *m_air = nullptr;
    int64_t m_airTakenAt = 0;  // as drawn
    int m_airHour = -1;        // Air::hourAt() drawn
    int64_t m_now = 0;
    int m_offsetMinutes = 0;
    int64_t m_takenAt = 0;  // of the data drawn, 0: none
    int m_hour = -1;        // Weather::hourAt() drawn
    int m_day = -1;         // Weather::dayAt() drawn
    const Radar *m_radar = nullptr;
    char m_radarNote[40] = {};
    bool m_hasPlace = false;
    Astronomy::Observer m_observer = {};
    int m_radarSeconds = 0;  // the part has been shown
    int m_radarWish = 0;
    int m_radarFrame = 0;    // shown
    Radar::Nearest m_radarNearest = {};  // on it
    Radar::Nearest m_flashNearest = {};
    Radar::Strike m_strikes[Radar::MostStrikes] = {};
    int m_strikeCount = 0;
    lv_timer_t *m_radarTimer = nullptr;  // while the pictures play
    uint16_t *m_radarPixels = nullptr;   // the shown one, in the PSRAM while the page is built
    lv_image_dsc_t m_radarImage = {};
};
