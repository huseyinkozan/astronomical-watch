#pragma once

#include "Screen.h"
#include <cstdint>

// The face pages the setup portal composes (docs/superpowers/specs/2026-11-18-face-templates-design.md):
// each page is a template with a clock and eight slots around it, four texts and four corners,
// each slot also shown on the always-on face when its flag is set. The vertical swipe on the
// face steps through the pages that are not hidden. Plain C++ for the host tests; FaceStore
// keeps the pages in NVS.
class FaceConfig
{
public:
    static const int MaxPages = 64;  // what it costs: docs/face.md, The number of pages
    static const int SlotCount = 8;

    enum Template : uint8_t
    {
        Large,     // the clock alone in the middle
        FullArcs,  // the Sun's and the Moon's orbits around a small clock
        HalfArcs,  // their paths over the horizon, a small clock below (the Milky Way optional)
        TwoLines,  // the hours above the minutes, large
        TemplateCount
    };

    enum ClockType : uint8_t
    {
        DigitalClock,
        AnalogClock,
        NoClock,
        // The time faces (docs/superpowers/specs/2026-12-25-time-faces-design.md), drawn by TimeFaces.
        DivisionFace,
        CalendarFace,
        HourglassFace,
        SandStarFace,
        SpiralFace,
        TowerFace,
        DayDialFace,  // 24 hours, noon at the top
        SunStarFace,  // a sundial by day, a nocturnal by night
        SunDayFace,   // the Sun on its orbit of 24 hours, around a digital clock
        // docs/superpowers/specs/2026-12-29-geometry-faces-design.md
        FlowerFace,     // the flower of life: the hours inside, the minutes around them
        RingsFace,      // a ring for the second, the minute, the hour, the day and the month
        SunflowerFace,  // the hands or digits in the seeds of a sunflower
        // From the clocks of the Linux desktops (docs/sources.md).
        BinaryFace,  // lamps of 8, 4, 2 and 1 for each digit, or of 32 to 1 for the hours and the minutes
        WordsFace,   // the time in words, or lit in a table of letters
        HexFace,     // the hours and minutes in base 16
        ClockTypeCount
    };

    enum DigitalStyle : uint8_t
    {
        MonoDigits,
        SevenSegment,
        NoDigits,      // these two on the Sun's day only
        EarthPicture,  // the Earth in the digits' place
        DigitalStyleCount
    };

    // The analog dial (docs/superpowers/specs/2026-12-26-analog-dial-design.md): its hands, outer
    // ring and one kind of hour mark, drawn by AnalogClock.
    enum Hands : uint8_t
    {
        Baton,
        Sword,
        Dauphine,
        Leaf,
        Pencil,
        ArrowBaton,
        HandsCount
    };

    enum Ring : uint8_t
    {
        NoRing,
        TickRing,
        DotRing,
        RailwayRing,
        FullRing,
        DoubleRing,
        RingCount
    };

    enum Marks : uint8_t
    {
        NoMarks,
        ThickShort,
        ThickLong,
        ThinShort,
        ThinLong,
        DotMarks,
        RoundMarks,
        DiamondMarks,
        TriangleMarks,
        ZodiacSigns,         // always all twelve
        ConstellationMarks,  // the same
        LatinMarks,          // the numerals
        ArabicMarks,
        RomanMarks,
        HexMarks,      // 0 at the top, to 9, A, B
        DozenalMarks,  // the same with base 12's own digits, a turned 2 and 3
        MarksCount
    };

    // The hours with a mark or a numeral.
    enum Positions : uint8_t
    {
        AllHours,
        Quarters,
        TwelveOnly,
        PositionsCount
    };

    // The 24-hour dial's outer ring.
    enum OuterRing : uint8_t
    {
        NoOuterRing,
        EzaniRing,     // 12 at sunset, twice
        ItalianRing,   // 24 at sunset
        JapaneseRing,  // six parts of the day, six of the night
        OuterRingCount
    };

    enum Palette : uint8_t
    {
        NoColour,  // backgrounds only
        White,
        LightGrey,
        Grey,
        Amber,
        Yellow,
        Orange,
        Red,
        Pink,
        Magenta,
        Purple,
        Blue,
        LightBlue,
        Cyan,
        Green,
        Lime,
        PaletteCount
    };

