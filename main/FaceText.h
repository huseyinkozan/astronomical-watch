#pragma once

#include <cstdint>

#include "Comet.h"
#include "CornerNews.h"
#include "Corners.h"
#include "FaceConfig.h"
#include "Satellite.h"
#include "TideLevels.h"
#include "Tray.h"

class FaceTable;
class Weather;

// The text of a face slot (FaceConfig::TextItem) or of a text corner (FaceConfig::CornerItem) in
// the current language; an empty text when its data is missing (no clock set, no location, the
// battery not read). The same texts serve the active face and the always-on face. Plain C++ for
// the host tests.
class FaceText
{
public:
    // The time icon (FaceConfig::TimeIcon).
    struct AlarmIconState
    {
        uint8_t days[4];    // per alarm, the lit day notches (bit 0 Monday): its days, or the
                            // day a "once" alarm rings
        bool on[4];
        bool anyOn;         // the time icon's bell lit
        bool timerRunning;  // the time icon shows the hourglass: the stopwatch or the countdown runs
        int8_t next;        // the alarm due next, whose days the ring shows; -1: none
    };

    struct Inputs
    {
        bool timeValid;
        int year;
        int month;
        int day;
        int hour;
        int minute;
        int second;
        int weekday;  // 0 Monday, as Language counts
        bool skyValid;
        int64_t now;  // Unix time
        const FaceTable *table;
        int batteryPercent;  // -1: not read
        double sunAltitude;  // degrees
        double moonAltitude;
        bool altitudesValid;
        AlarmIconState alarms;
        // FaceConfig::WifiIcon: the setup portal or an internet update runs; the updates are set up;
        // the last one failed (a wrong password, no answer).
        bool wifiOn;
        bool internetSet;
        bool internetProblem;
        const char *dialText;  // FaceConfig::DialTime (TimeFaces::dialTime), null: none
        const Corners::Input *corners;  // the Sun's rises and sets for PlanetOfHour, null: none
        const Weather *weather;  // FaceConfig::WeatherIcon, null: none
        const TideLevels *tide;  // FaceConfig::TideIcon, null: by the table's own rule
        const Satellite::Elements *station;  // the space station over the Earth, null: none
        const Comet *comet;      // on the Sun's orbit around the Earth, null: none
        uint8_t tonight;         // FaceConfig::ObservingIcon: Tonight::Verdict
        Tray::Input tray;        // the active face's signs beside the top line
        uint8_t kp;              // FaceConfig::KpIcon: SpaceWeather::Magnetic::kpAt
        CornerNews::Source news; // FaceConfig::AirIcon, StationIcon, ShowerIcon
        bool cycleColour;  // the cycle page is unlocked: its icon in the phase colours
    };

    // `parameter`: the city or day counter of a CityTime or DayCounter slot. A text of a name and
    // a number (an event and the time left, a city and its time, a counter) longer than
    // `maxCharacters` loses letters of the name, never of the number; others are left to fit().
    static void text( FaceConfig::TextItem item, int parameter, const Inputs &in, char *out, int size,
                      int maxCharacters = 64 );

    // How far the local time shown is ahead of `now`.
    static int offsetMinutes( const Inputs &in );

    // Empty for the corners drawn as icons (MoonIcon, WeekdayIcon).
    static void corner( FaceConfig::CornerItem item, const Inputs &in, char *out, int size );

    // How many bytes of the UTF-8 `text` fit `maxWidth` pixels at `advance` pixels a character,
    // whole characters only (a slot text is cut, never wrapped).
    static int fit( const char *text, int advance, int maxWidth );
};
