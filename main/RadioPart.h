#pragma once

#include <cstdint>

#include "Astronomy.h"
#include "FmList.h"
#include "Language.h"
#include "Radio.h"
#include "ShortList.h"
#include "StackPage.h"
#include "WorldClock.h"
#include "lvgl.h"

// The information page's radio part: the FM stations around the place, then what can be heard on medium, long and
// short wave, in screens side by side; a sideways swipe goes through them, marks along the bottom show them. Display calls it with the display lock held.
class RadioPart
{
public:
    void build( StackPage &stack, int part );

    // The page was freed.
    void forget();

    // The part is shown, which takes the sideways swipes itself: Display stops the page swipe.
    bool swipesSideways() const;

    void setPlace( const char *place );

    // Every second. `fmOn`: a country is chosen in the portal; `fm` null: its list did not come yet. `shortWave`: null
    // without it. `observer` null: no location.
    void show( int64_t now, int utcOffsetMinutes, bool fmOn, const FmList *fm, const ShortList *shortWave, const Astronomy::Observer *observer );

private:
    static void onGesture( lv_event_t *event );
    static void onDraw( lv_event_t *event );
    enum Kind
    {
        Fm,
        Medium,
        Long,
        OnAir,
        Bands,
        KindCount
    };
    int screensOf( int kind ) const;
    int screens() const;
    // The kind of the screen shown; `screen`: its number among them.
    int kindShown( int &screen ) const;
    void showScreen();
    void drawFm( lv_layer_t *layer, const lv_point_t &origin, int screen ) const;
    void drawStations( lv_layer_t *layer, const lv_point_t &origin, bool medium, int screen ) const;
    void drawOnAir( lv_layer_t *layer, const lv_point_t &origin, int screen ) const;
    void drawBands( lv_layer_t *layer, const lv_point_t &origin ) const;
    void drawHead( lv_layer_t *layer, const lv_point_t &origin, Language::Text title, Language::Text state ) const;

    static const int LongRows = 5;
    static const int MostOnAir = 140;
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
    Radio::Heard m_medium[Radio::MostMedium] = {};
    int m_mediumCount = 0;
    const ShortList *m_shortWave = nullptr;
    uint16_t m_onAir[MostOnAir] = {};  // rows of the list
    int m_onAirCount = 0;
};