    // On a time face: to come, passed, digits, now, now's amount (sand, torches), the comet.
    enum ColourPart
    {
        RingColour,
        MarkColour,
        DigitColour,  // the time faces' digits
        HourColour,
        MinuteColour,
        SecondColour,
        PageBackground,  // for any clock; both backgrounds on the active face only
        DialBackground,
        ColourPartCount
    };
    // In place of a ColourPart: Tiangong's sign over the Earth, cyan on every page as in the list of passes.
    static const int StationColour = ColourPartCount;

    // A palette colour as 0xRRGGBB, black when out of range.
    static uint32_t rgb( int palette );

    // The first four slots take a TextItem, the corners a CornerItem.
    enum Slot
    {
        TopEdge,
        TopInner,
        BottomInner,
        BottomEdge,
        TopLeft,
        TopRight,
        BottomLeft,
        BottomRight
    };
    static const int TextSlotCount = 4;

    // The slots' places on the screen (docs/superpowers/specs/2026-11-18-face-templates-design.md),
    // the same on the active and the always-on face: the text slots' centre lines, centred on
    // CentreX; the corners' centres (TopLeft, TopRight, BottomLeft, BottomRight); the centre line
    // of the Large template's clock.
    static constexpr int CentreX = Screen::Width / 2;
    static constexpr int TextY[TextSlotCount] = { 25, 60, Screen::Height - 60, Screen::Height - 24 };
    static constexpr int CornerInsetX = Screen::Landscape ? 70 : 66;
    static constexpr int CornerInsetY = Screen::Landscape ? 66 : 70;
    static constexpr int CornerX[4] = { CornerInsetX, Screen::Width - CornerInsetX, CornerInsetX, Screen::Width - CornerInsetX };
    static constexpr int CornerY[4] = { CornerInsetY, CornerInsetY, Screen::Height - CornerInsetY, Screen::Height - CornerInsetY };
    static constexpr int ClockY = Screen::Height / 2;
    // The Half arcs' horizon.
    static constexpr int HorizonY = Screen::Landscape ? 196 : 232;

    enum TextItem : uint8_t
    {
        NoText,
        LongDate,
        ShortDate,
        HijriDate,
        NextSunEvent,
        NextPrayer,
        Seconds,
        BatteryPercent,
        CityTime,
        DayCounter,
        SunAltitude,
        MoonAltitude,
        // Added later (saved pages keep their numbers): the clock, and the corners' short items.
        TimeText,
        WeekdayText,
        DayOfMonthText,
        MonthText,
        HijriDayText,
        HijriMonthText,
        HourText,
        MinuteText,
        EmergencyText,  // the emergency card's blood type (red; a tap opens the card)
        DialTime,       // the time in the page's own count (TimeFaces::dialTime)
        PlanetOfHour,   // Corners::planetOfHour
        PlanetOfDay,    // of the weekday: Monday the Moon, Tuesday Mars, ...
        TextItemCount
    };

    enum CornerItem : uint8_t
    {
        NoCorner,
        MoonIcon,
        WeekdayIcon,
        WeekdayShort,
        DayOfMonth,
        HijriDayOfMonth,
        MonthShort,
        HijriMonthShort,
        SunAltitudeCorner,
        MoonAltitudeCorner,
        HourCorner,
        MinuteCorner,
        SecondCorner,
        // The time icon: the hourglass lit while the stopwatch or the countdown runs, else while
        // an alarm is on the bell lit inside the ring of the next due alarm's days, else the bell
        // dim. AlarmDays (an alarm's ring of its own, its parameter now ignored) and TimerGlass
        // (the hourglass of its own) mean the same: saved pages keep their numbers; the portal
        // offers TimeIcon only.
        AlarmDays,
        TimeIcon,
        TimerGlass,
        TimeCorner,  // HH:MM
        WifiIcon,    // Wi-Fi: FaceText::Inputs::wifiOn, internetSet; the active face only
        CycleIcon,   // the cycle's ring around its day (CyclePages); neutral while the page is locked
        TideIcon,    // a wave as high as the tide (Tide); nothing without the interval
        WeatherIcon,  // this hour's weather and temperature (Weather); nothing without data
        ObservingIcon,  // a star: how good tonight is for observing (Tonight); nothing without data
        KpIcon,  // the magnetic field's Kp between its lines (SpaceWeather); nothing without data
        AirIcon,      // the air quality index over two waves of wind (CornerNews, these three); nothing without data
        StationIcon,  // the start of a space station's next visible pass; nothing without one within a day
        ShowerIcon,   // the next large meteor shower: the days left in the week before, its best hour on the night
        CornerItemCount
    };

