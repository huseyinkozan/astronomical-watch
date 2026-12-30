#pragma once

#include <cstdint>

#include "Passes.h"
#include "StackPage.h"
#include "Tonight.h"
#include "Weather.h"
#include "WorldClock.h"
#include "lvgl.h"

// The sky page ("Sky"): what the sky does that the watch cannot compute alone, from the last internet update
// (docs/internet.md). How good tonight is for observing, and the space station's passes. Not SkyPages, the information page's Sun and Moon.
// Display calls it with the display lock held.
class SkyNewsPages
{
public:
    enum Part
    {
        TonightPart,
        IssPart,      // the next pass
        IssListPart,  // the coming ones
        PartCount  // the parts are numbered in the saved orders (PartOrder): new ones at the end
    };

    void build( lv_obj_t *tile );

    // The page was freed: its objects are gone.
    void forget();

    StackPage &stack();

    // Every second: draws again when a minute passed or the data changed. `weather`, `tonight` and `station` (null: none) stay valid
    // and change only under the display lock.
    void show( int64_t now, int utcOffsetMinutes, const Weather *weather, const Tonight::Data *tonight, const Passes::Station *station );

    // The place's name as the portal gave it; empty: the coordinates asked for.
    void setPlace( const char *place );

    // The star around (x, y): full, half or only its outline by `verdict`, also for the face's corner icon.
    static void drawStar( lv_layer_t *layer, int x, int y, int radius, Tonight::Verdict verdict );

private:
    static void onDraw( lv_event_t *event );
    void drawTonight( lv_layer_t *layer, const lv_point_t &origin, const Tonight::Forecast &forecast ) const;
    void drawStation( lv_layer_t *layer, const lv_point_t &origin, int part ) const;
    void drawPass( lv_layer_t *layer, const lv_point_t &origin, const Passes::List &list, const Passes::Pass &pass ) const;
    void drawPasses( lv_layer_t *layer, const lv_point_t &origin, const Passes::List &list, int first ) const;
    // Of a moment: 0 today, 1 tomorrow; `minute` of its day.
    int daysAhead( int64_t time, int &minute ) const;

    StackPage m_stack;
    lv_obj_t *m_drawings[PartCount] = {};
    char m_place[WorldClock::NameLength] = {};
    const Weather *m_weather = nullptr;
    const Tonight::Data *m_tonight = nullptr;
    const Passes::Station *m_station = nullptr;
    int64_t m_searchedAt = 0;  // of the passes drawn, 0: none
    int64_t m_now = 0;
    int m_offsetMinutes = 0;
    int64_t m_takenAt = 0;  // of the data drawn, 0: none
};
