#pragma once

#include <cstdint>

#include "Astronomy.h"
#include "FmList.h"
#include "Radio.h"
#include "StackPage.h"
#include "WorldClock.h"
#include "lvgl.h"

// The information page's radio part: the FM stations around the place, then the long and the short wave, a screen each; a
// sideways swipe goes through them, as through the calendar's months. Display calls it with the display lock held.
class RadioPart
{
public:
    void build( StackPage &stack, int part );

    // The page was freed.
    void forget();

    // The part is shown, which takes the sideways swipes itself: Display stops the page swipe.
    bool swipesSideways() const;

    void setPlace( const char *place );

    // Every second. `fmOn`: a country is chosen in the portal; `fm` null: its list did not come yet. `observer` null: no location.
    void show( int64_t now, int utcOffsetMinutes, bool fmOn, const FmList *fm, const Astronomy::Observer *observer );

private:
    static void onGesture( lv_event_t *event );
    static void onDraw( lv_event_t *event );
    int fmScreens() const;
    int screens() const;
    void drawFm( lv_layer_t *layer, const lv_point_t &origin, int screen ) const;
    void drawWaves( lv_layer_t *layer, const lv_point_t &origin, bool longWave ) const;

    static const int LongRows = 5;
    StackPage *m_stack = nullptr;
    lv_obj_t *m_tile = nullptr;
    lv_obj_t *m_drawing = nullptr;
    int m_part = 0;
    int m_screen = 0;
    char m_place[WorldClock::NameLength] = {};
    int64_t m_now = 0;
    int m_offsetMinutes = 0;
    bool m_fmOn = false;
    const FmList *m_fm = nullptr;
    bool m_located = false;
    Astronomy::Observer m_observer = {};
    bool m_night = false;
    int64_t m_change = 0;  // the end of this night or day, 0: none within a day
    int64_t m_changeFrom = 0;
    Radio::Heard m_long[LongRows] = {};
    int m_longCount = 0;
};
