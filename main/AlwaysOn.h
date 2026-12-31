#pragma once

#include <cstdint>

#include "AnalogClock.h"
#include "AodGlyphs.h"
#include "Astronomy.h"
#include "CornerNews.h"
#include "Corners.h"
#include "FaceConfig.h"
#include "FaceTable.h"
#include "FaceText.h"
#include "Tonight.h"
#include "Rtc.h"
#include "Satellite.h"
#include "SpaceWeather.h"
#include "Tray.h"
#include "sdkconfig.h"

// Always-on face (docs/face.md, docs/power.md): the face page shown when active mode ended, drawn
// with one bit per colour: its clock and the slots marked "also on always-on" (FaceConfig), with
// the corner gauges (Corners), at the day or night brightness. A timer wake once a minute redraws
// the face; between wakes the ESP32 deep-sleeps and the panel shows the image from its own
// memory. The state is kept in RTC memory.
class AlwaysOn
{
public:
    // What the face shows, taken when active mode ends (the minute wakes read no settings and do
    // not compute the sky day): the face page, the slots' events and names (a wake past their end
    // computes the events again), the place for the altitudes and the events, the Moon's
    // illuminated fraction in percent and whether it is waxing, what the corner gauges need, and
    // the panel brightness by day and by night in percent.
    struct Look
    {
        FaceConfig::Page page;
        uint8_t gauges[4];  // the corner gauges (FaceConfig::Pages)
        uint8_t gaugeParameters[4];
        FaceTable table;
        bool skyValid;  // a location is set: the sky texts can be shown
        Astronomy::Observer observer;
        int ishaAngle;
        int equationOfTime;  // Sky::Day::equationOfTime, for the time faces
        int moonPercent;
        bool waxing;
        Corners::Input corners;
        int dayBrightness;
        int nightBrightness;
        int language;  // Language::Id: the minute wakes read no settings
        int nightMode;  // Settings::NightMode, or NightForced (development command "I 1")
        FaceText::AlarmIconState alarms;
        // The forecast in RTC memory (main.cpp), null: none; an update changes it under the running face.
        const Weather *weather;
        // This night likewise; a minute wake after its end computes the next one.
        Tonight::Data *tonight;
        // The space station's orbit, likewise.
        const Satellite::Elements *station;
        const Comet *comet;
        // The air, the magnetic field and the stations' passes, likewise.
        CornerNews::Source news;
        // The tide's waters, likewise.
        const TideLevels *tide;
        Tray::Input tray;
    };

    // Look::nightMode beyond the setting's 0 (off) and 1 (from civil dusk to civil dawn).
    static const int NightForced = 2;

    enum Colour
    {
        White,
        Yellow,
        Red,
        Green,
        Blue,
        // Idle mode has no grey: white on every second pixel, which looks grey on this panel.
        Grey,
        Cyan,
        Magenta,
        Black  // a text on a disc: drawn after the shapes
    };

    // One bitmap of the face, its top-left corner at (x, y) on the screen before the burn-in
    // shift.
    struct Sprite
    {
        int16_t x;
        int16_t y;
        const AodGlyph *glyph;
        Colour colour;
    };

    // Four text slots of up to 20 characters, the clock (at most the 24-hour dial's numbers, 58 digits).
    static const int MaxSprites = 138;

    // A drawn shape, on the screen before the burn-in shift: a 2 x 2 dot at (x0, y0), a disc or a
    // ring (`width` wide) of `radius` around it, a line to (x1, y1) `width` wide, or the Milky
    // Way: the ring of radius x1 around (x0, y0) on the dot grid (y1 1: every second pixel, 0:
    // every fourth, a lighter sky) where MilkyWay::drawn() keeps it (the half disc of `radius`
    // over the half arcs' horizon; `width` the hand's direction less 180 degrees).
    enum ShapeKind : uint8_t
    {
        DotShape,
        DiscShape,  // `width` 1: every second pixel lit (a planet below the horizon)
        RingShape,
        LineShape,
        BandShape,
        // The Full arcs' Milky Way: the circle centred at (x0, y0) through the dial's centre,
        // `width` its dial angle halved, `radius` its strength by the Sun (0 to 255), y1 1 while
        // the galactic centre is up; dots as dense as MilkyWay::dialFade() says.
        DialBandShape,
        // A convex polygon: `y1` points from Face::points[x1] on, around (x0, y0); filled (`radius` 1:
        // as grains of sand), or its outline `width` wide.
        PolygonShape,
        FigureShape,  // the constellation `width` (Constellations.h) around (x0, y0), `radius` half its box
        BoxShape,     // from (x0, y0) to (x1, y1), filled or its outline `width` wide
        // A piece of the ring from `radius` inwards by `width`, clockwise from x1 degrees (0 at 12 o'clock)
        // over the lower 9 bits of y1; filled, or its outline as wide as y1's upper bits.
        SectorShape,
        // The Earth: `x1` the longitude upwards in tenths of a degree, `y1` the Sun's direction in degrees,
        // `width` its declination in fifths of a degree from -25.6 on.
        GlobeShape,
        PetalShape,  // from (x0, y0) to (x1, y1), drawn up to `radius` (0 to 250); `width`: TimeFaces::PetalInside
        SeedsShape   // a sunflower's seeds around (x0, y0) up to `radius`, a pixel each
    };

