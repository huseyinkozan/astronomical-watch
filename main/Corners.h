#pragma once

#include <cstdint>

#include "Sky.h"
#include "Tide.h"

// The four corner gauges (docs/face.md): quarter circles along the screen's
// rounded corners, on every active page and on the always-on face.
// - top left: the day from sunrise to sunset, or the night from sunset to sunrise;
// - top right: the battery;
// - bottom left: the Moon above the horizon from rise to set, or below it from set to rise;
// - bottom right: the display timeout's time left (active mode only).
// What a gauge shows is computed here; CornerView (LVGL) and AlwaysOn draw it. Plain C++ like
// Sky, so the host tests can use it too.
class Corners
{
public:
    enum Corner
    {
        TopLeft,
        TopRight,
        BottomLeft,
        BottomRight,
        CornerCount
    };

    // Decides the colour.
    enum Kind
    {
        Empty,
        Day,
        Night,
        BatteryHigh,    // above 50 %
        BatteryMiddle,  // above 10 %
        BatteryLow,     // the power-off limit
        MoonUp,
        MoonDown,
        MoonLit,
        // The chosen gauges (FaceConfig::GaugeItem).
        SunEvent,       // to the next sunrise or sunset
        MoonEvent,      // to the next moonrise or moonset
        PrayerEvent,    // to the next prayer time
        Calendar,       // the week, the month, the year
        HijriCalendar,  // the Hijri month
        Counter,        // a day counter
        Altitude,       // the Sun's altitude
        Clock,          // the hour, the minute, the second
        Timeout,        // the display timeout's time left
        TimeoutLow,     // 20 % of it or less
        TimeoutMiddle,  // above 20 %, 40 % or less
        CycleKind,      // the menstrual cycle (CornerView colours it by phase while unlocked)
        TideRising,     // the tide's level while the water rises
        TideFalling,    // and while it falls
        System,         // the RAM, the CPU, the chip's temperature
        SystemHigh,     // 90 % or more, 65 degrees or more
        AirGood,        // by Air::Band
        AirFair,
        AirModerate,
        AirPoor,
        AirVeryPoor,
        AirExtreme,
        LevelLow,       // the UV index and Kp
        LevelMiddle,
        LevelHigh,
        LevelVeryHigh,
        StationPass,
        KindCount
    };

    // The lit part of a gauge in thousandths of its length, from its lower end.
    struct Gauge
    {
        int start;
        int end;
        Kind kind;
        bool charging;  // the battery gauge: the part above the value is drawn as charging
    };

    // A body's rises and sets around the local day, in time order.
    static const int MaxEvents = 6;
    struct Events
    {
        int64_t times[MaxEvents];
        bool rising[MaxEvents];
        int count;
        bool alwaysUp;    // no rise or set today: above the horizon all day
        bool alwaysDown;  // below it all day
    };

    // What the gauges and the sky faces take from the astronomy of a local day; kept with the
    // always-on face, so that its minute wakes compute no astronomy.
    struct Input
    {
        bool valid;
        Events sun;
        Events civil;  // the Sun at -6 degrees: civil dawn as rising, civil dusk as setting
        Events moon;
        int moonPercent;  // illuminated fraction
        bool waxing;
        int64_t prayers[6];  // today's prayer times (Sky::Prayer)
        bool prayerValid[6];
    };

    // What the chosen gauges take beyond the sky: the moment, the clock's offset, the battery, the
    // Sun's altitude, the Hijri day of the month (0: unknown), the four day counters' dates and the
    // days they were saved (0: unknown), the display timeout's share left (thousandths; on the
    // always-on face the share left until the power-off without motion, < 0 when there is none),
    // and whether it is the always-on face (no second gauge).
    struct Context
    {
        int64_t now;
        int utcOffsetMinutes;
        int batteryPercent;  // < 0: unknown
        bool charging;
        double sunAltitude;
        bool sunAltitudeValid;
        int hijriDay;
        int hijriSecond;  // seconds since that day began, at sunset or at midnight (FaceTable::hijri)
        int counterDays[4];
        int counterSavedDays[4];
        bool counterValid[4];
        int timeoutLeft;
        int cycleDay;     // the cycle's day, 0: none logged
        int cycleLength;  // its mean length (or 28)
        Tide::State tide;  // the tide now (Tide::at); not valid without the interval set
        // The chip's own state (SystemLoad), nothing on the always-on face, where the chip sleeps.
        int ramUsed;  // percent, < 0: not read
        int cpuLoad;  // the same
        float temperature;  // degrees Celsius
        bool temperatureValid;
        bool alwaysOn;
        // The internet's data (CornerNews::fill); < 0: unknown.
        int airIndex;
        int uvTenths;
        int kp;
        int64_t nextPass;  // Unix time, 0: none within a day
    };

