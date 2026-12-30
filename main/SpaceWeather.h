#pragma once

#include <cstdint>

// The Sun's activity and the Earth's magnetic field (docs/internet.md), in the watch's own numbers: only a source's reader
// (NoaaSwpc) knows its names. Plain C++ for the host tests; kept in RTC memory and in NVS (WeatherStore) as they are, so without
// pointers.
class SpaceWeather
{
public:
    static const int Unknown = 255;
    static const int MaxAgeHours = 36;

    // The magnetic field: Kp from 0 to 9, a value for each three hours of UTC, measured and forecast.
    struct Magnetic
    {
        static const int StepCount = 40;
        static const int StepSeconds = 3 * 3600;

        int64_t takenAt;    // Unix time, 0: none
        int64_t firstStep;  // Unix time
        uint8_t count;
        uint8_t steps[StepCount];  // tenths
        // NOAA's scales from 0 to 5 now; Unknown.
        uint8_t radio;
        uint8_t particles;
        uint8_t flareChance;  // percent, a flare of class M or X today; Unknown

        // The step of `now`; -1 without data or when it is too old.
        int stepAt( int64_t now ) const;
        // Kp as a whole number, Unknown.
        int kpAt( int64_t now ) const;
        // The highest Kp of the coming day in tenths, 0 when not known.
        int highest( int64_t now ) const;
    };

    struct Spot
    {
        int8_t latitude;   // degrees on the Sun
        int8_t longitude;  // from its middle, east (left, north up) positive
        uint8_t area;      // tens of millionths of the half we see
    };

    struct Sun
    {
        static const int MaxSpots = 16;

        int64_t takenAt;  // Unix time, 0: none
        int64_t flareAt;  // the strongest flare of the day before that; 0: none
        char flareClass;  // A, B, C, M or X
        bool flaresKnown;  // false: the source did not answer
        uint16_t flareTenths;
        uint16_t wind;    // km/s, 0: not known
        uint16_t spotNumber;
        uint8_t spotCount;  // groups
        Spot spots[MaxSpots];

        bool isFresh( int64_t now ) const;
    };

    enum Level : uint8_t
    {
        Quiet,    // Kp 0 to 3
        Active,   // 4
        Storm,    // 5 and 6
        Severe    // 7 to 9
    };
    static Level levelOf( int kp );
    // Whether the Suns of the faces show the field's lines; not with an Unknown Kp.
    static bool disturbed( int kp );

    enum Aurora : uint8_t
    {
        NotSeen,
        OnHorizon,
        Overhead
    };
    // Where a spot stands on the disc of radius 1 at `now`: `right` and `up` from its middle, north up; the Sun's axis leans
    // up to 7.25 degrees to us and away.
    static void place( const Spot &spot, int64_t now, float &right, float &up );
    // Where the northern or southern lights would be seen in the dark at Kp `tenths`; a rough rule.
    static Aurora aurora( int tenths, double latitude, double longitude );
};