    struct Shape
    {
        uint8_t kind;
        uint8_t colour;
        uint8_t radius;
        uint8_t width;
        int16_t x0;
        int16_t y0;
        int16_t x1;
        int16_t y1;
    };

    // The dots of both orbits (up to about 350), the dial's ring (up to 62), twelve marks,
    // the hands and the centre, a weekday ring, eight for the planets.
    static const int MaxShapes = 496;

    // Twelve marks of up to four points and two hands; the sand star's triangles take fewer.
    static const int MaxPoints = 12 * 4 + 2 * AnalogClock::MaxPoints;

    // The sprites and shapes, and the box on the screen that holds them before the burn-in shift.
    struct Face
    {
        Sprite sprites[MaxSprites];
        int count;
        Shape shapes[MaxShapes];
        int shapeCount;
        int16_t points[MaxPoints][2];
        int pointCount;
        int left;
        int top;
        int width;
        int height;
    };

    // Places the face's bitmaps and shapes for the local time `time` (`utcNow` the same moment as
    // Unix time; `batteryPercent` < 0: unknown; `timeSet` false: the clock shows "--:--"). The face
    // is kept in a static buffer until the next call (it is too large for the main task's stack).
    static const Face &layout( const Look &look, const Rtc::DateTime &time, int64_t utcNow, int batteryPercent,
                               bool timeSet );

    // The idle-mode colour of a corner gauge, or -1 when it draws nothing.
    static int gaugeColour( Corners::Kind kind );

    // Called when active mode ends; the following timer wakes draw the face until the
    // motion check powers the watch off (main.cpp) or a PWR wake ends it.
    void begin( const Look &look );

    // A PWR wake returns to active mode and ends the always-on face.
    void end();

    bool isActive() const;

    // Minutes drawn since begin(), for the event log.
    int minutes() const;

    // Timer wake: draws the face for `time` (local; `utcNow` the same moment as Unix time) and
    // returns the microseconds until just after the next minute, or 0 when the face cannot go on
    // (the panel failed, or no valid time for s_maxFailedMinutes). Without a valid time it draws
    // nothing and asks for another wake in a minute. `timeSet` false: the clock runs but was never
    // set (its oscillator stopped, as after the battery was unplugged): the face shows "--:--".
    // `batteryPercent` < 0: unknown; `charging` draws the battery gauge's part above its value white.
    // `offLeft`: the timeout gauge's share left until the power-off without motion (Corners::Context).
    // `lookBrightness` > 0: the panel's brightness in percent after a raised wrist (RaiseWake).
    uint64_t update( const Rtc::DateTime &time, int64_t utcNow, bool timeRead, bool timeSet, int batteryPercent,
                     bool charging, int offLeft, int lookBrightness = 0 );

    // The panel went to deep standby (Panel::sleep): the next update() starts it and draws all.
    void panelSlept();

#if CONFIG_WATCH_AOD_CYCLE_MIN > 0
    // Battery run V: 0 when the face is shown `seconds` after power-on, -1 for the blank face.
    static int cycleStyle( uint32_t seconds );
#endif

#if CONFIG_WATCH_DEV_LOGGING
    // Development screenshot (tools/screenshot.py): `look` (face page `page`) at `minuteOfDay` (19:19
    // in the published pictures) on Sunday 21 June, with the corner gauges of that moment in Istanbul and the battery at 92 %, written
    // to the console instead of drawn. A fixed scene keeps the published picture unchanged.
    static void capture( const Look &look, int page, bool timeSet, int minuteOfDay, bool printed = true );

    // The galactic centre's altitude and azimuth and the Sun's altitude for the Milky Way from
    // now on (a picture of the band; the fixed scene's centre is below the horizon).
    static void overrideSky( double altitude, double azimuth, double sunAltitude );
#endif
};