    // Bits of Page::flags.
    static const uint8_t SecondsHandFlag = 0x01;
    static const uint8_t MilkyWayFlag = 0x02;
    static const uint8_t PlanetsFlag = 0x04;  // the planets between the arcs
    static const uint8_t OneHandFlag = 0x08;      // the hour hand alone, long, read on the ring
    static const uint8_t ZodiacWheelFlag = 0x10;  // Aries at 9 o'clock, counter-clockwise
    static const uint8_t SecondsOutsideFlag = 0x20;  // RingsFace: the seconds outside, not the year
    static const uint8_t HijriFlag = 0x40;           // RingsFace: the Hijri months and days
    // SunflowerFace, in the bits of the rings: the time in digits instead of the hands.
    static const uint8_t DigitRowsFlag = 0x20;  // the hours above the minutes
    static const uint8_t DigitLineFlag = 0x40;  // in one line
    // One flag each, in the same bit.
    static const uint8_t WholeNumbersFlag = 0x20;  // BinaryFace: the hours and the minutes each as one number
    static const uint8_t LetterTableFlag = 0x20;   // WordsFace
    static const uint8_t HiddenFlag = 0x80;

    // The number of cities and day counters a slot can name (WorldClock::ShownCities,
    // DayCounters::MaxCounters).
    static const int CityCount = 3;
    static const int CounterCount = 4;
    static const int AlarmCount = 4;  // Alarms::MaxAlarms

    // In the order of encode()'s numbers, one byte each: a new setting goes to the end.
    struct Page
    {
        uint8_t layout;   // Template
        uint8_t clock;    // ClockType
        uint8_t digital;  // DigitalStyle
        uint8_t hands;    // Hands
        uint8_t flags;
        uint8_t items[SlotCount];
        uint8_t parameters[SlotCount];  // the city or the counter of a CityTime or DayCounter slot
        uint8_t alwaysOn;               // a bit per slot: also on the always-on face
        uint8_t ring;                   // Ring
        uint8_t marks;                  // Marks
        uint8_t outerRing;              // OuterRing
        uint8_t positions;              // Positions
        uint8_t colours[ColourPartCount];  // Palette
    };

    // The corner gauges (global, the same on every page; Corners::compute).
    enum GaugeItem : uint8_t
    {
        NoGauge,
        DayNightGauge,     // sunrise to sunset, or sunset to sunrise
        BatteryGauge,
        MoonPassGauge,     // the Moon above the horizon, or below it
        MoonPhaseGauge,
        NextPrayerGauge,   // from the previous prayer time to the next
        NextSunriseGauge,  // from the previous sunrise to the next
        NextSunsetGauge,
        NextMoonriseGauge,
        NextMoonsetGauge,
        WeekGauge,         // Monday 00:00 to the next
        MonthGauge,
        HijriMonthGauge,
        YearGauge,
        DayCounterGauge,   // parameter: the counter (bits 0-1) and the fill (bits 2-3, CounterFill)
        SunAltitudeGauge,  // 0 to 90 degrees, empty at night
        HourGauge,         // parameter: 0 24 hours a turn, 1 12 hours
        MinuteGauge,
        SecondGauge,       // the active face only
        TimeoutGauge,      // the display timeout's time left; always-on: until the power-off without motion
        CycleGauge,        // the menstrual cycle from its start to its mean length (CyclePages)
        TideGauge,         // the tide's level (Tide): cyan rising, blue falling; empty without the interval
        RamGauge,          // the internal RAM in use; these three on the active face only (SystemLoad)
        CpuGauge,          // both cores' load
        TemperatureGauge,  // the chip's, 0 to 80 degrees Celsius
        AirGauge,          // the air quality index, 0 to 100; these four empty without the internet's data
        UvGauge,           // the UV index, 0 to 11
        KpGauge,           // the magnetic field, 0 to 9
        PassGauge,         // fills in the day before a space station's next visible pass
        GaugeItemCount
    };
    enum CounterFill : uint8_t
    {
        SinceSaved,  // from the day the counter was saved in the portal to its date
        Yearly,      // from the date's last anniversary to the next
        Last30Days,  // the 30 days before the date
        Last100Days
    };

