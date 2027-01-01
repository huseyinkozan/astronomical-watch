#pragma once

#include "SpaceWeather.h"
#include "Corners.h"
#include "FaceConfig.h"
#include "FaceText.h"
#include "MilkyWay.h"
#include "Planets.h"
#include "Sky.h"
#include "TimeFaces.h"
#include "lvgl.h"

// The watch face of active mode: one face page (FaceConfig) on the face tile, its clock and
// the eight slots around it. Called with the display lock held.
class FacePage
{
public:
    void build( lv_obj_t *tile );

    // `direction`: 1 after a swipe up (the new page comes in from below), -1 after a swipe down,
    // 0 at once.
    void show( const FaceConfig::Page &page, int direction = 0 );

    // Once a second. `inputs.table` must stay valid until the next call.
    void update( const FaceText::Inputs &inputs );

    // The Moon's illuminated fraction in percent and whether it is waxing, for the moon icons.
    void setMoon( int percent, bool waxing );

    // The arc templates' data: the Sun's and the Moon's rises and sets, this moment's sky (the
    // galactic centre, the Sun's altitude, the hemisphere); `located` false: no location set
    // (no bodies, no band). Once a second; the arcs are placed again when the minute changes,
    // the planets too (FaceConfig::PlanetsFlag).
    void setSky( const Corners::Input &corners, const Sky::Now &now, const Astronomy::Observer &observer, bool located );

    // Where the Sun (`body` 0) or the Moon (1) is drawn on the arc templates; false when it is
    // not drawn (FaceTap).
    bool bodyPoint( int body, int &x, int &y ) const;

    // The tray's sign (Tray::Sign) under a finger, -1: none.
    int signAt( int x, int y ) const;

private:
    static void onDrawSegments( lv_event_t *event );
    static void onDrawBackground( lv_event_t *event );
    static void onDrawAnalog( lv_event_t *event );
    static void onCometTimer( lv_timer_t *timer );
    static void onDrawArcs( lv_event_t *event );
    void placeSky();
    bool secondsHand() const;
    TimeFaces::Input dialInput() const;
    void invalidateDial( const int box[4] );
    void followSecond( int second );
    float cometSecond() const;
    static void onDrawWeekday( lv_event_t *event );
    static void onDrawTimeIcon( lv_event_t *event );
    static void onDrawWifiIcon( lv_event_t *event );
    static void onDrawTideIcon( lv_event_t *event );
    static void onDrawWeatherIcon( lv_event_t *event );
    static void onDrawTonightIcon( lv_event_t *event );
    static void onDrawKpIcon( lv_event_t *event );
    static void onDrawNote( lv_event_t *event );
    void updateNotes();
    static void onDrawTray( lv_event_t *event );
    static void onDrawCycleIcon( lv_event_t *event );
    void apply();
    void setMonoText( int hour, int minute );
    void paintMoon();

    lv_obj_t *m_root = nullptr;
    lv_obj_t *m_mono = nullptr;      // HH:MM (Two lines: HH above MM) in JetBrains Mono
    lv_obj_t *m_noTime = nullptr;    // in place of the dial: "--:--" while the clock was never set, or what it needs
    lv_obj_t *m_segments = nullptr;  // HH:MM in seven segments (onDrawSegments)
    lv_obj_t *m_analog = nullptr;    // the analog clock or the time face (onDrawAnalog)
    lv_obj_t *m_arcs = nullptr;      // the orbits or the paths and the Milky Way (onDrawArcs)
    lv_obj_t *m_skyMoon = nullptr;   // the Moon on its orbit or path
    lv_obj_t *m_texts[FaceConfig::TextSlotCount] = {};
    lv_obj_t *m_cornerTexts[FaceConfig::SlotCount - FaceConfig::TextSlotCount] = {};
    lv_obj_t *m_moon = nullptr;
    lv_obj_t *m_weekday = nullptr;  // the notches (onDrawWeekday) and the letter
    lv_obj_t *m_weekdayLetter = nullptr;
    // The time icon (FaceConfig::TimeIcon), drawn from m_inputs.alarms.
    lv_obj_t *m_timeIcon = nullptr;
    lv_obj_t *m_wifiIcon = nullptr;  // FaceConfig::WifiIcon, from m_inputs
    lv_obj_t *m_tideIcon = nullptr;  // FaceConfig::TideIcon, from the table's tide
    TimeFaces::Station m_stations[Passes::StationCount] = {};  // over the Earth, once a minute
    const Passes::Station *m_stationOrbits[Passes::StationCount] = {};
    int64_t m_stationMinute = 0;
    TimeFaces::BrightComet m_brightComet = {};  // likewise
    const Comet *m_cometShown = nullptr;
    lv_obj_t *m_weatherIcon = nullptr;  // FaceConfig::WeatherIcon: the symbol, the temperature under it
    lv_obj_t *m_weatherText = nullptr;
    lv_obj_t *m_tonightIcon = nullptr;  // FaceConfig::ObservingIcon
    uint8_t m_tonight = 0;              // the Tonight::Verdict it shows
    lv_obj_t *m_kpIcon = nullptr;     // FaceConfig::KpIcon: the number between the lines
    lv_obj_t *m_kpText = nullptr;
    uint8_t m_kp = SpaceWeather::Unknown;  // what it shows
    // FaceConfig::AirIcon, StationIcon, ShowerIcon, in this order: the symbol (CornerNews) and its text.
    static const int NoteCount = 3;
    lv_obj_t *m_notes[NoteCount] = {};
    lv_obj_t *m_noteTexts[NoteCount] = {};
    CornerNews::Note m_shownNotes[NoteCount] = {};  // an empty text: nothing
    lv_obj_t *m_tray = nullptr;  // Tray: the signs beside the top line
    Tray::Sign m_signs[Tray::MaxSigns] = {};
    int m_signCount = 0;
    int m_signLetters = 0;  // of the text between them
    lv_obj_t *m_cycleIcon = nullptr;  // FaceConfig::CycleIcon, from the face table's cycle
    int64_t m_cycleKey = 0;               // what the cycle icon shows, to draw it again on a change
    int m_weatherKey = -1;            // the weather icon's kind and night (-1: none), likewise
    int m_tideKey = -1;               // the tide icon's level in percent (-1: none), likewise
    FaceConfig::Page m_page = {};
    FaceText::Inputs m_inputs = {};
    int m_hour = -1;  // the time the clock objects show
    int m_minute = -1;
    int m_second = -1;
    uint32_t m_minuteTick = 0;  // LVGL's tick at the comet's second 0
    int m_weekdayShown = -1;  // 0 Monday
    // The clock's and the arcs' place on this page (FaceConfig::clockPlace).
    FaceConfig::ClockPlace m_place = { 251, 122, 140, 1, 251, FaceConfig::LargeDigits };
    // The sky, and what placeSky() made of it: the Sun's and the Moon's places on the arcs
    // (Corners::arcPlace) and the Milky Way band.
    Corners::Input m_corners = {};
    Sky::Now m_sky = {};
    bool m_located = false;
    int64_t m_skyMinute = -1;
    Corners::ArcPlace m_bodies[2] = {};  // the Sun, the Moon
    Astronomy::Observer m_observer = {};
    static const int PlanetCount = 7;
    Planets::ArcPlace m_planets[PlanetCount] = {};  // in s_planetDots' order
    MilkyWay::Band m_band = {};
    MilkyWay::DialBand m_dialBand = {};  // the Full arcs' band
    bool m_bandShown = false;
    bool m_bandBright = false;
    int m_moonPercent = -1;
    bool m_waxing = true;
    bool m_moonPainted = false;
};
