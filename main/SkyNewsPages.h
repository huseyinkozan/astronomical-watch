#pragma once

#include <cstdint>

#include "Astronomy.h"
#include "InternetData.h"
#include "StackPage.h"
#include "WorldClock.h"
#include "lvgl.h"

// The sky page ("Sky"): what the sky does that the watch cannot compute alone, from the last internet update
// (docs/internet.md). How good tonight is for observing, the space station's passes, the Sun's spots and flares and the Earth's
// magnetic field, the earthquakes around, the asteroids that pass near and the next launches. Not SkyPages, the information page's Sun and Moon.
// Display calls it with the display lock held.
class SkyNewsPages
{
public:
    enum Part
    {
        TonightPart,
        IssPart,      // the next pass
        IssListPart,  // the coming ones
        SunPart,
        MagneticPart,
        QuakesPart,
        AsteroidsPart,
        LaunchesPart,
        PartCount  // the parts are numbered in the saved orders (PartOrder): new ones at the end
    };

    void build( lv_obj_t *tile );

    // The page was freed: its objects are gone.
    void forget();

    StackPage &stack();

    // The next pass with more than one station, whose sideways swipe shows the other one's: Display stops the page swipe.
    bool swipesSideways() const;

    // Every second: draws again when a minute passed or the data changed. `observer` null: no location is set.
    void show( int64_t now, int utcOffsetMinutes, const InternetData &data, const Astronomy::Observer *observer );

    // The place's name as the portal gave it; empty: the coordinates asked for.
    void setPlace( const char *place );

    // The star around (x, y): full, half or only its outline by `verdict`, also for the face's corner icon.
    static void drawStar( lv_layer_t *layer, int x, int y, int radius, Tonight::Verdict verdict );

    // Of a whole Kp: green, yellow, orange (a storm), red.
    static uint32_t kpColour( int kp );

private:
    static void onDraw( lv_event_t *event );
    static void onGesture( lv_event_t *event );
    int stationShown() const;
    // The marks of the next pass's two screens.
    void showStation();
    void drawTonight( lv_layer_t *layer, const lv_point_t &origin, const Tonight::Forecast &forecast ) const;
    void drawStation( lv_layer_t *layer, const lv_point_t &origin, int part ) const;
    void drawPass( lv_layer_t *layer, const lv_point_t &origin, const Passes::List &list, const Passes::Pass &pass ) const;
    void drawPasses( lv_layer_t *layer, const lv_point_t &origin, const Passes::Coming *coming, int count ) const;
    void drawSun( lv_layer_t *layer, const lv_point_t &origin, const SpaceWeather::Sun &sun ) const;
    void drawMagnetic( lv_layer_t *layer, const lv_point_t &origin, const SpaceWeather::Magnetic &magnetic ) const;
    void drawQuakes( lv_layer_t *layer, const lv_point_t &origin, const Quakes &quakes ) const;
    void drawAsteroids( lv_layer_t *layer, const lv_point_t &origin, const Asteroids &asteroids ) const;
    void drawComet( lv_layer_t *layer, const lv_point_t &origin, int y, const Comet &comet ) const;
    void drawLaunches( lv_layer_t *layer, const lv_point_t &origin, const Launches &launches ) const;
    // "today", "yesterday" or "4 Jan".
    void dayName( int64_t time, char *text, int size ) const;
    // Of a moment: 0 today, 1 tomorrow; `minute` of its day.
    int daysAhead( int64_t time, int &minute ) const;

    StackPage m_stack;
    lv_obj_t *m_tile = nullptr;
    int m_station = -1;  // chosen by a swipe (Passes::StationId), -1: the one that comes first
    lv_obj_t *m_drawings[PartCount] = {};
    char m_place[WorldClock::NameLength] = {};
    InternetData m_data = {};
    int64_t m_dataKey = 0;  // of the data drawn: a sum of its times
    bool m_located = false;
    Astronomy::Observer m_observer = {};
    int64_t m_now = 0;
    int m_offsetMinutes = 0;
    Comet::Best m_best = {};  // of the comet, computed again every ten minutes
    bool m_bestKnown = false;
};