    // The pages come last: FaceStore saves only those in use. About 2.2 KB: not for a task's stack.
    struct Pages
    {
        uint8_t count;
        uint8_t gauges[4];  // by Corners::Corner
        uint8_t gaugeParameters[4];
        Page pages[MaxPages];
    };

    static void defaults( Pages &pages );
    // The same as encode()'s text.
    static const char *defaultText();

    // False for no pages, too many, or any value out of its range.
    static bool valid( const Pages &pages );

    // Values out of range become the first of their list (none, digital, ...); the count 1 to
    // MaxPages.
    static void clamp( Pages &pages );

    // Pages separated by ';', each as NumbersPerPage decimal numbers separated by ',': layout,
    // clock, digital, hands, flags, the eight items, the eight parameters, alwaysOn, ring, marks,
    // outer ring, positions, the eight colours; then '/' and the gauges' eight. Returns the length,
    // -1 when `size` is too small (EncodedSize fits every valid list: a page's numbers have at
    // most 56 digits together).
    static const int NumbersPerPage = 34;
    static const int EncodedSize = MaxPages * ( NumbersPerPage + 56 ) + 32;
    static int encode( const Pages &pages, char *text, int size );

    // The inverse of encode(), straight into `pages`: false, with no pages in it (count 0), for a text
    // that is not such a list; numbers out of their range are clamped.
    static bool decode( const char *text, Pages &pages );

    static bool isTimeFace( const Page &page ) { return page.clock > NoClock && page.clock < ClockTypeCount; }

    // Whether the page shows the time in digits of its `digital` style.
    static bool digits( const Page &page ) { return page.clock == DigitalClock || ( page.clock == SunDayFace && page.digital < NoDigits ); }

    // The orbit of the Sun's day in the dial's `radius`: the hours stand outside it.
    static bool earth( const Page &page ) { return page.clock == SunDayFace && page.digital == EarthPicture; }
    static float sunOrbit( float radius ) { return radius * 147 / 189; }

    // The Earth inside it, clear of the Sun.
    static int earthRadius( float radius ) { return static_cast<int>( radius * 108 / 189 ); }

    // The Palette colour of a dial's part.
    static int paletteOf( const Page &page, int colour );

    // Whether the page's clock leaves `slot` free: some time faces take the place of slots.
    static bool slotOffered( const Page &page, int slot );

    static bool isTimeIcon( int item ) { return item == AlarmDays || item == TimeIcon || item == TimerGlass; }

    // The pages without the hidden flag, in order; at least the first one when all are hidden.
    static int shown( const Pages &pages, int list[MaxPages] );

    // Whether the always-on face shows `slot`: its flag set, and never the seconds.
    static bool alwaysOnSlot( const Page &page, int slot );

    // The width in pixels a text slot's text may take (0 for a corner slot): the edge slots
    // between the gauges' ends, an inner slot narrower when a corner of its row is in use.
    static int textWidth( const Page &page, int slot );

    // The digit sets of the digital clock, in the order of AodGlyphs.h's AOD_SIZE_*: the Large
    // template's, the arcs' (Medium), the arcs' wide layout and the Two lines template's.
    enum DigitSet : uint8_t
    {
        LargeDigits,
        MediumDigits,
        WideDigits,
        TwoLineDigits
    };

    // The wide layout (docs/superpowers/specs/2026-12-25-face-fit-design.md): both inner text
    // slots empty, so that the clock and the arcs may grow into the free space.
    static bool wide( const Page &page );

    // Whether the Moon's orbit is drawn as the hour and minute scale: Full arcs around an analog
    // clock without a ring and marks.
    static bool moonOrbitScale( const Page &page );

    // The Two lines template's pixels between the hours' and the minutes' digits.
    static const int TwoLineGap = 22;

    // Where a page's clock and arcs go: the clock's centre line, the digits' set and height
    // (seven segment), the analog dial's radius; the arcs' radii are today's times arcScale, around
    // (CentreX, arcY): the orbits' centre or the horizon. Without the wide layout, the template's
    // fixed places.
    struct ClockPlace
    {
        int centreY;
        int digitHeight;
        int analogRadius;
        float arcScale;
        int arcY;
        uint8_t digitSet;
    };
    static ClockPlace clockPlace( const Page &page );
};