    // Each gauge lies on the quarter circle that cuts the panel's corner (120 px, docs/hardware.md,
    // visible area), its outer edge 3 px inside the visible edge.
    static const int CornerRadius = 120;
    static const int OuterRadius = 117;
    // The gauge's width in active mode (with a channel and round ends) and on the always-on face.
    static const int ActiveWidth = 5;
    static const int AlwaysOnWidth = 2;

    // The centre of a corner's circle on a `width` x `height` screen, and the screen angles
    // (degrees, clockwise from 3 o'clock) of the gauge's lower and upper ends.
    static void geometry( Corner corner, int width, int height, int &centreX, int &centreY, int &lowerAngle,
                          int &upperAngle );

    static Input fromSky( const Sky::Day &day );

    // The display timeout's gauge for its share left in thousandths (clamped to 0..1000); also
    // used by CornerView, which moves it more often than once a second.
    static Gauge timeoutGauge( int left );

    // A body's pass around `now`: from its rise (upStart) to its set (upEnd) and on to the next
    // rise (downEnd); `up` when `now` lies in the first part. False when the events do not
    // surround `now` (no rise or set near it).
    struct Pass
    {
        bool up;
        int64_t upStart;
        int64_t upEnd;
        int64_t downEnd;
    };
    static bool pass( const Events &events, int64_t now, Pass &result );

    // A body on the arc templates (FaceConfig::FullArcs, HalfArcs): whether its pass around `now`
    // is known, whether it is up, its angle on the screen (degrees clockwise from 3 o'clock) and,
    // on the orbits, the rise and set angles. `orbit`: around the circle, the part above the
    // horizon centred at the top and as long as its share of the pass; otherwise over the
    // horizon from left to right, right to left `south` of the equator. `alwaysUp` without a
    // rise or set (the polar day).
    struct ArcPlace
    {
        bool known;
        bool up;
        bool alwaysUp;
        float angle;
        float rise;
        float set;
    };
    static ArcPlace arcPlace( const Events &events, int64_t now, bool orbit, bool south );

    // Whether the place at `angle` (degrees, as in ArcPlace) of an orbit lies over the horizon.
    static bool overHorizon( const ArcPlace &place, float angle );

    // Whether the Sun is down at `now` (the always-on face's night brightness), whatever the
    // corners show; false without the sky.
    static bool night( const Input &input, int64_t now );

    // The planets of the ancient astronomers in their order, the slowest first.
    enum Planet
    {
        UnknownPlanet,
        Saturn,
        Jupiter,
        Mars,
        Sun,
        Venus,
        Mercury,
        Moon
    };
    // The weekday's planet (0 Monday).
    static Planet planetOfDay( int weekday );
    // The planetary hour's: twelve hours from sunrise to sunset and twelve to the next sunrise, the
    // planets in turn; the first hour's is the day's own, so the weekdays got their names. Unknown
    // without a rise and a set around `now`. `local`: the same moment on the watch's clock.
    static Planet planetOfHour( const Input &input, int64_t now, int64_t local );
    // The planetary hour that holds `time`; false without a rise and a set around it.
    struct PlanetHour
    {
        int64_t start;
        int64_t end;  // the next hour's start
        bool day;
        int number;  // 1 to 12, of the day or the night
        Planet planet;
    };
    static bool planetHour( const Input &input, int64_t time, int64_t utcOffsetSeconds, PlanetHour &hour );

    // Whether the Sun is below -6 degrees at `now` (civil twilight over): the red night mode;
    // false without the sky and in light nights.
    static bool dark( const Input &input, int64_t now );

    // The gauges of `items` (FaceConfig::GaugeItem by corner) with their `parameters`.
    static void compute( const Input &input, const Context &context, const uint8_t items[CornerCount],
                         const uint8_t parameters[CornerCount], Gauge gauges[CornerCount] );
};
